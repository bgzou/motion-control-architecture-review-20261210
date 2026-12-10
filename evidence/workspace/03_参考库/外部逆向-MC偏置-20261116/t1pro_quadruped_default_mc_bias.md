# T1 Pro 四足默认模型的 MC 与命令偏置处理

整理日期：2026 年 11 月 16 日。对象是 `QUADRUPED_LOCOMOTION_DEFAULT` 对应的 Walk runner。本文将原厂 SO 还原结果与真机日志匹配，区分已直接验证的计算和稀疏日志尚不能恢复的状态。

**核心结论：四足默认模型在常规行走时就有航向保持补偿，不要求进入跟踪或跟随任务。它锁定参考航向，计算 PD 修正，再经过限幅和斜率限制叠加到 actor 的 yaw 命令。当前正常命令链没有发现双足 WBC 那种固定 vx/yaw 加性偏置；配置中的 forward bias 是前进命令比例。**

518 条默认 Walk active 真机日志全部支持补偿叠加关系。按同一行状态重新计算 PD 目标，400 条符合三位小数舍入范围，118 条仍不一致；原 SO 的隔周期更新机制已验证，但不能把所有差异都归因于它。

## 1 默认模型的准确映射

| 项目 | 保留版本 |
|---|---|
| 动作 | `QUADRUPED_LOCOMOTION_DEFAULT` |
| runner | `rl_quad_loco` |
| 动态库 | `libmc_runner_rl_quad_loco.so` |
| 配置 | `qd1_t2d0/rl/quad_walk.yaml` |
| 策略 | `t2_quad_walk_0902.onnx` |
| 控制周期 | 配置 0.01 s，约 100 Hz |
| ONNX 输入 | 当前观测 `[1,57]`，历史 `[1,570]` |
| ONNX 输出 | 动作 `[1,14]`，另有 `[1,4]` 输出 |

这里的默认 Walk 不包含 Terrain、Run、Reverse 或 lite 模型。尤其不能把 Terrain 的纯横移门控、0.25 rad/s 限幅或 1.15 前进倍率挪给默认 Walk。

```text
SO SHA256
82ae1e794a5209f712740a19cce19edb945b1076ecf6702b0982fb20213527a2
YAML SHA256
dba52ce335597905fbee056a64188af8ee1418e0db7a266bd357aa924e79f81e
ONNX SHA256
b83061d3510d82d6c29cc5e06f5452ab472a54603d0bf8d512ec826eb6f1a703
```

映射来自保留动作配置，历史日志另行证明同名控制器实际介入；历史每帧未记录权重哈希，因此不等于逐帧确认上述 checkpoint。

## 2 常规行走也有 不是跟踪专用

补偿函数 `ApplyYawOdomCompensation` 由默认 Walk 的 `ReadObservations` 调用。入口参数包含姿态、前后与横移命令，以及可修改的 yaw 命令；该段门控没有检查目标跟踪状态。

启用条件是：

```text
gate = enable
       AND abs(vx_shaped) > 0.2
       AND abs(vy_shaped) < 0.05
       AND abs(yaw_shaped) < 0.05
```

以上是内部整形后命令，不是实测机体速度。严格不等号意味着恰好 0.2、0.05 的边界值不满足相应条件。`abs(vx)` 也允许满足条件的后退。

常规行走和跟随任务只要经相同 runner 产生满足门控的命令，都可进入补偿。跟随任务是可能的外部命令来源，不是必要条件。需要注意：

- 纯静止不新启动此项航向保持，因为前后命令不足 0.2。
- 默认 Walk 的纯横移不满足门控；Terrain/Run 的平面速度门控是另一实现。
- 用户主动 yaw 指令达到 deadband，或横移达到 deadband，会退出当前航向保持。
- 退出后可以短暂保留正在衰减的修正，所以 inactive 不等于该周期叠加量立即为零。

## 3 命令偏置到底是什么

| 参数 | 默认 Walk 值 | 含义 |
|---|---:|---|
| cmd_x_forward_bias_scale | 1.1 | 部分物理速度来源的前进倍率 |
| cmd_x_backward_bias_scale | 1.0 | 后退倍率 |
| bias_vx | 配置未设置 正常命令链未发现同类加法 | 不能套用双足的 −0.02 m/s |
| bias_dyaw | 配置未设置 正常命令链未发现同类加法 | 不能套用双足的 −0.018 rad/s |

原 SO 的物理速度来源分支先限幅 vx，再按符号选择倍率：

```text
vx_limited = clip(vx_request, −0.5, 0.5)
vx_target = 1.1 × vx_limited       if vx_request > 0
          = 1.0 × vx_limited       otherwise
vy_target = clip(vy_request, −0.3, 0.3)
yaw_target = clip(yaw_request, −0.78, 0.78)
```

因此该分支的前进目标可以到 0.55 m/s。`1.1` 是乘法，零命令仍为零，不会凭空生成静止 yaw 修正。

**来源分支很重要。** `ShouldApplyCommandScale` 对枚举值 1、3 为 true 时走归一化映射分支，按正负方向映射命令范围，没有经过上面的 1.1 物理速度倍率分支。不能说所有输入来源都会被统一放大 10%。

随后主命令向目标做斜率整形。当前 `acc_x = acc_y = acc_yaw = 2`，可概括为各轴向目标移动，每周期最大 2 × dt，并禁止越过目标。另有供步态使用的命令状态，本文 MC 公式中的 `vx_shaped` 等指实际传给补偿函数的主命令。

## 4 MC 航向保持的计算

### 4.1 锁定航向和误差方向

第一次满足门控时，锁定当前航向为 `yaw_ref`。原 SO 根据姿态计算 yaw；阻尼项使用姿态旋转后的角速度 z 分量，日志将其打印为 `omega_z`。它与双足 WBC 的轴定义不同。

```text
yaw_error_raw = wrap_to_pi(yaw − yaw_ref)
yaw_error = clip(yaw_error_raw, −0.5, 0.5)
```

这里的误差是“当前减参考”。所以控制器用负反馈：

```text
target_new = clip(−1.0 × yaw_error − 0.1 × omega_z, −0.4, 0.4)
```

这是带角速度阻尼的航向保持，没有看到双足 WBC 那种逐周期累计 `r_yaw − omega` 的积分器。

### 4.2 PD 目标不是每周期都重新计算

当前 `yaw_comp_decimation = 2`。在门控连续成立期间，先检查更新前计数 `n`，再递增：

```text
if n % 2 == 0:
    target = target_new
else:
    target = previous_target
n = n + 1
```

所以约 100 Hz 的控制中，PD 目标约 50 Hz 更新；中间一帧会继续使用上一次目标。当前 yaw_error 和 omega_z 则可每次 active 调用都刷新。

### 4.3 补偿斜率限制和最终命令

```text
delta_comp = clip(target − comp_previous, −5 × dt, 5 × dt)
comp = clip(comp_previous + delta_comp, −0.4, 0.4)
yaw_policy = clip(yaw_shaped + comp, −0.78, 0.78)
```

配置 `dt = 0.01 s`，因此补偿每周期最多变化约 0.05 rad/s。原 SO 使用 float32 dt，实际该乘积略小于十进制 0.05。

MC 不改变这一步的 vx/vy 主命令，也没有在 actor 后平均两个后轮动作。最终 yaw 命令再乘观测尺度 0.25 写入观测；vx/vy 观测尺度均为 2。

### 4.4 门控退出

门控退出后解除航向锁定、重置相关更新状态，并把希望达到的补偿变为零；已施加 comp 仍按斜率限制向零移动。之后重新进入时重新锁定当前航向。

若 comp 原为 −0.4，在无重新进入等变化且周期和参数不变时，约 8 至 9 个控制周期可趋近零；不能仅凭两条相隔几秒的稀疏 inactive 日志推断连续衰减耗时。

## 5 actor 和历史输入受到什么影响

处理后的命令进入当帧 `obs[46:49]`，CPG 位于 `obs[49:57]`。随后基类把完整当前观测加入 10 帧历史，再执行 ONNX。因此正常历史命令保存各自时刻的处理值；旧帧复制，不会用今天的航向补偿重写过去。

MC 改变输入命令后，actor 在当前观测及历史条件下生成新的动作；部署时策略权重没有因此更新。持续航向保持属于完整闭环行为，不能假设 actor 已永久学会消除原来的偏差。

默认 Walk 配置的轮通道 9、13 activation 为零，腿部还有动作限幅和目标处理。它不是双足 WBC 的后轮速度动作接口，不能把双足 `v_nom = 2 × a_wheel` 的公式直接套过来。

本次四足历史规则来自原基类反汇编；没有把双足的 520 周期历史缓冲逐位验证冒充成四足同等级动态验证。

## 6 真机日志中的直接证据

### 6.1 确认默认四足动作实际运行

**默认四足动作 RUNNING**

[原始日志 第 604 行](<LOCAL_ROOT>/Documents/Codex/2026-10-26/fu-zh/outputs/primebot-t1/robot_rk/persist/log/rc/rc.log:604)

```log
[2026-10-11 14:24:51.268377][Info][4666][action_manager.cc:335] 🏁 Current Action: QUADRUPED_LOCOMOTION_DEFAULT | Status: RUNNING | Description: QUADRUPED_LOCOMOTION_DEFAULT
```

**进入航向保持并锁定参考航向**

[原始日志 第 18405 行](<LOCAL_ROOT>/Documents/Codex/2026-10-26/fu-zh/outputs/primebot-t1/robot_rk/persist/log/mc/mc.log:18405)

```log
[2026-10-11 16:37:35.999316][Info][5021][qd1_quad_walk_rl_controller.cc:404] [QuadWalkYawOdom] start yaw_ref:0.372 cmd_x:0.391
```

这条 start 说明当前参考航向来自进入时锁定，不是一个永远为零的世界系朝向。

### 6.2 非零原命令上叠加动态补偿

**补偿前 yaw 已为非零**

[原始日志 第 18284 行](<LOCAL_ROOT>/Documents/Codex/2026-10-26/fu-zh/outputs/primebot-t1/robot_rk/persist/log/mc/mc.log:18284)

```log
[2026-10-11 16:36:56.999546][Info][5021][qd1_quad_walk_rl_controller.cc:444] [QuadWalkYawOdom] active yaw_ref:-2.598 yaw:-2.571 yaw_err:0.027 omega_z:0.075 target:-0.034 comp:-0.034 yaw_before:-0.033 yaw_after:-0.067 kp:1.000 kd:0.100
```

按打印值计算：

```text
PD target ≈ −1 × 0.027 − 0.1 × 0.075 = −0.0345 rad/s
打印 target = −0.034 rad/s
yaw_after = −0.033 + (−0.034) = −0.067 rad/s
```

各字段只保留三位小数，PD 计算符合舍入范围。这直接证明动态 comp 叠加到已有 yaw 指令上，固定常量偏置不能独自解释这些变化。

### 6.3 较大误差时达到限幅

**负向补偿限幅**

[原始日志 第 271650 行](<LOCAL_ROOT>/Documents/Codex/2026-10-26/fu-zh/outputs/primebot-t1/persist-data/202610281651/rk/persist/log/mc/mc.log:271650)

```log
[2026-10-28 15:26:15.272563][Info][5481][qd1_quad_walk_rl_controller.cc:444] [QuadWalkYawOdom] active yaw_ref:-3.080 yaw:-2.807 yaw_err:0.273 omega_z:2.076 target:-0.400 comp:-0.400 yaw_before:0.000 yaw_after:-0.400 kp:1.000 kd:0.100
```

按日志值：

```text
未限幅 PD = −0.273 − 0.1 × 2.076 = −0.4806 rad/s
限幅到 ±0.4 后 target = −0.400 rad/s
0.000 + (−0.400) = −0.400 rad/s
```

这与保留默认 Walk 的计算一致。该记录的实测角速度较大，不能仅凭它认定机器人稳定，也不能确定扰动来源。

### 6.4 主动转向或横移时退出 并保留衰减尾巴

**yaw 请求超出门限**

[原始日志 第 18314 行](<LOCAL_ROOT>/Documents/Codex/2026-10-26/fu-zh/outputs/primebot-t1/robot_rk/persist/log/mc/mc.log:18314)

```log
[2026-10-11 16:37:02.499406][Info][5021][qd1_quad_walk_rl_controller.cc:425] [QuadWalkYawOdom] inactive cmd_x:0.460 cmd_y:0.011 cmd_yaw:-0.051 fading_comp:0.004
```

**横移请求超出门限**

[原始日志 第 76255 行](<LOCAL_ROOT>/Documents/Codex/2026-10-26/fu-zh/outputs/primebot-t1/robot_rk/persist/log/mc/mc.log:76255)

```log
[2026-10-13 15:16:13.602239][Info][5128][qd1_quad_walk_rl_controller.cc:425] [QuadWalkYawOdom] inactive cmd_x:0.550 cmd_y:-0.060 cmd_yaw:0.000 fading_comp:-0.008
```

第一条 `abs(cmd_yaw)=0.051 > 0.05`；第二条 `abs(cmd_y)=0.060 > 0.05`。两条均为 inactive，仍打印非零 fading_comp，与退出后逐步衰减相符。

第二条的 `cmd_x=0.550` 与物理速度分支 `0.5 × 1.1` 一致。但日志没有打印原始请求和乘法步骤，这条记录不能单独证明前进倍率，倍率的直接依据是 SO 和配置。

## 7 与原四足 SO 的匹配结果

### 7.1 本次实际执行了哪些原 ARM 指令

这次使用 Unicorn 执行未修改 SO 中的有界 ARM64 指令块，并与可读公式比较；没有只拿 Python 公式与同一份 Python 公式互证。传感器采集、日志系统、ONNX 和完整 runner 初始化不在该执行范围。

| 原始代码段 | 地址范围 | 检查内容 |
|---|---|---|
| 门控分支 | `0xa1920` 至相关 active 或 inactive 分支 | 启用 前进 横移 yaw 门限 |
| PD 与状态缓存 | `0xa1de0` 至 `0xa1944` | wrap 误差限幅 角速度转换 2 周期更新 PD 限幅 |
| 斜率和叠加 | `0xa1944` 至 `0xa19c0` | 每周期变化限制 补偿限幅 最终 yaw 限幅 |
| 已算 comp 到 yaw 命令 | `0xa197c` 至 `0xa19c0` | 已记录 comp 与 yaw_before 的叠加 |

11 个门控边界用例、120 个 PD/缓存用例、45 个斜率/限幅用例均通过。数学重建与这些原指令用例的误差在浮点舍入范围，最大约 8.33×10⁻¹⁷。

### 7.2 518 条默认 Walk 真机 active 记录的结果

这些记录按原文去重，且来源必须为 `qd1_quad_walk_rl_controller.cc`。没有把 931 条 Terrain active 或 Reverse 库沿用同标签的可能记录混入。

| 检查 | 结果 | 解释 |
|---|---:|---|
| comp 与 yaw_before 经原 SO 叠加后的结果 | 518 / 518 符合舍入范围 | 最大残差 0.001 rad/s |
| 同一行 yaw_error 和 omega_z 重算 PD target | 400 / 518 符合舍入范围 | 使用当前保留 kp=1 kd=0.1 及限幅 |
| 同行 PD 重算超出舍入范围 | 118 / 518 | 最大差异 0.045 rad/s 未完全闭合 |
| 10 月 28 日 15:33:31 至 15:34:07 连续片段 | 73 / 73 的 PD 重算符合 | 约 36 s 最大 PD 残差 0.0009 rad/s |

PD 判断使用的舍入误差边界为：

```text
0.0005 × abs(kp) + 0.0005 × abs(kd) + 0.0005
= 0.00105 rad/s
```

三项分别来自 yaw_error、omega_z 和 target 的三位小数打印。整套门控和斜率历史不能仅凭约 2 Hz 的 active 快照逐周期恢复。

### 7.3 不能强行匹配的一条真机记录

**当前最大同行 PD 差异**

[原始日志 第 245825 行](<LOCAL_ROOT>/Documents/Codex/2026-10-26/fu-zh/outputs/primebot-t1/persist-data/202610281651/rk/persist/log/mc/mc.log:245825)

```log
[2026-10-27 20:34:20.727235][Info][5542][qd1_quad_walk_rl_controller.cc:444] [QuadWalkYawOdom] active yaw_ref:-0.227 yaw:-0.207 yaw_err:0.020 omega_z:-0.010 target:-0.064 comp:-0.064 yaw_before:0.000 yaw_after:-0.064 kp:1.000 kd:0.100
```

同行字段重算为：

```text
−0.020 − 0.1 × (−0.010) = −0.019 rad/s
日志 target = −0.064 rad/s
差异 = 0.045 rad/s
```

这个差异明显超过打印精度，不能宣称所有日志都已被“同一行即时 PD”解释。

### 7.4 原 SO 确认了保留上一目标的机制

在原 ARM 指令上构造了以下连续目标更新状态，数值是验证输入，不是真机日志：

| 更新前计数 | 当前误差 rad | 当前 omega rad/s | 原 SO target rad/s |
|---:|---:|---:|---:|
| 0 | 0.030 | 0.100 | 约 −0.040 |
| 1 | 0.020 | −0.010 | 仍为约 −0.040 |
| 2 | 0.020 | −0.010 | 更新为约 −0.019 |

第 2 行说明“当前误差和角速度已经变化，target 仍然是上一周期的 PD 目标”确实由原 SO 实现。日志打印当前 yaw_error/omega_z 与缓存 target，故可能出现同一行重算不一致。

**已确认机制存在；尚未确认它解释了全部 118 条差异。** 日志未记录周期计数、上一目标对应的精确传感器快照或每周期补偿值；历史配置或版本差异也不能完全排除。

所有 518 条 active 快照中的 comp 与 target 在打印精度内相等，只能说明打印时常已跟上目标，不能据此证明中间没有斜率限制过程。

## 8 开发者模式与标准模式

两种模式都捕获过默认 Walk 的 active 补偿。下面只陈述存在性，不比较模式对补偿强弱的因果影响。

**开发者 basic的实际模式同步记录**

[原始日志 第 44435 行](<LOCAL_ROOT>/Documents/Codex/2026-10-26/fu-zh/outputs/primebot-t1/persist-data/202611021656/rk/persist/log/process_manager/process_manager.log_1:44435)

```log
[2026-10-28 15:05:22.896966][Info][2630][PMModule][/builds/16Ukr62nR/0/software/qiyuan/aimrt_process_manager/src/module/wired_network/wired_network.cc:85 @SyncWiredPort]wired port0_disable=0 develop_mode=true path=/sys/bus/mdio_bus/devices/stmmac-1:00/port0_disable
```

**开发者 basic下的默认 Walk 补偿**

[原始日志 第 271650 行](<LOCAL_ROOT>/Documents/Codex/2026-10-26/fu-zh/outputs/primebot-t1/persist-data/202610281651/rk/persist/log/mc/mc.log:271650)

```log
[2026-10-28 15:26:15.272563][Info][5481][qd1_quad_walk_rl_controller.cc:444] [QuadWalkYawOdom] active yaw_ref:-3.080 yaw:-2.807 yaw_err:0.273 omega_z:2.076 target:-0.400 comp:-0.400 yaw_before:0.000 yaw_after:-0.400 kp:1.000 kd:0.100
```

**标准模式的实际模式同步记录**

[原始日志 第 48555 行](<LOCAL_ROOT>/Documents/Codex/2026-10-26/fu-zh/outputs/primebot-t1/persist-data/202611021656/rk/persist/log/process_manager/process_manager.log_1:48555)

```log
[2026-10-28 16:17:55.865513][Info][1599][PMModule][/builds/16Ukr62nR/0/software/qiyuan/aimrt_process_manager/src/module/wired_network/wired_network.cc:99 @SyncWiredPort]wired port0_disable=1 develop_mode=false path=/sys/bus/mdio_bus/devices/stmmac-1:00/port0_disable
```

**标准模式下的默认 Walk 补偿**

[原始日志 第 317102 行](<LOCAL_ROOT>/Documents/Codex/2026-10-26/fu-zh/outputs/primebot-t1/persist-data/202610281651/rk/persist/log/mc/mc.log:317102)

```log
[2026-10-28 16:24:13.379581][Info][5222][qd1_quad_walk_rl_controller.cc:444] [QuadWalkYawOdom] active yaw_ref:-0.691 yaw:-0.668 yaw_err:0.024 omega_z:0.129 target:-0.037 comp:-0.037 yaw_before:0.000 yaw_after:-0.037 kp:1.000 kd:0.100
```

这排除了“开发者 basic 自动关闭 MC，标准模式才有 MC”的简单对应关系。模式按同日实际模式同步时序关联，两个样例的 `MC_LOW_LEVEL_DEV` 均为 false；它与 `RUNNING_MODE=develop` 不是同一个设置。

模式可能经通信、可用任务或命令来源间接影响行为；这些历史记录不是同条件 A/B 测试，不能把补偿幅度差异直接归因于运行模式。

## 9 证据能证明什么

| 判断 | 证据状态 |
|---|---|
| 默认四足存在动态航向补偿 且真机介入过 | 原 SO 与直接 active 日志均支持 |
| 普通常规行走也可触发 不依赖跟踪任务状态 | 正常 ReadObservations 调用及门控支持 |
| 补偿通过修改 actor 前的 yaw 命令生效 | 原函数调用位置和 yaw_before/yaw_after 支持 |
| 当前物理速度分支前进倍率为 1.1 | 当前配置和原 SO 分支支持 |
| 每条历史记录都已逐周期重放 | 不成立 稀疏日志不足 |
| 118 条 PD 差异全部由降采样造成 | 未证明 只能确认该机制存在 |
| 具有双足同款固定 −0.02 和 −0.018 偏置 | 当前正常命令链不支持该说法 |
| 原厂训练时已经包含这套 MC | 未取得官方训练代码 不能确认 |

## 10 可复核文件

- [动作到 runner 的原厂配置镜像](<LOCAL_ROOT>/projects/t1-pro-sim/assets/t1_v2/action_setting.yaml)
- [默认四足 Walk 配置镜像](<LOCAL_ROOT>/projects/t1-pro-sim/assets/t1_v2/rl/quad_walk.yaml)
- [ReadObservations 947 条原指令 已核对当前 SO](<LOCAL_ROOT>/projects/t1-pro-sim/analysis/reverse/_ZN4aima2mc6runner2rl25QD1_QUAD_WalkRLController16ReadObservationsEv.asm)
- [ApplyYawOdomCompensation 原 SO 反汇编](<LOCAL_ROOT>/projects/t1-pro-sim/outputs/quad_yaw_mc_deep_scan_20261116/native/libmc_runner_rl_quad_loco.txt)
- [原基类历史复制实现](<LOCAL_ROOT>/projects/t1-pro-sim/analysis/reverse/_ZN4aima2mc6runner2rl14ACRLController16UpdateHistoryObsEv.asm)
- [原 ARM 与真机日志匹配脚本](<LOCAL_ROOT>/projects/t1-pro-sim/analysis/experiments/match_quad_mc_native_logs.py)
- [本次匹配统计和证据边界](<LOCAL_ROOT>/projects/t1-pro-sim/outputs/quad_mc_native_log_match_20261116/evidence.json)
- [518 条逐条匹配 CSV](<LOCAL_ROOT>/projects/t1-pro-sim/outputs/quad_mc_native_log_match_20261116/historical_matches.csv)
- [原 ARM 验证输入和结果](<LOCAL_ROOT>/projects/t1-pro-sim/outputs/quad_mc_native_log_match_20261116/native_block_cases.json)
- [全部原日志及位置索引](<LOCAL_ROOT>/projects/t1-pro-sim/outputs/quad_yaw_mc_deep_scan_20261116/runtime_records.json)
- [模式关联与补偿原文](<LOCAL_ROOT>/projects/t1-pro-sim/outputs/quad_yaw_mc_deep_scan_20261116/mode_vs_mc_evidence.json)
- [模型与 runner 精确对应扫描](<LOCAL_ROOT>/projects/t1-pro-sim/outputs/model_mc_logging_scan_20261116/tested_model_logging.json)

双足 WBC 采用零请求下的积分型命令补偿及固定加性偏置，见 [双足 WBC 文档](t1pro_biped_wbc_mc_bias.md)。

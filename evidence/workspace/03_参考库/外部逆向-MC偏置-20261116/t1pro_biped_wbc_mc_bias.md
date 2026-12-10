# T1 Pro 双足 WBC 的 MC 与部署偏置处理

整理日期：2026 年 11 月 16 日。本文说明保留原厂部署的正常双足 WBC 命令链，重点为下肢和后轮。公式是根据原 SO 还原的可读表达，不是厂商公开训练代码。

**核心结论：MC 先根据反馈修改策略命令，再加固定部署偏置，随后构造当前观测和历史窗送入 ONNX。MC 本身没有在 ONNX 后把左右轮动作取平均。actor 后另有动作限幅、屏蔽、目标缩放、启动过渡和摩擦补偿。**

真机日志确认双足 WBC 实际运行过，但本批记录没有直接捕获逐帧 MC 门控或修正量。原 SO 离线执行、真机传感器条件回放和真机原始日志分别列出，不能互相替代。

## 1 适用模型和证据范围

| 项目 | 保留版本 |
|---|---|
| 动作 | `BIPED_LOCOMOTION_WBC` |
| runner | `rl_bi_loco_wbc` |
| 动态库 | `libmc_runner_rl_bi_loco_wbc.so` |
| 配置 | `qd1_t2d0/rl/bi_wbc_run.yaml` |
| 策略 | `wbcterrain2026092602.onnx` |
| 控制周期 | 配置 0.01 s，约 100 Hz |
| ONNX 输入 | 当前观测 `[1,49]`，历史 `[1,490]` |
| ONNX 输出 | `action [1,14]` |

版本指纹：

```text
SO SHA256
3a00a9083ef2c148dfb092802a9144d1bb3d1fe68628d0bc639ee6d4f47c9ce9
SO Build ID
ae69302c0ce479bf55a49efd583fc072ac6fbaa0
YAML SHA256
13782d21cf8f8c4fe59e2ff0768350d24084ec5269e6734aa9d9c913f6410179
ONNX SHA256
299db1f91fc9fcd4026524bc5b1b0f873b4f91f6c8fb672383054aa4c5e63b8b
```

配置和权重描述的是目前保留部署。历史日志未逐帧记录权重哈希，不能据此保证每个历史时刻都使用完全相同的文件。

## 2 命令到动作执行的顺序

1. 读取当前外部请求和有效来源，处理超时及交互覆盖。
2. 根据来源完成归一化映射或物理速度限幅，并进行加减速整形。
3. 从轮编码器和 IMU 更新 MC 状态，检查冷却与各轴门控，叠加动态补偿。
4. 发布 moving 状态及现成的 `[WithOdom]` Debug 日志；此处尚未加固定部署偏置。
5. 加 `bias_vx` 和 `bias_dyaw`，缩放成策略观测命令。
6. 把当前完整观测加入历史队列，再执行 ONNX。
7. 对 actor 输出限幅和屏蔽，生成关节位置或轮速度目标。
8. 执行启动过渡和关节摩擦补偿，发布位置、速度、PD 增益及计算出的 PD effort。
9. 将处理后的归一化动作保留给下一帧 last-action；它不是最终物理轮速目标。

本文后续令 `r_x`、`r_yaw` 表示第 2 步完成后、MC 之前的命令；它们不一定等于最新外部消息中的原始数值。

## 3 MC 之前的命令整形

正常物理速度来源的主要限制为：`vx ∈ [−1.4,1.4] m/s`，`yaw ∈ [−3,3] rad/s`。前进和后退比例均为 1.0。部分来源使用归一化映射，不能把归一化摇杆量直接当作 m/s。

正常命令分支还有转向与前进耦合限速：

```text
vx_cap = max(0, 1.4 − 0.3 × abs(yaw_target))
vx_target = clip(vx_target, −vx_cap, vx_cap)
```

前进加速和减速基准均为 1 m/s²；触发上述耦合限速时，相关加速度再乘 0.5。yaw 加速度随当前 yaw 及变化方向整形，不能把原始非零请求撤销的时刻直接视为内部命令已精确归零的时刻。当前辅助命令为零；本文不把它解释为普通横移速度。

交互覆盖、模式退出和命令来源仲裁是前置分支。本文不展开上肢，但存在覆盖命令时，应以最终进入 MC 的 `r` 判断门控。

## 4 前后方向补偿

### 4.1 速度与累计状态

设两后轮关节实测角速度为 `dq_RL`、`dq_RR`，轮半径 `R = 0.07 m`：

```text
v_encoder = −R / 2 × (dq_RL + dq_RR)
          = −0.035 × (dq_RL + dq_RR)
X ← clip(X + v_encoder × dt, −10, 10)
```

`v_encoder` 是编码器换算速度，不是世界系机体真值速度。轮子滑动、机体俯仰和腿部运动都会影响它，因此不能仅凭 `X` 判断真实地面漂移。

### 4.2 门控和补偿

正常冷却结束后：

```text
gate_x = abs(r_x) < 0.0001 AND abs(v_encoder) < 0.3
bound_x = 0.005 + 0.5 × abs(X)
C_x = −clip(0.05 × X − kd_x × v_encoder, −bound_x, bound_x)
kd_x = −0.00
```

目前每周期更新前后补偿，`odom_comp_decimation = 1`。门控不满足时，相关累计状态和前后修正清零。

注意 `max_vel_x = 0.005` 是补偿边界中的基值，边界还会随 `abs(X)` 增加。不能把它解释为前后补偿始终最多只有 0.005 m/s。

## 5 转向方向补偿

### 5.1 门控和累计公式

设 `omega` 为该双足坐标约定下的实测 yaw 角速度。当前实现对应 torso 原始 IMU 的 body-x 方向；不能直接套四足的 body-z。

```text
gate_yaw = abs(r_yaw) < 0.0001 AND abs(omega) < 0.2
S ← clip(S + r_yaw − omega, −2, 2)
C_yaw = clip(0.05 × S, −0.5, 0.5)
```

**这里的累计式没有再乘 dt。** 配置周期约 0.01 s 时，等效积分增益为 `0.05 / 0.01 ≈ 5 s⁻¹`。迁移控制频率时直接复制 0.05 会改变补偿速度。

虽然输出配置限幅是 ±0.5 rad/s，但累计器先限制在 ±2，因此当前参数实际给出 `abs(C_yaw) ≤ 0.1 rad/s`。

转向门控不要求前进速度为零。因此常规直行时，只要内部 yaw 请求接近零且实测角速度低于门限，yaw MC 仍可介入。它不以跟踪或跟随任务为前提。

### 5.2 为什么会逐渐到某个修正值

例如 `S = −0.58` 时，`C_yaw = −0.029 rad/s`。这不是内置的 −0.029 目标；它是反馈误差逐步累计得到的状态。闭环使 `omega` 接近期望后，新增累计趋近零，已有修正可以保留。

这也解释了部署时需要继续保留 MC：ONNX 权重并没有因运行补偿而在线训练。某时刻看起来左右轮更均衡，不代表去掉 MC 后 actor 仍会独立维持同样状态。

### 5.3 冷却与撤销

切换进入 WBC 后配置有约 1 s 的补偿冷却。原 SO 使用 float32 周期计算计数，本版本实测为 **101 个控制周期**。冷却期间累计器被重置、动态补偿为零；固定偏置仍然存在。Debug 门控字段即使为 true，也不能仅凭它排除冷却。

转向门控失效时，`S` 和相关 yaw 累计状态清零，动态 yaw 修正撤去。它不同于四足默认 Walk 退出后将残余补偿逐步衰减的实现。

`odom_enable_x = 0.3`、`odom_enable_yaw = 0.2` 是速度门限，不是布尔总开关。本项目离线关闭补偿时使用过私有配置覆盖；不能把该实验选项当成已经发现的原厂界面开关。

## 6 固定部署偏置的位置和意义

```text
vx_policy  = r_x   + C_x   − 0.020       # m/s
yaw_policy = r_yaw + C_yaw − 0.018       # rad/s

obs[46] = 2.0 × vx_policy
obs[48] = 0.25 × yaw_policy
```

偏置在 MC 门控和动态补偿之后加入，因此它不会让“内部零请求”因为多了 −0.018 就退出 MC。外部静止、冷却期间或动态补偿为零时，策略仍可能收到 `vx = −0.020`、`yaw = −0.018`。

若原始内部 yaw 请求为零、动态补偿为 −0.029，则策略命令为：

```text
yaw_policy = 0 − 0.029 − 0.018 = −0.047 rad/s
```

固定值来自当前部署 YAML。在已检查的正常 WBC 命令链中，没有看到逐帧更新这两个配置偏置的机制。它们可以随配置或版本变化，但不能与动态累计器混同。

现有文件未说明偏置是训练时保留、仿真标定还是真机标定得到；不能由部署代码反推出官方训练过程。

## 7 历史帧和 actor 后的输出

### 7.1 历史命令是当时真正送入 actor 的命令

10 帧历史按旧到新排列，包含本帧。每一帧的命令槽保存该时刻经过 MC、固定偏置及观测缩放后的值。补偿变化后，只添加新帧，不把旧帧命令改成当前值。

本项目从完整原 SO 的历史缓冲读取了 520 个周期，共 254800 个 float32 值：首窗重复首帧、最新帧等于当前观测、保留旧帧不变，全部按位一致。这是合成输入下的原 SO 离线执行证据，属于实现验证，不是真机 MC 历史日志。

### 7.2 actor 动作到后轮目标

令 `a_raw` 为 ONNX 输出，`a` 为限幅和屏蔽后的归一化动作。下式针对当前 WBC 后轮通道 9 和 13：

```text
a = mask × clip(a_raw, −20, 20)
v_nom = 2 × a_wheel                       # rad/s
tau_0 = 0.5 × (v_nom − dq_wheel)           # N·m
delta_tau = clip(tau_0, −0.8, 0.8)        # N·m
v_final = v_nom + delta_tau / 0.5         # rad/s
```

这段是轮执行层的摩擦补偿，MC 没有直接执行“左右轮输出取平均”。最终目标与 actor 原始值不同，还包含动作尺度和摩擦修正；即使关闭 MC，也不能直接把原始 actor 数值当作最终 rad/s。

腿部主要为 `q_target = q_default + scale × a`。下肢 hip-roll 动作通道 6 和 10 被屏蔽；hip-pitch 和 knee 的动作尺度均为 0.2。启动前 15 帧还有基于上一帧已发布 PD effort 的目标过渡，约 0.15 s。配置注释中的“1 s”不能覆盖实际 15 × 0.01 s。

last-action 回填的是限幅和屏蔽后的 `a`，在目标尺度、启动过渡和摩擦补偿之前。后处理没有把最终轮速目标写回 last-action，也没有追溯修改过去的历史帧。

0.8 N·m 是摩擦补偿增量限幅，不是电机总力矩额定值；发布 effort 的 PD 计算也不能直接当成传感器实测力矩或另一个确定会再次相加的硬件前馈项。

## 8 真机日志证据

### 8.1 双足 WBC 实际运行过

**WBC 进入**

[原始日志 第 180486 行](<LOCAL_ROOT>/Documents/Codex/2026-10-26/fu-zh/outputs/primebot-t1/persist-data/202611021656/rk/persist/log/mc/mc.log:180486)

```log
[2026-11-02 16:01:20.206580][Info][5155][qd1_bi_wbc_rl_controller.cc:82] QD1_BI_WBCRLController::PreRunOnce
```

**WBC 退出**

[原始日志 第 186210 行](<LOCAL_ROOT>/Documents/Codex/2026-10-26/fu-zh/outputs/primebot-t1/persist-data/202611021656/rk/persist/log/mc/mc.log:186210)

```log
[2026-11-02 16:48:27.978450][Info][5155][qd1_bi_wbc_rl_controller.cc:655] QD1_BI_WBCRLController exit wait target steps=20 (vx=0.000, yaw=0.000, min=20, max=100)
```

这些原文确认 runner 实际进入和退出。退出打印的 `vx=0`、`yaw=0` 不等于 actor 收到的加偏置命令为零，也没有给出该时刻的 MC 累计器。

### 8.2 为什么没有捕获到 MC 逐帧打印

原 SO 中确有以下日志格式，但这行是二进制中的格式串，**不是已捕获真机输出**：

```text
[WithOdom] source={}, is_moving={}, cmd=({},{},{}), x_odom={}, yaw_odom={}
```

其位置在 MC 后、固定偏置前，日志级别是 Debug，数值等级 1。`x_odom` 和 `yaw_odom` 参数是布尔门控标志，不是位移和角度累计值。

如果实际捕获到两者均为 false，只能说明该次调用的这两个门控标志为假，不能推断固定部署偏置也为零，更不能视为所有 MC 或执行层补偿都关闭。本批真机日志并没有捕获这样的逐帧布尔记录。

**11 月 2 日保留启动转储中的默认日志级别**

[原文件 第 178107 至 178110 行](<LOCAL_ROOT>/Documents/Codex/2026-10-26/fu-zh/outputs/primebot-t1/persist-data/202611021656/rk/persist/log/mc/mc.log:178107)

```text
log:
  core_lvl: Info
  default_module_lvl: Info
  backends:
```

默认 Info 会过滤这类 Debug 输出。这支持“缺日志可能由日志级别造成”，但不能证明整个历史运行期间从未发生模块级覆盖。

广泛检索覆盖原真机包内约 298.7 万行去重 MC 文本日志、155 份唯一 systemd journal，以及 MCAP 目录；未找到双足直接门控或补偿量消息。506 个 MCAP 文件副本中，485 个可读完整 summary，其余损坏或缺尾部文件做了可恢复部分检索；缺失尾部仍然未知。注册过 RL debug 通道的文件也没有实际 debug 消息。

保留配置中的 RL debug 发布项如下，它是配置证据，不是运行时发布成功证据：

**RL debug 发布配置处于注释状态**

[原文件 第 154 至 159 行](<LOCAL_ROOT>/Documents/Codex/2026-10-26/fu-zh/outputs/primebot-t1/robot_rk/software/mc/bin/cfg/mc_T1.yaml:154)

```text
      # - name: rl_debug
      #   topic: /aima/mc/rl/debug
      #   enable: true
      #   frequency: 10
      #   executor: com_data_pub
      #   print_interval: 0
```

### 8.3 MCAP 的直接状态证据及边界

以下是原真机 MCAP 消息的字段解码摘录，不是控制器文本打印。三个消息时间接近，但不是一个共同的 policy tick。

[原 MCAP](<LOCAL_ROOT>/Documents/Codex/2026-10-26/fu-zh/outputs/primebot-t1/persist-data/202611021656/rk/persist/bag/aimrtbag_20261102_160009/aimrtbag_20261102_160218.mcap)

```json
[
  {
    "topic": "/aima/hal/joint/state",
    "log_ns": 1793607910000021660,
    "wall": "2026-11-02T16:25:10.000022+08:00",
    "wheels": [
      {
        "name": "RL_FOOT_Joint",
        "velocity": -0.131866455078125
      },
      {
        "name": "RR_FOOT_Joint",
        "velocity": -0.07326126098632812
      }
    ],
    "encoder_forward_m_s": 0.0071794700622558605
  },
  {
    "topic": "/aima/hal/imu/torso/state",
    "log_ns": 1793607910001951878,
    "wall": "2026-11-02T16:25:10.001952+08:00",
    "imu_body_omega_xyz": [
      -0.010541614145040512,
      0.013942727819085121,
      -0.0016171043971553445
    ],
    "biped_yaw_rate_rad_s": -0.010541614145040512
  },
  {
    "topic": "/aima/mc/common/state",
    "log_ns": 1793607910002856209,
    "wall": "2026-11-02T16:25:10.002856+08:00",
    "action": "BIPED_LOCOMOTION_WBC",
    "source": "pnc",
    "timeout_ms": 1000,
    "moving": false,
    "fallen": false,
    "lifted": false,
    "held": false
  }
]
```

该时刻 action 为 WBC、moving=false；轮速换算约 0.00718 m/s，双足 yaw 角速度约 −0.01054 rad/s。这两个测量量满足配置的速度门限。

**它们不能直接证明门控已开或某个具体补偿值。** 尚缺该周期实际使用的整形后命令、冷却计数、覆盖状态和累计器。`moving=false` 表达控制意图，不是“机体绝对不动”，也不是“MC 关闭”。

16:25:10 起 20 s 静止片段的最后记录请求为 16:24:36.214 的零 PNC 请求，片段内没有新请求，已超过 1000 ms 输入有效期。因此不能描述成“持续有效的零请求流”。分析依赖当时超时后的控制行为。

### 8.4 用真机传感器回放得到的间接证据

已有离线条件回放固定实测状态和反算动作历史，仅改变策略命令构造，再比较最终轮速目标。后 10 s 的 121 个保留时刻结果如下：

| 条件 | 最终轮速目标 RMSE rad/s |
|---|---:|
| 仅保留固定部署偏置 | 0.423360 |
| 实测轮速和 IMU 驱动 MC 方程回放 再加偏置 | 0.051591 |
| 另行拟合的固定命令 对照条件 | 0.041493 |

MC 条件回放更接近记录，提供了支持其参与的间接证据。但额外固定命令同样能拟合，故不能仅凭该静止片段唯一识别 MC。结果还依赖保留模型与当时运行版本相符、无未记录覆盖或重置，以及近似传感器时序成立。

这些数值不是新做的真机 MC 开关实验，不能据此断定 MC 造成或消除了前后摆动。

## 9 原 SO 验证和可复核来源

原 SO 正常调用链已经在离线环境执行过 Init、PreRunOnce、Run、ONNX 和 WriteActions。520 个合成周期的重建比较中，策略命令和 last-action 观测误差为零，最终轮速度目标最大误差约 5.25×10⁻⁶ rad/s。该环境使用最小上下文，不包含完整任务仲裁、真实物理或电机固件。

| 实现位置 | 原 SO 虚拟地址 |
|---|---|
| 轮速等状态累计 CalculateDelta | `0xb1260` |
| WBC ReadObservations | `0xb8030` |
| MC 冷却 门控和补偿所在区域 | `0xb8400` 附近及分支 |
| WithOdom 调用点 | `0xb846c` |
| 固定偏置和命令观测写入 | `0xb8480–0xb84d0` |
| WithOdom 发布辅助函数 | `0x109900` |
| 历史队列更新 | `0x1085f0` |

- [原厂 WBC 配置镜像](<LOCAL_ROOT>/projects/t1-pro-sim/assets/t1_v2/rl/bi_wbc_run.yaml)
- [MC 可读重建实现](<LOCAL_ROOT>/projects/t1-pro-sim/src/t1_pro_sim/wbc_commands.py)
- [动作后处理可读重建实现](<LOCAL_ROOT>/projects/t1-pro-sim/src/t1_pro_sim/wbc_postprocessing.py)
- [WBC 原 SO 反汇编清单](<LOCAL_ROOT>/projects/t1-pro-sim/outputs/wbc_runner_audit_20261112/native_manifest.json)
- [完整链路原 SO 离线核验](<LOCAL_ROOT>/projects/t1-pro-sim/outputs/wbc_full_pipeline_20261116/pipeline_verification.json)
- [原 SO 历史缓冲逐位核验](<LOCAL_ROOT>/projects/t1-pro-sim/outputs/wbc_history_fill_20261116/verification.json)
- [转向累计原 ARM 指令核验](<LOCAL_ROOT>/projects/t1-pro-sim/outputs/wbc_mc_yaw_execution_20261116/verification.json)
- [双足真机 MC 深入证据](<LOCAL_ROOT>/projects/t1-pro-sim/outputs/real_wbc_mc_deep_audit_20261115/evidence.json)
- [真机条件回放与假设](<LOCAL_ROOT>/projects/t1-pro-sim/outputs/real_wbc_mc_deep_audit_20261115/conditional_mc_replay_evidence.json)
- [全真机日志搜索范围和缺失边界](<LOCAL_ROOT>/projects/t1-pro-sim/outputs/whole_hardware_mc_log_search_20261115/evidence.json)

## 10 对训练的判断

部署权重不因 MC 运行而在线更新。若重新训练，应明确模拟命令整形、动作处理、反馈历史及需要采用的外层补偿；完整闭环的能力不能当作裸 actor 的能力。

现有 SO 和 ONNX 不包含官方训练奖励、随机化分布或标定记录，不能证明官方训练使用了当前固定偏置。对于一个未知新策略，纠偏用固定速度 trim 需要结合其响应辨识，不能从本体参数直接得到这两个常数。

四足默认 Walk 使用不同门控和偏置形式，见 [四足默认模型文档](t1pro_quadruped_default_mc_bias.md)。

# 第2篇 核心模块

# 第14章 JointMux、OutputGuard 与 ModeTransition

> **本章位置**：R0t：唯一关节合成、物理守卫及模式过渡。本章沿用已确认的 Stage 1 C/R/X 结点编号和接口 E/I 编号；产品接口不在此重新定义字段。

> **Reading Example**：上电 `INIT/UNKNOWN` 后，task_engine 经 E01 申请 `quad_stand`；成功受理不等于站稳。随后 Nav/RC 经 E03/E05 申请有效速度输入，而 Q2B/B2Q、Balance 仍未开放。以下只描述已批准的设计合同，不宣称 Collie 硬件通过。

## 14.1 一句话职责

**JointMux 负责每个关节只有一个正常目标来源；ModeTransitionEngine 让获批控制模式在时间和设备 ACK 条件下连续交接；OutputGuard 每 5 ms 对唯一合成结果进行安全准入。**三者都是 mc_rt 同一个控制节拍中的逻辑模块，不是三个独立 writer。

## 14.2 在总图的位置（“你在这里”裁图）

本图只截取第1篇同一张静态或运行面主图的有关主节点，保留 **C0/C1/C2/R0/R1** 代码和原有含义。黄色节点为本章焦点；一个 R0w/R0t 框里的多个逻辑模块不是多个线程。

```mermaid
flowchart LR
 subgraph RUN["运行面 R0：第1篇运行主图裁图"]
  WORK["R0 Worker + Runner"]
  RT["R0 mc_rt：Snapshot / Arbiter / Switch / Mux / Guard"]
  SAF["R0 SafetyKernel"]
  HAL["R0 HAL/device_hal"]
  WORK -->|I12/I13：非阻塞候选/退出| RT
  RT -->|I10/I11：快照/参考| WORK
  SAF -.->|authorizes：I14 SafetyLease| RT
  RT -->|I18：normal writer only| HAL
 end
 classDef focus fill:#fff2c1,stroke:#ba7a12,stroke-width:3px,color:#1b1b1b
 class RT focus
```

**读图三句**：横向表示相邻定义或运行主体的已批准关系；纵向表示一处主节点内部的逻辑职责。实线表示运行数据或定义面读/查，虚线表示引用、实例化或许可（不是同步调用）；旁路保护不参与普通 Action 切换。失败时本章只拒绝/失效自己的结果，后继 RT/HAL 仍按自身设备安全合同保护。

## 14.3 做什么／不做什么

| 本章逻辑模块 | 负责 | 明确不负责 |
| --- | --- | --- |
| JointMux | 按 I09 Bundle/Ownership、I12 当前候选把 Primary 和允许 Overlay 合成唯一 JointTargetArray，未覆盖关节显式处理。 | 不使用最后写者赢，不把两个 Runner 同关节 POSITION/TORQUE 混合。 |
| ModeTransitionEngine | 在已批准的模式计划下做 RAMP_DOWN→NEUTRAL_TRANSFER→RAMP_UP→VERIFY，异步 I17 准备并在 I19 ACK 后确认。 | 不在未证实的设备能力下假设可安全切 POSITION/TORQUE/DAMPING，也不绕过 HAL。 |
| OutputGuard | 逐拍检验 I14 SafetyLease、I20 反馈、I29 SystemGate、命令模式、速率/力矩/增益/数值与 epoch，最后只允许 I18 一处正常发令。 | 不承担全局 E_STOP 权威，不代替设备独立 watchdog、真实硬限位或触地稳定证明。 |


## 14.4 内部设计

### 14.4.1 状态与数据所有权

| 逻辑模块 | 本模块拥有的数据、只读引用与生命周期 |
| --- | --- |
| JointMux | 每个关节唯一 primary/overlay owner 位图、当前目标模式、完整 joint_count。 |
| ModeTransitionEngine | 各关节模式阶段、批准的 mode plan/实际 ACK、斜坡时间与验证窗。 |
| OutputGuard | 已冻结安全限额、当前反馈/Lease 有效性、限幅/拒绝计数、保护路由结果。 |


### 14.4.2 正常运行路径（同一个“站起来”示例）

1. 站立 Action 的有效 I12 到达后，JointMux 按当前 Bundle mask 把目标组成一条完整关节命令；如果同时有头部 Overlay，则它只能写入明确不重叠的 slot。

2. ModeTransitionEngine 若检测到某些关节要切模式，先确认冻结计划和 I17 的设备准备状态；以批准的斜坡和物理反馈验证，直到 I19 明确 ACK 新模式才结束交接。

3. OutputGuard 每 5 ms 以 I14、I20、I29、I19 等事实判断当前目标是否能执行，经过所有检查才交 McRtControlLoop 发布 I18；这不是第4个设备 writer。

### 14.4.3 失败路径与隔离边界

1. mask 重叠或未覆盖承重关节禁止发布“随便沿用旧命令”；只能经已签发 neutral/fallback 合同或保护。

2. mode plan 未预备、HAL 返回 MODE_NOT_PREPARED、实际 torque/velocity 不满足过渡窗，停在可验证阶段或升级保护，不能继续 RAMP_UP。

3. OutputGuard 遇到 NaN/Inf、反馈过期、SystemState NOT_READY、SafetyLease 失效、错误 epoch 或超限，阻止正常目标；安全替代按形态与支撑批准，不能对 UNKNOWN 随意 SAFE_HOLD。

### 14.4.4 线程、周期与内存

| 职责 | 真实位置 | 周期/时效 | 内存及故障隔离 |
| --- | --- | --- | --- |
| JointMux / OutputGuard / ModeTransitionEngine | mc_rt.control_publish 同线程 | 200 Hz/5 ms；整段 RT 总预算2.1/5ms【设计】 | 固定 MAX_JOINTS≤64；无内存分配、锁或阻塞设备调用。 |
| 设备模式确认 | device_hal | I17 事件 + I19 ≥200 Hz 状态镜像【设计】 | HAL 原子接受合法新模式首帧，安全设备能力待测。 |

**时序证据等级**：Collie 50 Hz Worker/20 ms、15 ms 预算，200 Hz RT/5 ms、ZOH、25 ms 候选与退出决策年龄、100 Hz Safety/30 ms Lease、HAL 独立 watchdog 建议 15 ms，均是【设计/建议】。未提供 Collie 真机 WCET 或独立驱动器 HIL 波形；T1 100 Hz 只能作另外平台的对照。

## 14.5 上游接口（逐模块子表）

**14.5.1 JointMux 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I12](../03_INTERFACES.md#i12) | Candidate/JointTargetArray | Worker → RT | SPSC ring/SHM | 使用既有合同的输入/证据；50Hz；tick+15ms deadline，hold≤25ms。失败：旧epoch/NaN/mask/过期丢弃。 |
| [I24](../03_INTERFACES.md#i24) | RunnerManifest/ObsSpec/ActionSpec | Release → Registry/Loader | 签名只读资产 | 使用既有合同的输入/证据；启动/发布时。失败：SHA/spec/schema/后端不符拒绝。 |

**14.5.3 OutputGuard 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I12](../03_INTERFACES.md#i12) | Candidate/JointTargetArray | Worker → RT | SPSC ring/SHM | 使用既有合同的输入/证据；50Hz；tick+15ms deadline，hold≤25ms。失败：旧epoch/NaN/mask/过期丢弃。 |
| [I14](../03_INTERFACES.md#i14) | SafetyLease | SafetyKernel → RT | 只读SHM+撤销标志 | 使用既有合同的输入/证据；Safety100Hz/Lease30ms【设计】。失败：失租禁正常输出。 |
| [I20](../03_INTERFACES.md#i20) | JointState/IMU/Contact | device_hal → RT Snapshot | 反馈ring/SHM | 使用既有合同的输入/证据；200–1000Hz目标，待硬件。失败：反馈过期/缺失禁相关运动。 |

**14.5.5 ModeTransitionEngine 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I17](../03_INTERFACES.md#i17) | HalModePrepare | RT → HAL | 特权IPC/状态镜像 | 使用既有合同的输入/证据；模式变更事件。失败：模式不支持/未预备拒绝。 |
| [I19](../03_INTERFACES.md#i19) | HalStatus/ACK | device_hal → RT/Safety | 只读状态镜像 | 使用既有合同的输入/证据；≥200Hz【设计】。失败：拒收/ACK过期/状态故障进入保护。 |
| [I24](../03_INTERFACES.md#i24) | RunnerManifest/ObsSpec/ActionSpec | Release → Registry/Loader | 签名只读资产 | 使用既有合同的输入/证据；启动/发布时。失败：SHA/spec/schema/后端不符拒绝。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 14.6 下游接口（逐模块子表）

**14.6.1 JointMux 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I18](../03_INTERFACES.md#i18) | HalCommand | 唯一mc_rt → device_hal | 独占设备SHM | 给正常输出管道完整、唯一所有权的合成目标，I18 仍由 McRtControlLoop 发。；200Hz/5ms，watchdog建议15ms【待验】。失败：旧seq/epoch/CRC/权限/过期拒绝且不续狗。 |

**14.6.3 OutputGuard 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I18](../03_INTERFACES.md#i18) | HalCommand | 唯一mc_rt → device_hal | 独占设备SHM | 作最后安全检查并阻断非法目标；本模块不是第二 writer。；200Hz/5ms，watchdog建议15ms【待验】。失败：旧seq/epoch/CRC/权限/过期拒绝且不续狗。 |

**14.6.5 ModeTransitionEngine 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I18](../03_INTERFACES.md#i18) | HalCommand | 唯一mc_rt → device_hal | 独占设备SHM | 生成已批准模式过渡目标，经 OutputGuard 后由唯一 RT writer 发 I18。；200Hz/5ms，watchdog建议15ms【待验】。失败：旧seq/epoch/CRC/权限/过期拒绝且不续狗。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 14.7 与 MC 框架的连接

| 框架切面 | 只引用既有 E/I ID | 本章遵守的合同 |
| --- | --- | --- |
| 候选/组合 | I12/I09/I24 | 按 Bundle 合并、逐关节唯一所有权。 |
| 物理守卫 | I14/I20/I29 | 每拍重新核对，失败选择批准保护。 |
| HAL 模式/发令 | I17/I18/I19 | 模式预备、ACK 和唯一设备写者统一在 RT 控制链。 |

**接口事实源**：第3篇 `03_INTERFACES.md` 对所有 ID 的生产者、消费者、数据字段、单位、超时、拒绝和权威源作一次定义。模块表只给参与责任；不在模块章新增 RPC、消息或字段。不允许以“同章”“同进程”为理由绕过已经分配好的边界。

## 14.8 关键不变量、失败模式与审核阻断

| 不可破坏的不变量 | 典型故障注入 | 必须发生的结果 |
| --- | --- | --- |
| 逐关节唯一 owner | Primary 与 Overlay 同 mask 同时给目标 | 拒组合且 Guard 阻止 normal。 |
| 完整 command 合法 | 旧 epoch 命令混入未覆盖关节 | 拒绝，不复用上个 epoch 尾值。 |
| 模式变化一定有计划和设备 ACK | 首个 mode 目标未 PREPARE 即应用 | HAL 拒收/RT 保护。 |
| Guard 不等于安全认证 | 软件 clamp 后声称随便掉电都安全 | 不能签真机，需驱动和本体 HIL。 |
| 不制造第二设备 writer | OverlayRunner 直接发 HAL | 权限测试拒绝。 |

**P0 上机阻断仍有效**：当前 V1.3 的 `can_exit` 在 `step()` 前封存 `READY`，然后模型可能挂死、NaN 或推进到不可中断 phase；RT 仍可能使用 25 ms 内的旧判断提交新 Epoch。本章没有修改该代码或协议，故不能把“已设计保护”说成“切换已安全”。涉及转态/动态平衡/实机运行的批准必须先关闭 P0，并在真实设备上分别验证 HAL/Safety 保护。

## 14.9 配置、资产、测试与证据

| 测试切面 | 输入/注入 | 通过条件或不能声称 |
| --- | --- | --- |
| Ownership / mask | 主+多 Overlay、缺关节、重复 index | 每关节精确一个 owner 或明确安全禁使能。 |
| Guard 参数 | 位置/速度/力矩/增益/变化率、NaN/温度/年龄 | 越限 normal 0 接收，拒绝可追溯。 |
| 模式切换 | POSITION↔TORQUE 等不同能力组、ACK/拒收/阶段超期 | 只在预备 ACK 生效时转新模式，峰值需 HIL。 |
| 支撑安全 | Form UNKNOWN、双足失衡、Q2B 阶段异常 | 不能默认 SAFE_HOLD，按已批准安全策略处理。 |

**验收级别**：Schema、CI、Golden 和 SIL 只能证明软件合同；驱动器独立 watchdog、实时截止、真实摩擦/支撑、急停停止方式需设备 HIL/实际签发证据。资产示例中任何非 Collie 16 关节夹具均不可用于真实关节发令。

## 14.10 常见误解：回到 Running Example

1. “JointMux 就是把多个数组相加。”——所有权位图要求每关节唯一来源。

2. “OutputGuard 有限幅就已经安全认证。”——电气急停、驱动器 watchdog、支撑动力学仍待 HIL。

3. “Control mode 是枚举，直接改就可以。”——从模式 A 到 B 可能产生力矩跳变，必须有计划和设备 ACK。

4. “三个模块同在 RT 就等于三条电机写链。”——它们顺序生成唯一 I18。

**本章收口**：读者应能在 `quad_stand` 请求中指出本章实际位置、上游及下游 E/I ID、失败导致哪个“正常运动不准入”结果，并能说明为何这仍不构成实机批准。

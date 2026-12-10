# 第2篇 核心模块

# 第15章 SafetyKernel 与 SafetyLease

> **本章位置**：R0s：本地运动安全 + Xg SafetyLease。本章沿用已确认的 Stage 1 C/R/X 结点编号和接口 E/I 编号；产品接口不在此重新定义字段。

> **Reading Example**：上电 `INIT/UNKNOWN` 后，task_engine 经 E01 申请 `quad_stand`；成功受理不等于站稳。随后 Nav/RC 经 E03/E05 申请有效速度输入，而 Q2B/B2Q、Balance 仍未开放。以下只描述已批准的设计合同，不宣称 Collie 硬件通过。

## 15.1 一句话职责

**SafetyKernel 独立于推理和 Gateway 的业务进程，对本地反馈、故障、系统门和设备状态进行保守判断；SafetyLeaseIssuer 定时向 RT 提供可撤销的短时运动许可。**它能阻止本地正常运动，但不持有全局 SystemState.E_STOP 的状态权威。

## 15.2 在总图的位置（“你在这里”裁图）

本图只截取第1篇同一张静态或运行面主图的有关主节点，保留 **C0/C1/C2/R0/R1** 代码和原有含义。黄色节点为本章焦点；一个 R0w/R0t 框里的多个逻辑模块不是多个线程。

```mermaid
flowchart LR
 C0["C0 产品意图和全局权威：state_machine / platform Safety"] -.->|安全策略和状态来源| SAF
 subgraph RUN["运行面 R0：第1篇静态主图裁图"]
  SAF["R0 SafetyKernel"]
  RT["R0 mc_rt：Snapshot / Arbiter / Switch / Mux / Guard"]
  HAL["R0 HAL/device_hal"]
  SAF -.->|I14：authorizes SafetyLease| RT
  RT -->|I18：normal writer only| HAL
 end
 classDef focus fill:#fff2c1,stroke:#ba7a12,stroke-width:3px,color:#1b1b1b
 class SAF focus
```

**读图三句**：横向表示相邻定义或运行主体的已批准关系；纵向表示一处主节点内部的逻辑职责。实线表示运行数据或定义面读/查，虚线表示引用、实例化或许可（不是同步调用）；旁路保护不参与普通 Action 切换。失败时本章只拒绝/失效自己的结果，后继 RT/HAL 仍按自身设备安全合同保护。

## 15.3 做什么／不做什么

| 本章逻辑模块 | 负责 | 明确不负责 |
| --- | --- | --- |
| SafetyKernel | 消费 I06/I20/I29 与 I19 的本地事实，管理 INIT/NORMAL/DEGRADED/SAFE_HOLD/DAMPING/本地 ESTOP/RECOVERY，严重故障锁存并请求设备/平台保护。 | 不创建第二个全局 E_STOP Topic、不等待模型才能保护、不替代 HAL 硬件狗。 |
| SafetyLeaseIssuer | 在满足本地条件时生成 I14 短时许可，系统异常或监护失联即停止续租或撤销许可。 | 不能给未获准 Action 授予来源权；不能以 SafetyLease 强制 HAL 接受非法命令。 |


## 15.4 内部设计

### 15.4.1 状态与数据所有权

| 逻辑模块 | 本模块拥有的数据、只读引用与生命周期 |
| --- | --- |
| SafetyKernel | 本地安全态、Form/support/反馈可信度、latched_fault、保护准入与独立限额。 |
| SafetyLeaseIssuer | 本地安全 epoch、lease 递增 seq、expires_mono_ns、permitted modes 和立即撤销标志。 |


### 15.4.2 正常运行路径（同一个“站起来”示例）

1. 上电时本地 `INIT`、Form UNKNOWN；MC 即使收到了 E01 `quad_stand`，没有反馈/支撑/标定与 SystemState 许可也不能发正常动作。

2. 经平台 state_machine 的 E09 允许、感知/设备反馈有效且安全策略批准后，SafetyKernel 才能续 I14；RT 200 Hz 每拍检查该只读许可，Worker 50 Hz 不参与安全许可生成。

3. 当用户触发 E10，全局 E_STOP 由 platform Safety 请求 E12、最终由 state_machine 通过 E09 发布；MC SafetyKernel 可在 I06 到来时**立即**撤销本地许可，不必等待全局迁移完成。

### 15.4.3 失败路径与隔离边界

1. 安全进程挂死导致 SafetyLease 不续时，RT 在租约超期后停止正常命令；下层 HAL 还需独立设备 watchdog，不能依赖安全进程必然存活。

2. 站立/双足/变形过程中失去支撑或反馈时，SAFE_HOLD 不是通用 fallback；只在已证明 support+form+hold controller 的前提下使用，否则按硬件可证明的 DAMPING/disabled 等保护，仍有跌倒风险。

3. E11 人工解除是申请全局状态迁移的入口，不会自动解锁本地 fault、设备异常或旧 Runner；应回到 INIT、自检、获得新许可。

### 15.4.4 线程、周期与内存

| 职责 | 真实位置 | 周期/时效 | 内存及故障隔离 |
| --- | --- | --- | --- |
| SafetyKernel / SafetyLeaseIssuer | mc_safety.monitor，建议独立 S0/FIFO92 | 100 Hz/10 ms，lease TTL30 ms【设计】 | 独立核优先于 RT；续租最大间隔建议≤15 ms；设备调度未测。 |
| RT 消费 | mc_rt.control_publish | 200 Hz/5 ms | 只读 I14 + 撤权标志，不等同步安全 RPC。 |
| 平台状态 authority | state_machine/platform Safety 外部进程 | E09/E10/E11/E12 事件 | 只有 state_machine 发布全局 E_STOP。 |

**时序证据等级**：Collie 50 Hz Worker/20 ms、15 ms 预算，200 Hz RT/5 ms、ZOH、25 ms 候选与退出决策年龄、100 Hz Safety/30 ms Lease、HAL 独立 watchdog 建议 15 ms，均是【设计/建议】。未提供 Collie 真机 WCET 或独立驱动器 HIL 波形；T1 100 Hz 只能作另外平台的对照。

## 15.5 上游接口（逐模块子表）

**15.5.1 SafetyKernel 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I06](../03_INTERFACES.md#i06) | SafetyEvent/限制（本地域） | platform Safety/Gateway → mc_safety | 可信事件/IPC | 使用既有合同的输入/证据；异步，安全事件优先。失败：收紧/撤许可，不发布全局E_STOP。 |
| [I20](../03_INTERFACES.md#i20) | JointState/IMU/Contact | device_hal → RT Snapshot | 反馈ring/SHM | 使用既有合同的输入/证据；200–1000Hz目标，待硬件。失败：反馈过期/缺失禁相关运动。 |
| [I29](../03_INTERFACES.md#i29) | SystemGateSnapshot（新增内部只读门） | state_machine E09 + platform Safety → Gateway/RT | Adapter固定只读IPC | 使用既有合同的输入/证据；系统事件+约1Hz心跳【产品拟定】。失败：NOT_READY/过期禁新动作/正常运动。 |

**15.5.3 SafetyLeaseIssuer 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I06](../03_INTERFACES.md#i06) | SafetyEvent/限制（本地域） | platform Safety/Gateway → mc_safety | 可信事件/IPC | 使用既有合同的输入/证据；异步，安全事件优先。失败：收紧/撤许可，不发布全局E_STOP。 |
| [I20](../03_INTERFACES.md#i20) | JointState/IMU/Contact | device_hal → RT Snapshot | 反馈ring/SHM | 使用既有合同的输入/证据；200–1000Hz目标，待硬件。失败：反馈过期/缺失禁相关运动。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 15.6 下游接口（逐模块子表）

**15.6.1 SafetyKernel 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I14](../03_INTERFACES.md#i14) | SafetyLease | SafetyKernel → RT | 只读SHM+撤销标志 | 安全许可由 SafetyLeaseIssuer 签发，本模块决定准入/撤权事实。；Safety100Hz/Lease30ms【设计】。失败：失租禁正常输出。 |
| [I23](../03_INTERFACES.md#i23) | MotionEvent/FaultEvent | RT/Safety/Gateway → Task/HMI审计适配 | 事件队列 | 借此合同发布或影响后继模块；状态变化即时。失败：按execution_id/seq重建，丢事件计数。 |

**15.6.3 SafetyLeaseIssuer 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I14](../03_INTERFACES.md#i14) | SafetyLease | SafetyKernel → RT | 只读SHM+撤销标志 | 本地 SafetyLease 唯一签发者；租约过期 RT 禁正常命令。；Safety100Hz/Lease30ms【设计】。失败：失租禁正常输出。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 15.7 与 MC 框架的连接

| 框架切面 | 只引用既有 E/I ID | 本章遵守的合同 |
| --- | --- | --- |
| 平台与本地输入 | I06/I20/I29 | E_STOP 全局态在 state_machine；本地 Safety 不等回包。 |
| 许可与故障 | I14/I23 | Lease 短时效可撤销，事件异步旁路。 |
| 设备保护 | I19/I21 | HAL/硬急停独立，不能以软件状态代替物理证明。 |

**接口事实源**：第3篇 `03_INTERFACES.md` 对所有 ID 的生产者、消费者、数据字段、单位、超时、拒绝和权威源作一次定义。模块表只给参与责任；不在模块章新增 RPC、消息或字段。不允许以“同章”“同进程”为理由绕过已经分配好的边界。

## 15.8 关键不变量、失败模式与审核阻断

| 不可破坏的不变量 | 典型故障注入 | 必须发生的结果 |
| --- | --- | --- |
| 全局 E_STOP 唯一权威 | mc_safety 另发 /robot/system/state/E_STOP | 产品架构测试拒绝。 |
| 安全许可不依赖 Worker | Worker hang 50 ms，Safety 跟着阻塞 | 独立定时/故障注入失败。 |
| Lease 失效必禁 normal | RT 继续使用过期 I14 | 拒所有普通候选。 |
| UNKNOWN 不默认 Hold | INIT 未知接触就用位置增益抱死 | 禁止进入 SAFE_HOLD。 |
| 硬件安全物理独立 | 只靠软件 stop 推导驱动已停 | 需独立 HIL/电气证据，不得上机。 |

**P0 上机阻断仍有效**：当前 V1.3 的 `can_exit` 在 `step()` 前封存 `READY`，然后模型可能挂死、NaN 或推进到不可中断 phase；RT 仍可能使用 25 ms 内的旧判断提交新 Epoch。本章没有修改该代码或协议，故不能把“已设计保护”说成“切换已安全”。涉及转态/动态平衡/实机运行的批准必须先关闭 P0，并在真实设备上分别验证 HAL/Safety 保护。

## 15.9 配置、资产、测试与证据

| 测试切面 | 输入/注入 | 通过条件或不能声称 |
| --- | --- | --- |
| 生命周期 | INIT→DAMPING、支撑可信→SAFE_HOLD、授权运行、复位 | 所有进入/退出门控有证据；不自动恢复动作。 |
| 失调度 | Safety 独核负载、RT 反向干扰、失租 | 需测每次续租 jitter/超限和不必要保护停机。 |
| 全局急停 | E10→E12→E09、MC I06 同步保护、E11 恢复 | state_machine 是唯一全局事实源，本地保护不等待迁移。 |
| 传感器失效 | 关节/IMU/contact 失真、支撑未知 | 保护不需要 ONNX 参与，不能伪 SAFE_HOLD。 |

**验收级别**：Schema、CI、Golden 和 SIL 只能证明软件合同；驱动器独立 watchdog、实时截止、真实摩擦/支撑、急停停止方式需设备 HIL/实际签发证据。资产示例中任何非 Collie 16 关节夹具均不可用于真实关节发令。

## 15.10 常见误解：回到 Running Example

1. “mc_safety 和 platform Safety 是同一个服务。”——前者本地运动保护，后者产品安全入口/策略，state_machine 是全局状态权威。

2. “SafetyLease 长 30 ms，所以故障一定 30 ms 内停止。”——它只是有效期，检测/设备响应仍要实测。

3. “急停解除马上回到站立。”——人工确认后仍需 INIT、自检、重新授权。

4. “关掉电机就一定安全。”——双足/变形可能跌落，物理停止方式必须按形态验证。

**本章收口**：读者应能在 `quad_stand` 请求中指出本章实际位置、上游及下游 E/I ID、失败导致哪个“正常运动不准入”结果，并能说明为何这仍不构成实机批准。

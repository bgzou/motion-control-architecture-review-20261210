# 第2篇 核心模块

# 第17章 MotionStatus、Events、Blackbox 与 Replay

> **本章位置**：R1d 状态与 Xg 证据旁路；C0 仅接产品 E06。本章沿用已确认的 Stage 1 C/R/X 结点编号和接口 E/I 编号；产品接口不在此重新定义字段。

> **Reading Example**：上电 `INIT/UNKNOWN` 后，task_engine 经 E01 申请 `quad_stand`；成功受理不等于站稳。随后 Nav/RC 经 E03/E05 申请有效速度输入，而 Q2B/B2Q、Balance 仍未开放。以下只描述已批准的设计合同，不宣称 Collie 硬件通过。

## 17.1 一句话职责

**MotionStatusBuilder 将 RT/Safety/HAL 的内部事实形成 I22；ProductStatePublisher 唯一发布产品 E06 McCommonState；EventPublisher 维护 I23 因果事件；BlackboxRecorder 以无阻塞环记录 I27；ReplayTool 只在离线使用 I28。**这五个职责覆盖诊断而不占用关节发令路径。

## 17.2 在总图的位置（“你在这里”裁图）

本图只截取第1篇同一张静态或运行面主图的有关主节点，保留 **C0/C1/C2/R0/R1** 代码和原有含义。黄色节点为本章焦点；一个 R0w/R0t 框里的多个逻辑模块不是多个线程。

```mermaid
flowchart LR
 subgraph DEF["定义面 C0：第1篇静态主图裁图"]
  C0["C0 产品意图和全局权威"]
 end
 subgraph RUN["运行面 R0/R1：第1篇静态主图裁图"]
  RT["R0 mc_rt：Snapshot / Arbiter / Switch / Mux / Guard"]
  DATA["R1 Candidate / Epoch / HalCommand / MotionStatus / ActionExecution"]
  RT -.->|owns epoch / emits command and state| DATA
 end
 DATA -.->|I22→E06：唯一产品状态| C0
 classDef focus fill:#fff2c1,stroke:#ba7a12,stroke-width:3px,color:#1b1b1b
 class DATA focus
```

**读图三句**：横向表示相邻定义或运行主体的已批准关系；纵向表示一处主节点内部的逻辑职责。实线表示运行数据或定义面读/查，虚线表示引用、实例化或许可（不是同步调用）；旁路保护不参与普通 Action 切换。失败时本章只拒绝/失效自己的结果，后继 RT/HAL 仍按自身设备安全合同保护。

## 17.3 做什么／不做什么

| 本章逻辑模块 | 负责 | 明确不负责 |
| --- | --- | --- |
| MotionStatusBuilder | 汇聚 I19/I12/I14/当前 Epoch 等事实，生成内部 I22，明确 UNKNOWN/年龄。 | 不自行编造姿态、支撑、E_STOP 全局权威或产品字段。 |
| ProductStatePublisher | 把 I22 与 I30、任务关联和估计事实映射成唯一对外 E06，并支持 E02 查询。 | 不再单独发布一个公开 `/robot/mc/motion_status`，不将内部保护态翻成全局 E_STOP。 |
| EventPublisher | 对动作阶段、安全及 HAL 事件生成 I23，保留 execution/epoch/seq 因果顺序。 | 不能用 Event 代替 RT 每 5 ms 的本地保护。 |
| BlackboxRecorder | 实时端向固定环写有界记录；日志线程异步保存 30+10s 故障窗口并标丢录/容量。 | 不能在 RT printf/写盘/等待压缩。 |
| ReplayTool | 离线从 I27/Golden I26 重算 Obs/Codec/Guard 和时序，并产生 I28 diff。 | 不启动线上 Runner 发力、不持设备 writer。 |


## 17.4 内部设计

### 17.4.1 状态与数据所有权

| 逻辑模块 | 本模块拥有的数据、只读引用与生命周期 |
| --- | --- |
| MotionStatusBuilder | I22 最新快照、来源数据年龄及合并版本、HAL/安全事实缺失标志。 |
| ProductStatePublisher | McCommonState 的产品字段投影、兼容 ID 反查、任务关联与有效性。 |
| EventPublisher | 事件 seq、trace_id/execution_id 关联与丢弃计数。 |
| BlackboxRecorder | 预分配 128 MiB 环预算【建议】、故障锚点、读写游标、incomplete 标志。 |
| ReplayTool | Release/hash、时间映射、回放输入、Golden 基线和逐维比较结果。 |


### 17.4.2 正常运行路径（同一个“站起来”示例）

1. 任务请求 E01 受理不等于物理站稳；当 I18 被 HAL ACK、RT 稳定窗成立时，MotionStatusBuilder 更新 I22，ProductStatePublisher 以 E06 当前动作和 switch_ready 的真实投影通知 task_engine。

2. 跟随阶段 E06.input_source 来自 I30 而不是内部 I05；E06.task_info 来自 task_engine 关联，而不是凭当前 ActionEpoch 伪造 task_id。

3. 发生 fault 时 RT 只做有界 I27 记录，异步 logger 保住故障前 30 s + 后 10 s；ReplayTool 以后可将同样 Snapshot 和 raw output 做软件重放。

### 17.4.3 失败路径与隔离边界

1. I22 过期、HAL ACK 中断或 McAction 反向映射缺失时，E02/E06 必须表达 UNKNOWN/NOT_READY，而不能继续报旧 switch_ready=true。产品消息是否拥有显式 valid 字段还需真实 IDL 冻结。

2. Blackbox 超过容量预算时标 incomplete/UNAVAILABLE，不能因 128 MiB 理论内存就声称 30+10 s 任何模型都能完整回放。

3. I23 事件可以丢包和重放，但不能作为硬实时控制条件；丢事件需计数/序号和 GetAction 状态恢复能力。

### 17.4.4 线程、周期与内存

| 职责 | 真实位置 | 周期/时效 | 内存及故障隔离 |
| --- | --- | --- | --- |
| MotionStatusBuilder / ProductStatePublisher / EventPublisher | mc_gateway.status 非实时 | 状态 50 Hz / 20ms + 事件 | 消费只读镜像；慢 Task/HMI 不阻塞 RT。 |
| Blackbox ring writer | mc_rt/Worker 各自预分配固定环 | RT200 Hz + Worker50 Hz | 仅有界复制/计数，存盘在异步 logger。 |
| ReplayTool | 离线 tools/CI | 按需、离线 | 无设备凭证，无线上发布。 |

**时序证据等级**：Collie 50 Hz Worker/20 ms、15 ms 预算，200 Hz RT/5 ms、ZOH、25 ms 候选与退出决策年龄、100 Hz Safety/30 ms Lease、HAL 独立 watchdog 建议 15 ms，均是【设计/建议】。未提供 Collie 真机 WCET 或独立驱动器 HIL 波形；T1 100 Hz 只能作另外平台的对照。

## 17.5 上游接口（逐模块子表）

**17.5.1 MotionStatusBuilder 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I19](../03_INTERFACES.md#i19) | HalStatus/ACK | device_hal → RT/Safety | 只读状态镜像 | 使用既有合同的输入/证据；≥200Hz【设计】。失败：拒收/ACK过期/状态故障进入保护。 |
| [I12](../03_INTERFACES.md#i12) | Candidate/JointTargetArray | Worker → RT | SPSC ring/SHM | 使用既有合同的输入/证据；50Hz；tick+15ms deadline，hold≤25ms。失败：旧epoch/NaN/mask/过期丢弃。 |
| [I14](../03_INTERFACES.md#i14) | SafetyLease | SafetyKernel → RT | 只读SHM+撤销标志 | 使用既有合同的输入/证据；Safety100Hz/Lease30ms【设计】。失败：失租禁正常输出。 |

**17.5.3 ProductStatePublisher 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I22](../03_INTERFACES.md#i22) | MotionStatus 内部状态视图 | RT/安全/HAL → Gateway | 只读镜像 | 使用既有合同的输入/证据；50Hz+事件。失败：过期标UNKNOWN，Adapter产E06。 |
| [I30](../03_INTERFACES.md#i30) | InputSourceLeaseMirror（新增产品源表内部投影） | Gateway.InputSourceAdapter → RT Arbiter/ControlLeaseArbiter | 只读固定IPC | 使用既有合同的输入/证据；E03操作+有效velocity续源狗，默认1000ms。失败：失源移除当前优先级并要求I05撤权。 |

**17.5.5 EventPublisher 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I14](../03_INTERFACES.md#i14) | SafetyLease | SafetyKernel → RT | 只读SHM+撤销标志 | 使用既有合同的输入/证据；Safety100Hz/Lease30ms【设计】。失败：失租禁正常输出。 |
| [I19](../03_INTERFACES.md#i19) | HalStatus/ACK | device_hal → RT/Safety | 只读状态镜像 | 使用既有合同的输入/证据；≥200Hz【设计】。失败：拒收/ACK过期/状态故障进入保护。 |

**17.5.7 BlackboxRecorder 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I10](../03_INTERFACES.md#i10) | RobotStateSnapshot | RT SnapshotBuilder → Worker | 只读ring/SHM | 使用既有合同的输入/证据；RT200Hz；Worker50Hz取样。失败：时间/关节/IMU invalid保护。 |
| [I12](../03_INTERFACES.md#i12) | Candidate/JointTargetArray | Worker → RT | SPSC ring/SHM | 使用既有合同的输入/证据；50Hz；tick+15ms deadline，hold≤25ms。失败：旧epoch/NaN/mask/过期丢弃。 |
| [I18](../03_INTERFACES.md#i18) | HalCommand | 唯一mc_rt → device_hal | 独占设备SHM | 使用既有合同的输入/证据；200Hz/5ms，watchdog建议15ms【待验】。失败：旧seq/epoch/CRC/权限/过期拒绝且不续狗。 |

**17.5.9 ReplayTool 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I27](../03_INTERFACES.md#i27) | Blackbox record stream | RT/Worker → 异步Logger | 预分配ring/文件 | 使用既有合同的输入/证据；RT200Hz + Worker50Hz，30+10s。失败：超容量标不完整，不阻塞RT。 |
| [I26](../03_INTERFACES.md#i26) | Golden fixture | 训练/资产 → Loader/CI | 离线文件 | 使用既有合同的输入/证据；预热/发布。失败：逐维比较失败不开放。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 17.6 下游接口（逐模块子表）

**17.6.1 MotionStatusBuilder 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I22](../03_INTERFACES.md#i22) | MotionStatus 内部状态视图 | RT/安全/HAL → Gateway | 只读镜像 | 按真实 RT/Safety/HAL 事实建立内部状态，Gateway ProductStatePublisher 才映射 E06。；50Hz+事件。失败：过期标UNKNOWN，Adapter产E06。 |

**17.6.3 ProductStatePublisher 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [E02](../03_INTERFACES.md#e02) | /robot/mc/get_action (GetMcAction / IF-TS-15 查询侧) | Task/HMI ← MC | 产品 Service/Topic（只在 Adapter 入口/出口） | 对产品查询返回最新兼容状态，超龄与无映射均显式 UNKNOWN。；RPC按需；返回最新状态年龄。失败：状态过期→NOT_READY/UNKNOWN，不造正常。 |
| [E06](../03_INTERFACES.md#e06) | /robot/mc/common/state (McCommonState) | MC → task_engine/HMI/平台 Safety | 产品 Service/Topic（只在 Adapter 入口/出口） | 唯一外部 McCommonState Publisher；内部 I22 不做第二 Topic。；Topic 50Hz；过期标UNKNOWN。失败：缺状态发布 UNKNOWN/valid；不默认 switch_ready。 |

**17.6.5 EventPublisher 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I23](../03_INTERFACES.md#i23) | MotionEvent/FaultEvent | RT/Safety/Gateway → Task/HMI审计适配 | 事件队列 | 异步生成关联 execution/epoch 的事件，不被 RT 当作控制许可。；状态变化即时。失败：按execution_id/seq重建，丢事件计数。 |

**17.6.7 BlackboxRecorder 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I27](../03_INTERFACES.md#i27) | Blackbox record stream | RT/Worker → 异步Logger | 预分配ring/文件 | RT/Worker 写固定环，Logger 异步转储 I27；磁盘不可阻塞 RT。；RT200Hz + Worker50Hz，30+10s。失败：超容量标不完整，不阻塞RT。 |

**17.6.9 ReplayTool 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I28](../03_INTERFACES.md#i28) | Replay in/out | Blackbox/Golden → ReplayTool | 离线文件/test API | 纯离线 I28 diff/回放结果，绝无 HAL writer。；离线。失败：同Release/快照/输出diff可追踪。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 17.7 与 MC 框架的连接

| 框架切面 | 只引用既有 E/I ID | 本章遵守的合同 |
| --- | --- | --- |
| 状态产品投影 | I22/I30/E02/E06 | 唯一 McCommonState 出口，源和任务字段有明确所有者。 |
| 事件与黑匣子 | I23/I27 | 事件可重建；RT 固定环非阻塞。 |
| 离线验证 | I26/I28 | Golden 与 Replay 只作比对，不进入控制路径。 |

**接口事实源**：第3篇 `03_INTERFACES.md` 对所有 ID 的生产者、消费者、数据字段、单位、超时、拒绝和权威源作一次定义。模块表只给参与责任；不在模块章新增 RPC、消息或字段。不允许以“同章”“同进程”为理由绕过已经分配好的边界。

## 17.8 关键不变量、失败模式与审核阻断

| 不可破坏的不变量 | 典型故障注入 | 必须发生的结果 |
| --- | --- | --- |
| 对外 E06 唯一 | I22 再发布为第二个公开状态 Topic | 接口扫描失败，唯一 McCommonState。 |
| 状态必须有真实来源 | is_fallen/lift_state 缺估计却填 false/0 | UNKNOWN/invalid，不伪造。 |
| 事件不是执行许可 | 看到 I23 RUNNING 就触发下一个危险动作 | 必须按 E06/I22 稳定及安全守卫。 |
| 黑匣子不阻塞 RT | 磁盘满使 control_publish 等待 | 实时压测 FAIL，logger 丢弃/记录 incomplete。 |
| 离线回放不能写 HAL | ReplayTool 从录制帧直接开放 driver | 权限必须拒绝，Replay 只产 diff。 |

**P0 上机阻断仍有效**：当前 V1.3 的 `can_exit` 在 `step()` 前封存 `READY`，然后模型可能挂死、NaN 或推进到不可中断 phase；RT 仍可能使用 25 ms 内的旧判断提交新 Epoch。本章没有修改该代码或协议，故不能把“已设计保护”说成“切换已安全”。涉及转态/动态平衡/实机运行的批准必须先关闭 P0，并在真实设备上分别验证 HAL/Safety 保护。

## 17.9 配置、资产、测试与证据

| 测试切面 | 输入/注入 | 通过条件或不能声称 |
| --- | --- | --- |
| 投影 | I22/ I30/任务关联到 E06 每个产品字段 | 映射来源、年龄、UNKNOWN 均可追溯。 |
| 事件 | 重复/乱序/丢失/重启 I23 | GetAction/E06 可重建状态，不伪序号。 |
| 黑匣子 | 128MiB预算/实际最坏记录速率/故障前后30+10s | 数据窗口完整或 explicit incomplete；RT 不阻塞。 |
| Replay | 纯数据、锁 raw output、时间序列三模式 | 同 Release 与输入可重建中间数据和 Guard 判据。 |
| 安全权威 | 本地 ESTOP + 全局 E09/E10/E11/E12 | E06 不冒充另一份 SystemState。 |

**验收级别**：Schema、CI、Golden 和 SIL 只能证明软件合同；驱动器独立 watchdog、实时截止、真实摩擦/支撑、急停停止方式需设备 HIL/实际签发证据。资产示例中任何非 Collie 16 关节夹具均不可用于真实关节发令。

## 17.10 常见误解：回到 Running Example

1. “I22 MotionStatus 就是产品 API。”——唯一对外 Topic 是 E06 McCommonState。

2. “action.status=RUNNING 就是 stand 稳定且可以切。”——switch_ready 仍需可信物理稳定与 I13 退出判据；P0 未修。

3. “黑匣子录下动作就能证明安全。”——只能证明采样/决策发生过，物理因果需要 HIL/真实测量。

4. “Replay 可以把历史动作再发给机器人复现。”——它是离线工具，不能持 HAL writer。

**本章收口**：读者应能在 `quad_stand` 请求中指出本章实际位置、上游及下游 E/I ID、失败导致哪个“正常运动不准入”结果，并能说明为何这仍不构成实机批准。

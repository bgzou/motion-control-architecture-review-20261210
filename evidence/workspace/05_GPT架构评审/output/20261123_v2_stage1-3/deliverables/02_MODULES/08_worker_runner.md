# 第2篇 核心模块

# 第8章 Worker 与 Runner Runtime

> **本章位置**：R0w：50 Hz Worker 及其 Runner 实例。本章沿用已确认的 Stage 1 C/R/X 结点编号和接口 E/I 编号；产品接口不在此重新定义字段。

> **Reading Example**：上电 `INIT/UNKNOWN` 后，task_engine 经 E01 申请 `quad_stand`；成功受理不等于站稳。随后 Nav/RC 经 E03/E05 申请有效速度输入，而 Q2B/B2Q、Balance 仍未开放。以下只描述已批准的设计合同，不宣称 Collie 硬件通过。

## 8.1 一句话职责

**WorkerScheduler 每 20 ms 驱动已加载 Runner 完成观测、算法计算和候选封存；RunnerInstance 持有自己的生命周期和历史状态。**Worker 只产 I12/I13，RT 只读最新有效结果，不调用、等待或阻塞于 Runner。

## 8.2 在总图的位置（“你在这里”裁图）

本图只截取第1篇同一张静态或运行面主图的有关主节点，保留 **C0/C1/C2/R0/R1** 代码和原有含义。黄色节点为本章焦点；一个 R0w/R0t 框里的多个逻辑模块不是多个线程。

```mermaid
flowchart LR
 MAN["C2 Action + RunnerManifest"] -.->|instantiates 预加载后生成| WORK
 subgraph RUN["运行面 R0：第1篇运行主图裁图"]
  WORK["R0 Worker + Runner"]
  RT["R0 mc_rt：Snapshot / Arbiter / Switch / Mux / Guard"]
  HAL["R0 HAL/device_hal"]
  RT -->|I10/I11：快照/参考| WORK
  WORK -->|I12/I13：候选/退出| RT
  RT -->|I18：唯一 normal writer| HAL
 end
 classDef focus fill:#fff2c1,stroke:#ba7a12,stroke-width:3px,color:#1b1b1b
 class WORK focus
```

**读图三句**：横向表示相邻定义或运行主体的已批准关系；纵向表示一处主节点内部的逻辑职责。实线表示运行数据或定义面读/查，虚线表示引用、实例化或许可（不是同步调用）；旁路保护不参与普通 Action 切换。失败时本章只拒绝/失效自己的结果，后继 RT/HAL 仍按自身设备安全合同保护。

## 8.3 做什么／不做什么

| 本章逻辑模块 | 负责 | 明确不负责 |
| --- | --- | --- |
| WorkerScheduler | 每 20 ms 读取 I10/I11 的同拍输入，按准备好的 Manifest 调用合法 Runner；监管计算预算、候选发布时间和 fault。 | 不在 200 Hz 运行、不把 Worker 超时传成 RT 同步重试、不写 HAL。 |
| RunnerInstance | 持有 Created→Loaded→Entered→Running→Exiting→Exited/Faulted 生命周期及私有 phase/history；生成候选和退出判断。 | 不自己分配第二个设备 writer，不把上次进入状态复用到新 epoch。 |


## 8.4 内部设计

### 8.4.1 状态与数据所有权

| 逻辑模块 | 本模块拥有的数据、只读引用与生命周期 |
| --- | --- |
| WorkerScheduler | 当前 Runner 实例、manifest_hash、tick/epoch/snapshot 绑定、计算预算和封存候选状态。 |
| RunnerInstance | enter/step/exit 生命周期、phase/历史动作/滤波/RNN 内部状态、退出 WAIT/REFUSE 锁存。 |


### 8.4.2 正常运行路径（同一个“站起来”示例）

1. 从 Loader I08 已准备的实例进入 `quad_stand`：Worker 在 50 Hz 读 RT 冻结 Snapshot I10、有效 MotionReference I11，经第9/10章计算并发布 I12。

2. RT 仍每 5 ms 用上一条**仍有效且经过验证**的 Candidate 做 ZOH；Worker 推理结束不意味着 HAL 接受，RT 会独立检查 I14 和 I19。

3. Runner 必须按 Manifest 的周期、所有权、观测/输出合同执行；切换后旧实例 exit 发生在 RT 已撤销旧 Epoch 之后，避免旧输出再次进入设备。

### 8.4.3 失败路径与隔离边界

1. 算法耗时超 15 ms 预算或候选 deadline 已过，Worker 标 fault 并不继续发布可用候选；RT 丢弃过期结果，到 25 ms hold 界后必须改走批准保护。

2. `can_exit` P0：现行 V1.3 Worker **在 step() 之前封存 READY**；如果紧接着 step 挂死、输出 NaN 或相位发生变化，RT 可能在 25 ms 时效内误提交。此为未修复的上机阻断。

3. Runner Faulted 不能自动调用正常 enter 恢复；需要清故障、重新核对准入和 Release。REFUSE 只代表普通切换拒绝，安全抢占/硬急停照常生效。

### 8.4.4 线程、周期与内存

| 职责 | 真实位置 | 周期/时效 | 内存及故障隔离 |
| --- | --- | --- | --- |
| WorkerScheduler / RunnerInstance | mc_runner_worker.step | 50 Hz/20 ms；计算预算15 ms【设计】 | 同一实例生命周期方法串行；预分配 tensor 和历史。 |
| RunnerLoader | mc_runner_worker.loader（第7章） | 非实时加载事件 | 允许预热和 I/O；不能持住 Worker/RT 共享锁。 |
| RT 对接 | mc_rt.control_publish | 200 Hz / 5 ms | 消费有界 ring；不等待 Worker 唤醒。 |

**时序证据等级**：Collie 50 Hz Worker/20 ms、15 ms 预算，200 Hz RT/5 ms、ZOH、25 ms 候选与退出决策年龄、100 Hz Safety/30 ms Lease、HAL 独立 watchdog 建议 15 ms，均是【设计/建议】。未提供 Collie 真机 WCET 或独立驱动器 HIL 波形；T1 100 Hz 只能作另外平台的对照。

## 8.5 上游接口（逐模块子表）

**8.5.1 WorkerScheduler 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I10](../03_INTERFACES.md#i10) | RobotStateSnapshot | RT SnapshotBuilder → Worker | 只读ring/SHM | 使用既有合同的输入/证据；RT200Hz；Worker50Hz取样。失败：时间/关节/IMU invalid保护。 |
| [I11](../03_INTERFACES.md#i11) | MotionReference | RT VelocityArbiter → Worker | 只读固定IPC | 使用既有合同的输入/证据；Worker每20ms取有效参考。失败：来源失联/时间过期停车。 |
| [I07](../03_INTERFACES.md#i07) | PrepareAction/LoadRunner | PolicyManager/Registry → Worker Loader | 有界IPC | 使用既有合同的输入/证据；事件、准备期限。失败：schema/hash/asset错误拒绝加载。 |

**8.5.3 RunnerInstance 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I10](../03_INTERFACES.md#i10) | RobotStateSnapshot | RT SnapshotBuilder → Worker | 只读ring/SHM | 使用既有合同的输入/证据；RT200Hz；Worker50Hz取样。失败：时间/关节/IMU invalid保护。 |
| [I11](../03_INTERFACES.md#i11) | MotionReference | RT VelocityArbiter → Worker | 只读固定IPC | 使用既有合同的输入/证据；Worker每20ms取有效参考。失败：来源失联/时间过期停车。 |
| [I24](../03_INTERFACES.md#i24) | RunnerManifest/ObsSpec/ActionSpec | Release → Registry/Loader | 签名只读资产 | 使用既有合同的输入/证据；启动/发布时。失败：SHA/spec/schema/后端不符拒绝。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 8.6 下游接口（逐模块子表）

**8.6.1 WorkerScheduler 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I12](../03_INTERFACES.md#i12) | Candidate/JointTargetArray | Worker → RT | SPSC ring/SHM | 唯一 Worker 候选发布者；超15 ms或不合格就不发布有效 normal。；50Hz；tick+15ms deadline，hold≤25ms。失败：旧epoch/NaN/mask/过期丢弃。 |
| [I13](../03_INTERFACES.md#i13) | SealedExitDecision | Worker → RT | 封存mailbox | I13 发布者；当前 pre-step READY P0 未修，不得以 TTL 代替逻辑安全。；50Hz，≤25ms；seq差≤4【现行Schema】。失败：P0未修；pre-step READY 不可作为无条件批准。 |

**8.6.3 RunnerInstance 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I12](../03_INTERFACES.md#i12) | Candidate/JointTargetArray | Worker → RT | SPSC ring/SHM | Runner.step 写预分配输出，WorkerScheduler 加封装后才发 I12。；50Hz；tick+15ms deadline，hold≤25ms。失败：旧epoch/NaN/mask/过期丢弃。 |
| [I13](../03_INTERFACES.md#i13) | SealedExitDecision | Worker → RT | 封存mailbox | Runner.can_exit 计算退出判断，WorkerScheduler 对 I13 封存；现行 P0 未修。；50Hz，≤25ms；seq差≤4【现行Schema】。失败：P0未修；pre-step READY 不可作为无条件批准。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 8.7 与 MC 框架的连接

| 框架切面 | 只引用既有 E/I ID | 本章遵守的合同 |
| --- | --- | --- |
| 准备/生命周期 | I07/I08/I24 | 加载成功只允许 enter/step，不能代替 RT 准入。 |
| 每拍数据 | I10/I11/I12/I13 | 50Hz Worker 只产候选/退出决策，RT 200Hz 复核。 |
| 日志/回放 | I27/I28 | 记录张量和时间事实，不控制设备。 |

**接口事实源**：第3篇 `03_INTERFACES.md` 对所有 ID 的生产者、消费者、数据字段、单位、超时、拒绝和权威源作一次定义。模块表只给参与责任；不在模块章新增 RPC、消息或字段。不允许以“同章”“同进程”为理由绕过已经分配好的边界。

## 8.8 关键不变量、失败模式与审核阻断

| 不可破坏的不变量 | 典型故障注入 | 必须发生的结果 |
| --- | --- | --- |
| 按合同频率执行 | 20 ms 模型误以 10 ms 更新观测历史 | 调度/资产 CI 拒绝；不混 T1 100 Hz。 |
| RT 永不等 Worker | Worker 在 inference 中挂 50 ms | RT 继续 5 ms 运行并在时效边界保护。 |
| 候选无设备权 | Worker 通过隐藏 Topic 直写 HAL | 权限失败并审计。 |
| 退出 READY 需当前有效证据【P0未达成】 | READY→step hang/NaN/不可中断 phase | 目标验收为零错误 Epoch 提交；目前不能放行。 |
| Runner 历史实例隔离 | 两个 Runner 共用可写 previous_action | 加载/生命周期隔离测试拒绝。 |

**P0 上机阻断仍有效**：当前 V1.3 的 `can_exit` 在 `step()` 前封存 `READY`，然后模型可能挂死、NaN 或推进到不可中断 phase；RT 仍可能使用 25 ms 内的旧判断提交新 Epoch。本章没有修改该代码或协议，故不能把“已设计保护”说成“切换已安全”。涉及转态/动态平衡/实机运行的批准必须先关闭 P0，并在真实设备上分别验证 HAL/Safety 保护。

## 8.9 配置、资产、测试与证据

| 测试切面 | 输入/注入 | 通过条件或不能声称 |
| --- | --- | --- |
| 调度 | 20 ms 周期、无 10 ms 空转、热节流/负载 | 实际执行时间分布与 15/20 ms 目标对比；非实测仍待签。 |
| Runner 生命周期 | enter/exit 失败、取消/异常/重入 | 非法状态无候选，fault 锁存可追溯。 |
| 候选 | NaN/shape 错、旧 epoch、超期、环满 | RT 只取最新有效 I12，其余拒绝。 |
| P0 特殊故障 | READY→50ms hang/NaN/phase 变化 | 必须 0 错误切换；当前设计未修不能声称通过。 |
| 跨模型历史 | 改变 period/ObsSpec hash/方向 | 不匹配时清历史或拒绝共享。 |

**验收级别**：Schema、CI、Golden 和 SIL 只能证明软件合同；驱动器独立 watchdog、实时截止、真实摩擦/支撑、急停停止方式需设备 HIL/实际签发证据。资产示例中任何非 Collie 16 关节夹具均不可用于真实关节发令。

## 8.10 常见误解：回到 Running Example

1. “Worker 50 Hz 就让关节 50 Hz 更新。”——关节正常发令 200 Hz，Worker 只每 20 ms 产一个新候选。

2. “I08 READY 说明 Runner 已开始正常推理。”——I08 是预备结果，进入与每拍输出另由 Runner/RT 控制。

3. “25 ms TTL 会解决退出判据过期问题。”——扩大时效反而扩大 pre-step READY 竞态暴露时间。

4. “Worker 推理挂死后 RT 只能等。”——RT 自己走 5 ms 节拍并执行年龄/安全保护。

**本章收口**：读者应能在 `quad_stand` 请求中指出本章实际位置、上游及下游 E/I ID、失败导致哪个“正常运动不准入”结果，并能说明为何这仍不构成实机批准。

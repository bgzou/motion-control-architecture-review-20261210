# 第2篇 核心模块

# 第9章 ObservationBuilder

> **本章位置**：R0w：Worker 内的 ObservationBuilder（不新增进程）。本章沿用已确认的 Stage 1 C/R/X 结点编号和接口 E/I 编号；产品接口不在此重新定义字段。

> **Reading Example**：上电 `INIT/UNKNOWN` 后，task_engine 经 E01 申请 `quad_stand`；成功受理不等于站稳。随后 Nav/RC 经 E03/E05 申请有效速度输入，而 Q2B/B2Q、Balance 仍未开放。以下只描述已批准的设计合同，不宣称 Collie 硬件通过。

## 9.1 一句话职责

**ObservationBuilder 按已锁定的 ObsSpec 把同拍反馈、运动参考与 Runner 私有历史逐维转换成模型输入张量。**它是一段 50 Hz Worker 内部函数，不是独立进程，也不能依据“传感器看起来类似”增删训练输入维度。

## 9.2 在总图的位置（“你在这里”裁图）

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

## 9.3 做什么／不做什么

| 本章逻辑模块 | 负责 | 明确不负责 |
| --- | --- | --- |
| ObservationBuilder | 读取只读 I10/I11 和 I24 中 Manifest 拥有的 ObsSpec；完成时间/单位/坐标/滤波/历史/变换/有限性/缺失策略。 | 不自行创建张量列、不改变真实传感器标定、不把 invalid 默认为零，也不执行模型推理。 |


## 9.4 内部设计

### 9.4.1 状态与数据所有权

| 逻辑模块 | 本模块拥有的数据、只读引用与生命周期 |
| --- | --- |
| ObservationBuilder | 每 Runner 专属的 history ring、filter state、prev_action 输入、tensor 定长缓冲与 ObsSpec hash；历史长度由 Manifest 冻结。 |


### 9.4.2 正常运行路径（同一个“站起来”示例）

1. `quad_stand` Runner 从 I10 读取同一个已冻结 RobotStateSnapshot，I11 则提供当前授权参考。Builder 通过 I24 中的 ObsSpec 逐块按训练侧顺序填张量，返回 Worker 内部缓冲。

2. 零历史样本的处理严格按 ObsSpec initial_fill；对于 `history_lag=0`，本次输入是 20 ms Worker tick 的当前采样，而不是 RT 每个 5 ms tick 的不同“历史帧”。

3. 生成的 tensor 只作为同一 Runner.step 的参数进入第10章 InferenceBackend；对外仍仅产生 I12 Candidate，不额外发布未登记的独立 IPC。

### 9.4.3 失败路径与隔离边界

1. 关键关节样本年龄过大、IMU/接触无效或时间映射不可靠时，该 Runner 的观测标 invalid，不用全零当实测值。

2. 不同 `joint_order`、历史顺序、规范正方向、单位或 dtype 会导致模型输出变化，不能仅靠“输入长度相同”视为兼容。

3. 如果某个 optional 维度需要替代值，必须是训练端同意并在 ObsSpec 记录的 missing_policy；没有已签批准入规则，就令当前 Candidate 无效。

### 9.4.4 线程、周期与内存

| 职责 | 真实位置 | 周期/时效 | 内存及故障隔离 |
| --- | --- | --- | --- |
| ObservationBuilder | mc_runner_worker.step | 50 Hz / 20 ms，与 Runner.step 同拍 | 固定维度数组/历史 ring，no heap in hot loop【设计】。 |
| ObsSpec 校验 | Worker Loader + Registry | 加载/发布时 I24 | 文件解析和 SHA 校验不在每拍执行。 |

**时序证据等级**：Collie 50 Hz Worker/20 ms、15 ms 预算，200 Hz RT/5 ms、ZOH、25 ms 候选与退出决策年龄、100 Hz Safety/30 ms Lease、HAL 独立 watchdog 建议 15 ms，均是【设计/建议】。未提供 Collie 真机 WCET 或独立驱动器 HIL 波形；T1 100 Hz 只能作另外平台的对照。

## 9.5 上游接口（逐模块子表）

**9.5.1 ObservationBuilder 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I10](../03_INTERFACES.md#i10) | RobotStateSnapshot | RT SnapshotBuilder → Worker | 只读ring/SHM | 使用既有合同的输入/证据；RT200Hz；Worker50Hz取样。失败：时间/关节/IMU invalid保护。 |
| [I11](../03_INTERFACES.md#i11) | MotionReference | RT VelocityArbiter → Worker | 只读固定IPC | 使用既有合同的输入/证据；Worker每20ms取有效参考。失败：来源失联/时间过期停车。 |
| [I24](../03_INTERFACES.md#i24) | RunnerManifest/ObsSpec/ActionSpec | Release → Registry/Loader | 签名只读资产 | 使用既有合同的输入/证据；启动/发布时。失败：SHA/spec/schema/后端不符拒绝。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 9.6 下游接口（逐模块子表）

**9.6.1 ObservationBuilder 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I12](../03_INTERFACES.md#i12) | Candidate/JointTargetArray | Worker → RT | SPSC ring/SHM | 只构造 tensor 并给 Runner；I12 由 WorkerScheduler 统一发布，观测无效时禁止生成有效候选。；50Hz；tick+15ms deadline，hold≤25ms。失败：旧epoch/NaN/mask/过期丢弃。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 9.7 与 MC 框架的连接

| 框架切面 | 只引用既有 E/I ID | 本章遵守的合同 |
| --- | --- | --- |
| 观测契约 | I24/I25 | Manifest 拥有 ObsSpec，本体方向在 HAL 反馈边界统一。 |
| Worker 输入/输出 | I10/I11/I12 | 固定同拍输入，生成供 Worker 封装的 Candidate。 |
| 验证 | I26 | 逐维 Golden 在加载/CI 执行，不在 RT 每拍执行。 |

**接口事实源**：第3篇 `03_INTERFACES.md` 对所有 ID 的生产者、消费者、数据字段、单位、超时、拒绝和权威源作一次定义。模块表只给参与责任；不在模块章新增 RPC、消息或字段。不允许以“同章”“同进程”为理由绕过已经分配好的边界。

## 9.8 关键不变量、失败模式与审核阻断

| 不可破坏的不变量 | 典型故障注入 | 必须发生的结果 |
| --- | --- | --- |
| 逐维输入闭合 | tensor_size 相同但关节顺序反向 | Golden diff 拒绝，不能靠 shape 通过。 |
| 历史按 Worker tick 更新 | RT 每 5 ms 刷新 Runner history | 频率合同失败，训练 dt 不一致。 |
| 缺失不隐式补零 | IMU invalid 写入 [0,0,0] | 返回 invalid 候选，按 Guard/安全保护。 |
| 硬件方向变换唯一 | Builder 再乘一遍 motor direction | 方向 Golden 报警，HAL 反馈适配负责一次。 |

**P0 上机阻断仍有效**：当前 V1.3 的 `can_exit` 在 `step()` 前封存 `READY`，然后模型可能挂死、NaN 或推进到不可中断 phase；RT 仍可能使用 25 ms 内的旧判断提交新 Epoch。本章没有修改该代码或协议，故不能把“已设计保护”说成“切换已安全”。涉及转态/动态平衡/实机运行的批准必须先关闭 P0，并在真实设备上分别验证 HAL/Safety 保护。

## 9.9 配置、资产、测试与证据

| 测试切面 | 输入/注入 | 通过条件或不能声称 |
| --- | --- | --- |
| 逐维 Golden | 记录的 Snapshot→Obs tensor 每一个 index | 与训练 fixtures 在签发 tolerance 内逐维相等。 |
| 历史 | 第1帧/填充/移位/lag/多模型切换 | 与训练侧 20 ms 历史顺序一致。 |
| 错配 | 关节缺失、过滤器版本差、错误 frame/dtype | 拒绝模型输入，不能靠默认值继续。 |
| 边界输入 | NaN/Inf、四元数异常、timestamp 倒退 | 不生成可用 I12。 |

**验收级别**：Schema、CI、Golden 和 SIL 只能证明软件合同；驱动器独立 watchdog、实时截止、真实摩擦/支撑、急停停止方式需设备 HIL/实际签发证据。资产示例中任何非 Collie 16 关节夹具均不可用于真实关节发令。

## 9.10 常见误解：回到 Running Example

1. “只要 450 维或 16 维对上，Obs 就对了。”——相同长度不能证明语义、顺序和历史一致。

2. “观测缺一项补零就能跑。”——训练未批准缺失策略时必须 invalid。

3. “RT 200 Hz，因此 history 必须每 5 ms 推进。”——策略历史应按 Manifest 的 Worker 20 ms 周期。

4. “ObsSpec 是 ObservationBuilder 旁边的独立模块。”——它是 RunnerManifest 拥有的静态子合同。

**本章收口**：读者应能在 `quad_stand` 请求中指出本章实际位置、上游及下游 E/I ID、失败导致哪个“正常运动不准入”结果，并能说明为何这仍不构成实机批准。

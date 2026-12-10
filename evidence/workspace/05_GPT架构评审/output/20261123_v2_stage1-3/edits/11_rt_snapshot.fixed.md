# Collie MC 软件架构书｜第2篇 核心模块

# 第11章 mc_rt 与 Snapshot

> **本章两个模块**：`McRtControlLoop` 是 `mc_rt` 进程的唯一正常关节发布循环；`SnapshotBuilder` 在同一实时边界内构造不可变 `RobotStateSnapshot`。两个逻辑模块共用一个 **200 Hz / 5 ms** 控制循环，不能因本书分节而把它们部署成两个相互等待的实时线程。  
> **Running Example**：`quad_stand` 的 Runner 已根据 Manifest 准备好。Worker 50 Hz 提出候选，RT 200 Hz 获取 HAL 反馈、检验候选并将合法目标送到唯一 HAL 设备出口。尚未完成的 `can_exit` P0 阻止将切换设计视为已通过实机验收。

## 11.1 一句话职责

**McRtControlLoop 在固定 5 ms 周期内读取已存在的参考、候选、许可与设备状态，调度切换/合成/防护并作为唯一正常写者发布 I18；SnapshotBuilder 将设备反馈整理为带时间与有效性的不可变 I10，供本拍控制和下一次 Worker 计算使用。**

这个设计使慢速模型计算与快速设备发布不相互阻塞：Worker 可以超期、崩溃或不产生候选，RT **仍必须**维持自己的调度与保护判定；真实运动能否继续则取决于旧候选的剩余时效、反馈与安全许可，**不是取决于“是否成功重复上一条命令”**。

## 11.2 在总图的位置：R0t（本章唯一 5 ms 出口）

这是第1篇 **R0 运行主图的裁图**：保留 `W/RT/S/H/ST` 的相同节点、箭头和含义，只突出 `RT`。`SnapshotBuilder` 是该高亮框内的组成模块；没有为它重新建立一个“独立实时进程”节点。

```mermaid
flowchart LR
  GA["C1p mc_gateway：Adapters + PolicyManager"]
  W["R0w mc_runner_worker：50Hz / 20ms"]
  RT["R0t mc_rt：200Hz / 5ms"]
  S["R0s mc_safety：100Hz / 10ms"]
  H["R0h device_hal：1kHz目标【待验证】"]
  ST["R1d 运行态与记录镜像"]
  GA -->|I09 准备切换，事件| RT
  RT -->|I10/I11 Snapshot/Reference：Worker 每20ms取| W
  W -->|I12/I13 Candidate/Exit：50Hz，有效性判断| RT
  S -->|I14 SafetyLease：失租禁运动| RT
  RT -->|I18 正常命令唯一出口：200Hz| H
  H -->|I19/I20 ACK与反馈；超时保护| RT
  RT -->|I22/I27 状态/故障记录旁路| ST
  classDef focus fill:#fff2c1,stroke:#ba7a12,stroke-width:3px,color:#1b1b1b
  class RT focus
```

**读图**：左边的 Worker 每 20 ms 最多提出一组新的策略目标，右边 HAL 收到由 RT 唯一出口发出的新设备命令；上下两条路径分别是 Safety 授权与设备状态反馈。图中 `GA` 是 **mc_gateway 进程边界**，不是 PolicyManager 本身；`Nav/RC` 的速度经其 Adapter 到 RT，不经过 PolicyManager。`RT` 高亮表示本章负责的 5 ms 线程，SnapshotBuilder、VelocityArbiter、SwitchCoordinator、JointMux、OutputGuard 是它内部协作的逻辑模块，而非等待对方 RPC 的实时子进程。**失败分支**：拿不到 Worker 的新候选时，RT 不停下来等；超过有效时效或保护不允许时，停止正常输出并依设备合同保护。

图例延续第1篇：实线表示运行时 IPC/数据；本图没有再画静态合同箭头。静态 `RunnerManifest/RobotDescription/Release` 的身份和来源已在定义面固定，RT **只使用已经验收和预加载的镜像**，不能在每拍从文件加载配置。

## 11.3 做什么、不做什么

| 模块 | 做什么 | 不做什么 |
|---|---|---|
| **McRtControlLoop** | 维持 200 Hz 固定拍；读取当前 Snapshot、VelocityArbiter 参考、Worker Candidate 与 sealed exit、I14 许可、I19 HAL 状态；调用同线程 SwitchCoordinator、JointMux、OutputGuard、ModeTransitionEngine；唯一发 I18，产生 I22/日志摘要 | **不**执行 ONNX/Python 训练推理，不等待 Worker `step`/HAL ACK，不运行 ROS executor、不在 5 ms 热路径读文件/打印大日志/分配堆内存、不发布全局 E_STOP |
| **SnapshotBuilder** | 根据 I20 和加载时冻结的本体映射构造统一拍的只读状态视图，显式保留每类反馈的序号、时标、年龄和有效性；通过 I10 共享给 Worker | **不**根据期望动作填造真实接触/姿态；不把失联数据补零伪装为有效；不改变模型 ObsSpec；不拥有 Worker 的历史缓冲或 HAL 原始反馈 |

**直接上下级关系**：HAL/设备提供真实 I20；SnapshotBuilder 固定数据视图；Worker 从 I10/I11 计算 I12；McRtControlLoop 通过第12–14章的逻辑模块复核并输出 I18；HAL 再给 I19/I20。第15章本地 SafetyKernel 以 I14 给许可，第4/5章 Gateway/PolicyManager 以 I09 给准备事务，外部系统门通过 I29 进入 RT。本章不重新实现这些相邻模块的算法和状态机。

## 11.4 内部设计

### 11.4.1 两个模块拥有的状态与数据

**McRtControlLoop 的活动数据**是当前拍的活动执行引用、只读状态镜像、已通过时效检查的最新候选、RT 阶段控制结果、已接受的设备状态与发令记录。`ActionEpoch` 的单一所有权实际在 RT 的 `SwitchCoordinator/ActionEpochStore`（第13章），而不是 McRtControlLoop 独立维护第二个 Epoch。`JointMux/OutputGuard` 各有自己的预分配计算状态，但最终只有 McRtControlLoop 调用 I18 正常设备发布。

**SnapshotBuilder 拥有不可变 I10 的构造权**：从 I20 读取关节/IMU/接触等具有独立时间与有效位的数据，按冻结的 I25 本体定义映射到统一关节索引，并为本控制拍建立一个逻辑上完整、不可变的 `RobotStateSnapshot`。同一运行中 Snapshot 身份随 RT 拍单调前进；Worker 使用 I10 时不能改写它。跨线程共享使用启动时分配的固定槽位、版本/序列检查或同等无阻塞机制；若槽位无法在有界检查中提供一致状态，该次读取无效，而不是等待对方释放锁。

**时钟边界**很重要：设备本地采样时钟、跨板映射的 robot time、用于审计的 wall time 不是同一种时间。对于必须比较的截止或反馈年龄，时钟映射不可信时将该字段判 invalid，不能用两块机器各自的 `CLOCK_MONOTONIC` 数值直接相减。关键反馈不允许用无限外推来遮住丢帧，支撑未知不能沿用上次已站稳结论。具体字段名、单位与允许年龄在接口篇 I10/I20 与冻结 HAL 合同中定义，本章不另造一套字段结构。

**候选和输出也不能混为一个对象**：Worker 的 I12 是“我建议这些关节做什么”；RT 的 I18 是“经过权限、Epoch、模态、限幅及 HAL 合同校验后唯一能够尝试发给设备的命令”。同一候选在 ZOH 期间可被重复采用，但每个 5 ms I18 都是新的正常设备命令与新的时效/序列校验机会，不能把上一条设备命令原样无限重复。

### 11.4.2 一个 5 ms 控制拍：正常路径和失败路径

单拍的**逻辑执行顺序**如下；这是同一线程内各模块的调用次序，不新增 I 系列接口。实际阶段 WCET 仍需目标平台测量。

1. **读取非阻塞镜像**：取 HAL 的 I19/I20、Safety 的 I14、Gateway 的 I29、Worker 的 I12/I13、当前已准备的 I09；每次读取只有固定有界重试，失败即标本拍无效。
2. **构造本拍 I10**：SnapshotBuilder 依据已冻结 I25 映射并检查新鲜度、完整性、时钟可信度；缺少重要关节/IMU/支撑则拒正常动态动作，不把无效状态变成“站稳”。
3. **产生有效运动参考**：从第12章 VelocityArbiter 获取经过 E03/I30 和内部 I05 双层准入的速度，形成 I11。离散 `quad_stand` 可以不要求产品输入源，但仍有正常动作的资源和安全门。
4. **检查候选/切换**：只取当前 Epoch 的最新完整 I12；核对候选采样、截止、周期、关节所有权与数值。遇 I09 切换准备由第13章检查目标首候选、I13、SafetyLease、HAL 预备确认；**不阻塞等待 Worker**。
5. **合成与保护**：调用同线程的 JointMux、ModeTransitionEngine、OutputGuard；逐关节 mask、模式、增益、极限、支撑和设备能力必须通过；没有已批准的后备目标不能“沿用上一帧正常力矩”。
6. **唯一正常发布**：全数通过才经 I18 向 device_hal 发布有效 `HalCommand`，设备随后用 I19 回报 ACK/拒收。RT 不因为没有同步看到 ACK 就在当前拍无限重试；异步状态无效按保护路径处理。
7. **状态与旁路记录**：将实际采用/拒收原因、阶段状态与设备健康送 I22（内部状态）和 I27（预分配记录）；E06 由 Gateway Adapter 对外发布，不是 RT 直接生产第二套产品状态 Topic。

如果本拍没有新候选，但上一个 I12 仍在 **25 ms** 允许年龄内、Epoch 未变、反馈/安全/模式有效，则可采用 ZOH 维持同一个**规范关节目标**。每拍仍重新检查；超过任一门槛转为已签发的本地保护/设备 `HAL_SAFE_OUTPUT` 处理，不能因“我们想要 200 Hz 连续发令”让过期输出永不失效。

**四种失败需要分开**：Worker 超时只影响候选可用性；HAL I19 拒收表示设备没有接受这次命令；SafetyLease 过期表示运动许可消失；I20 反馈过期意味着状态基础失效。这四者都可能使 RT 停止正常输出，但告警、锁存、恢复准入和设备兜底不同；不能统称“策略没跑起来”。

### 11.4.3 两个周期为什么可以共存：50 Hz 目标与 200 Hz ZOH

工作基线：Worker 50 Hz，每个 tick 间隔 20 ms，Obs/Inference/Codec 总计算预算 15 ms；RT 200 Hz，每 5 ms 尝试发布一次合法设备目标；HAL/设备环 1 kHz **仅为待签发硬件目标**。Worker 的 15/20 ms 计算预算、I12 的 15 ms 候选生成截止和 25 ms 有效时效是**不同约束**。

```text
时间（设计示例，非实测）：    0      5      10      15      20      25      30      35      40 ms
RT 200 Hz 控制拍：         |------|-------|-------|-------|-------|-------|-------|-------|
Worker 50 Hz：             [s0 → 计算 q0，最迟15ms]       [s1 → 计算 q1，最迟35ms]
候选交付：                                   q0                                 q1
正常命令可用性：            旧有效候选       q0       q0       q0       q0到期 → 保护 → q1
```

**四比一是周期比，不是每条候选都恰好输出四次的保证。**若连续两次 Worker 都接近 15 ms 才完成，则 `q0` 在采样后 15 ms 可用、到 25 ms 达到最大年龄；下一次 `q1` 可能直到 35 ms 才出现。RT 在 30 ms 拍不能为了填满 ZOH 隙间继续正常重复 `q0`，而必须进入批准的保护路径。这个时效空窗是**当前设计合同需要计入 HIL 的风险**，不能用“插值一下”隐藏，插值同样需要独立获批的训练与设备验证。

从 Worker 交付有效候选到过期前，`mc_rt` 可以在多次 5 ms 拍中使用同一个模型目标，但每次发给 HAL 的 I18 都要重新满足当前 SafetyLease、Epoch、反馈新鲜度和 OutputGuard。将控制计算放到 200 Hz 并不能自动提高训练时 50 Hz 策略的反馈信息量；相反，错误刷新历史/前一动作会造成训练部署时序错位。

### 11.4.4 同线程调度、内存和恢复

| 位置 | 节拍/资源 | 实时约束 | 超期或失效 |
|---|---|---|---|
| McRtControlLoop | **5 ms / 200 Hz**，RT 预算示例 **2.1/5 ms【建议、未测】** | 独立优先级/核心部署建议；所有工作有上界，**不等模型推理或 RPC** | 记录本拍真实超期，不补发过期命令；HAL watchdog 兜底 |
| SnapshotBuilder | 与控制拍同线程，读取固定 I20 | 启动预分配 ring/快照槽位；无堆分配、阻塞 mutex、磁盘、ROS executor | 读取不完整→snapshot invalid；相应 Action 保护 |
| Worker | 20 ms/50 Hz、15 ms 计算预算 | 不被 RT 同步调用，不抢 RT 硬保证的资源 | 迟到 I12 丢弃；不拖慢 RT |
| Safety | 10 ms/100 Hz、I14 30 ms 许可【设计】 | 尽量独核；RT 只读租约镜像 | 失租禁正常运动 |
| HAL/驱动 | 正常 I18 5 ms；设备看门狗目标 **15 ms【待定】** | 固件独立判断超时、拒收、单 writer；1 kHz 设备环【待定】 | RT 被杀、总线失联仍须按硬件合同执行安全输出 |

`mc_rt` 的内存应在启动和 Release 激活前分配、锁定并预触页；候选/快照/命令与日志使用固定容量，不能在 RT 路径 `new/delete` 或同步打印。HAL 的 ACK 状态为只读镜像，RT 对其读取有界，发现错 Epoch/错 writer/拒收或不新鲜就禁止继续正常发令。正常设备命令 I18 与硬件急停 I21 是**两条不同的设备控制路径**，不允许靠“暂停 RT”假装等效硬件急停。

## 11.5 上游接口：分别对应两个模块

字段、单位、截止与状态枚举在第18–23章冻结；这里的表只引用已批准的 E/I ID，不复制 protobuf/设备消息定义。**I10/I11 是 RT 内已构造后供 Worker 读取的数据；它们属于本章使用的跨模块合同，但不是 Worker 向 RT 反向提供的输入。**

**11.5.1 McRtControlLoop 的上游/内部输入**

| ID | 来源 → 本模块 | 传输/频率或期限 | 检查与失败 |
|---|---|---|---|
| **I09** | Gateway PolicyManager → RT | 非阻塞控制邮箱，准备事件 | Graph/Bundle/有效期不符不得提交 Epoch |
| **I10** | 同线程 SnapshotBuilder → RT 消费当前快照 | 本地已封存只读视图，每 5 ms | 关键观测无效禁动态正常候选 |
| **I11** | 同线程 VelocityArbiter → RT 消费参考并向 Worker 展示 | 有效参考镜像，Worker 每 20 ms 读取 | 源/单包 TTL/内部租约失效则按制动策略 |
| **I12** | Worker → RT 候选 | 50 Hz，生成截止 15 ms，最长保持 25 ms | 旧 Epoch、过期、NaN、mask 错丢弃 |
| **I13** | Worker → RT 封存退出决策 | 50 Hz，25 ms 上限；**P0 未关闭** | 不得把 pre-step READY 当成物理切换已安全 |
| **I14** | SafetyKernel → RT | 100 Hz 发 Lease，TTL 30 ms【设计】 | 失租/撤权立即禁正常输出 |
| **I19** | device_hal → RT | 只读状态镜像，建议≥200 Hz【设计】 | ACK/拒收/状态时效错进入保护 |
| **I29** | state_machine E09/平台 Safety → RT | Gate Adapter 固定镜像，事件/心跳 | NOT_READY/E_STOP/过期禁新动作和正常运动 |

**11.5.2 SnapshotBuilder 的上游**

| ID | 来源 → 本模块 | 传输/频率或期限 | 检查与失败 |
|---|---|---|---|
| **I20** | device_hal → SnapshotBuilder | 反馈 ring，目标 200–1000 Hz【硬件待定】 | 设备状态缺失、序号倒退、时基错误 → 对应观测 invalid |
| **I25** | 本体/HAL 配置 → SnapshotBuilder | 加载时冻结的只读 RobotDescription/Calibration | 关节索引、方向、标定不可兼容时不建立正常快照映射 |
| **I19** | device_hal → RT 状态镜像，供 Snapshot 有效性判断 | 非阻塞，5 ms RT 拍检查 | HAL 自身失联/FAULT 不得靠正常传感帧假装全部健康 |

I25 是 Stage 1 已登记的静态资产接口，而不是 RT 每拍新增的一次配置服务调用。

## 11.6 下游接口：分别对应两个模块

**11.6.1 McRtControlLoop 的下游/本拍输出**

| ID | 本模块 → 消费者 | 传输/频率 | 失败语义 |
|---|---|---|---|
| **I10/I11** | Snapshot/参考经现有只读共享路径 → Worker | RT 产生，Worker 50 Hz 取样 | Worker 无有效输入不允许产生可用候选 |
| **I18** | **唯一** `mc_rt` → `device_hal` | 独占设备 SHM，**200 Hz/5 ms** | HAL 拒收或无许可时停正常发令、触发保护 |
| **I22** | RT/安全/设备状态镜像 → Gateway MotionStatusBuilder | 状态 50 Hz + 事件 | 下游缺数据标 UNKNOWN，不宣告物理稳定 |
| **I27** | RT 的预分配记录 → 异步 BlackboxRecorder | 每个 RT 拍及故障事件 | 记录满/慢不能阻塞 RT；故障窗口不完整须标记 |
| **I16/I17** | RT 中 SwitchCoordinator/ModeTransitionEngine → HAL 准备通道 | 异步事件，**并非 McRtControlLoop 再造的独立发布者** | HAL 未准备就绪时不提交对应 Epoch/Mode |

**11.6.2 SnapshotBuilder 的下游**

| ID | 本模块 → 消费者 | 传输/频率 | 失败语义 |
|---|---|---|---|
| **I10** | 当前 RT 拍控制逻辑及 Worker ObservationBuilder | RT 每 5 ms 构造，Worker 每 20 ms 取样 | 未封存/版本不一致/过期，消费者必须按 invalid 处理 |
| **I22** | Snapshot 的有效性摘要通过 RT 既有状态聚合 → Gateway | RT 内部只读状态的既有投影 | 不把失效传感器数据转成对外“正常姿态” |

注意：I22 的真实聚合者仍是第17章的 MotionStatusBuilder；SnapshotBuilder 不自行实现第二条产品 E06 Topic。I16/I17 属于第13/14章逻辑模块借用本控制循环执行的 HAL 准备通道，RT 不为每个子模块开一条额外设备写者路径。

## 11.7 与 MC 框架的连接

| 框架边界 | 使用的已批准接口 | 本章承担的连接责任 |
|---|---|---|
| 产品动作和准备 | E01 → I01（第4/5章）→ **I09** | 只消费准备事务；RT 不解析兼容 McAction 数值 |
| 产品输入源和速度 | E03/E05 → I30/I05/I02/I03；**I11** | RT 使用 VelocityArbiter 已验证的参考，产品输入源不直接成为 HAL writer |
| Worker 输入 | **I10/I11** | 快照与参考是只读、带时效的现有数据合同；Worker 不能修改 RT 拍 |
| Worker 结果 | **I12/I13** | 最新有效候选和退出判据分开处理；P0 作为硬风险保留 |
| 本地安全/整机门 | **I14/I29**、I06 影响本地安全 | 每拍检查；本地保护不发布全局 E_STOP |
| HAL 设备合同 | **I15–I20**（本章正常数据重点 I18/I19/I20） | 只有 RT 有正常写权；ACK/准备非阻塞；硬件侧看门狗另行证明 |
| 状态/证据 | **I22/I27** → Gateway E06、异步记录 | 对外 E06 唯一由 Gateway 发布；记录不影响 RT 截止 |

**Session、ControlLease、SafetyLease、HAL writer 是四个不同的授权位置**。RT 不需要在 5 ms 内去 RPC 查询 Session：Gateway 已在 E→I 适配、编排阶段完成身份检查，并把已批准的资源权与系统门做成有界只读镜像；RT 每拍复核其有效性。对于连续速度，产品 InputSourceLease（1000 ms 默认）还必须与内部 ControlLease（500 ms/≤150 ms 续租）和单帧速度 TTL 同时成立，不能把产品的源优先级当成真实电机安全许可。

## 11.8 关键不变量和失败模式

| 不变量 | 具体故障注入 | 预期软件反应 | 更低层与未验证部分 |
|---|---|---|---|
| **RT 每 5 ms 不等待 Worker** | Worker `step()` 挂死 50 ms | RT 没有阻塞式 IPC；过期 I12 拒绝；真实 RT deadline 另测 | 设备独立 watchdog 必须 HIL 验证 |
| **Snapshot 必须不可变且完整性显式** | I20 关节/IMU 乱序、NaN、丢帧 | 标 invalid，正常危险 Action 不使用旧/补零反馈 | 真实传感器诊断能力【待定】 |
| **唯一正常设备写者** | 从 Gateway/Worker 冒用 writer_id 或共享区 | OS/HAL 拒绝，I18 只接受授权 RT | Writer ACL/token/设备独立性【未验证】 |
| **Candidate 和 HAL 命令分离** | 伪造旧 Epoch I12、mask 冲突、过期候选 | RT 不合成不发布；不得继续无限保持上一目标 | 实际驱动拒收仍需设备签收 |
| **ZOH 不越过 25 ms** | Worker 两次计算均在第15 ms 返回 | 旧候选到期后的 RT 拍保护，不以插值掩盖空窗 | 保护动力学是否可接受【待HIL】 |
| **Safety/系统门必须逐拍生效** | I14 撤权、E09 E_STOP 或 I29 失新鲜度 | 禁正常发布，不等待上级重试 | 物理急停 I21 独立性【未验证】 |
| **HAL 拒收不是成功** | I19 返回旧 seq、EPOCH 错、CRC 或 deadline 错 | RT 锁存或上报并进保护；不能以重发旧命令消故障 | ACK 最坏延迟/watchdog【待定】 |
| **没有未知支撑的默认位置保持** | 冷启/复位、Form=UNKNOWN、支撑不可信 | `INIT`，不进入未经验证 SAFE_HOLD/Balance/Q2B | HAL_SAFE_OUTPUT 实际动力学【未验证】 |

**P0 必须独立单列，不能用上表中的“0 阻塞”掩盖。**现行 I13 可在 Worker 执行 `step()` 前封存 `READY`。现行 Schema Canon 的快照序差上限为 **4 个 RT tick**，并要求年龄不超过 **25 ms**；但这只检查身份与消息新鲜度。如果 step 立即进入不可打断阶段、产生 NaN/fault 或挂死，RT 仍可能在 25 ms 内采纳一个从身份和时间看都合法、但从实际相位看错误的 `READY`。这时**RT 依然可以保持 5 ms 周期，却错误地提交了新 Epoch**，所以“RT 没卡住”不是通过验收。此项需在第13/21/25/29章修复合同和验证：READY 已发布→step 挂死/NaN/相位变化三种注入均应使 RT **0 次错误提交、HAL 0 次接受未经授权的新 Epoch**；未提交前允许继续接收当前合法旧 Epoch 的安全命令，若已完成合法切换则必须拒绝其后的旧 Epoch。本样板章只标注已知缺口，**不把修法写成已实施**。

## 11.9 配置、测试与签收

| 级别 | 测试要点 | 明确通过标准 | 状态边界 |
|---|---|---|---|
| RT 单元/静态检查 | 热路径禁堆分配、阻塞锁、同步 IPC/磁盘/模型推理；固定 ring/版本重试 | 关键路径无未界定阻塞点；退化行为显式 | 代码实现和检查工具尚需交付 |
| Snapshot 合同测试 | I20 每类数据插入倒退 seq、不同步、NaN/Inf、关节缺项 | I10 保留 invalid/时间来源，无零填充、无静默修复 | 静态测试不证明硬件标定正确 |
| 频率调度测试 | 50 Hz Worker + 200 Hz RT，连续候选及尾延迟 | Worker 只按20 ms运行；RT按5 ms；候选年龄>25 ms禁正常复用 | 15/20 ms 是目标预算，非实测WCET |
| ZOH/限幅测试 | 输出按 4:1 名义重复，插入晚到/丢包/模式变化 | 每拍按当前安全约束复核；无未批准的200 Hz推理/插值 | 连续接触/力矩影响尚未 HIL |
| P0 故障注入 | READY→step 挂死50ms、READY→NaN、READY→不可中断phase | RT 0 错误 Epoch 提交；HAL 0 未授权新 Epoch 接受；不阻塞 RT | **当前未通过，是真实切换上机阻断** |
| HAL 硬件合同测试 | 杀 RT、断总线、旧seq、双 writer、错误 epoch、CRC/过期 | 设备真实 ACK/保护/撤权按签发合同执行 | FakeHal PASS 不能替代固件/电气证明 |
| 安全与启动 | `INIT/UNKNOWN`、I14失租、I29过期、系统E_STOP | 没有正常不安全目标，不自动从 E_STOP 恢复原 Epoch | 支撑/失能/阻尼后果需真实设备验证 |
| 实时长稳 | 满载/IRQ/热节流、内存压力、Worker kill、Safety kill | RT 完整时序证据、零未解释正常输出；Safety 失租及时保护 | 没有平台 WCET/HIL 报告不能标已通过 |

运行证据至少将 I10/I12/I18/I19、I14/I29 的时间关联到相同启动身份、当前 Epoch 和实际 HAL 接受结果；数据通过 I22/I27 留档，但 RT 不能为了记录故障而阻塞。日志不能只报告 p99 而把最坏一次发令超期当作不存在。**当前 50 Hz 策略和 200 Hz RT 的组合仍是目标设计，尚无 Collie 真实 WCET 和 ZOH HIL 证据。**

## 11.10 常见误解：回到“站起来”

1. **“200 Hz 发布就是 200 Hz 推理。”** 不对。`quad_stand` 的 Runner 按 50 Hz 提候选，RT 每 5 ms 重新检查已到达的候选并发设备命令；不默认插值。
2. **“Worker 算慢了，RT 等几毫秒就好。”** 不对。RT 不等 Worker。迟到或过期的候选拒绝，必要时保护；真实截止由 WCET/HIL 证明。
3. **“Snapshot 是 Worker 从各个 Topic 实时拼出来的。”** 不对。SnapshotBuilder 在 RT 已冻结的拍上从 HAL 反馈构造不可变 I10；Worker 只读，ObsBuilder 才依 Manifest 决定模型观测维度。
4. **“输出目标还没变，直接重发上一条 HalCommand 就行。”** 不对。ZOH 允许使用仍有效的同一规范目标，但每拍必须验证 Epoch、权限、反馈、模式与新 seq/deadline；过期不能无限重复。
5. **“只要 SafetyLease 还有效，E_STOP 也不影响 RT。”** 不对。`state_machine` 的 E09/I29 是独立强门控；MC 本地安全只能收紧，不能覆盖或解锁全局 E_STOP。
6. **“`can_exit` 有 25 ms TTL 就不会错。”** 不对。P0 是 step 前 READY 的**语义竞态**，不是单纯消息超时；RT 可能按时提交错误 Epoch。
7. **“RT 直接发 `McCommonState` 就是最省事。”** 不对。I22 是内部视图，E06 是产品唯一对外状态；Gateway Adapter 负责产品兼容字段与来源归属。

**本章进入下一阶段的判断**：能说明 Snapshot 的真正生产者、同一候选为何能被重复发布、为什么 RT 不能等待 Worker、每个失败点由谁保护，即达到了“可用于拆编码任务”的样板质量；**不代表 P0 已修、HAL 能力已确认、50 Hz 性能实测或准许真机运动**。

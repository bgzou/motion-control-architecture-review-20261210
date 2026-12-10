# Collie 轮足机器人运控服务架构设计 V1.0 — Part 4

> **范围：D7 安全设计；D8 并发与实时性。** 安全等级、物理停止距离、机械载荷、跌倒判据和驱动器安全状态没有 Collie 实测，不在本文伪造。`15 ms HAL 命令看门狗`、`30 ms SafetyLease`、`100/200 Hz`、各 WCET 预算都是【建议】初值，必须在 HIL/实机条件下验证并冻结。对照【事实 E6】T1 的多层防线，不复制其角度、温度或超时阈值。

# D7. 安全目标、失效模型及防线

## D7.1 安全目标与严重危险

安全目标按“避免接触伤害、限制失控运动、保留故障可追踪性、在单一软件故障下避免无限继续输出旧命令”定义。**不能宣称所有故障都可避免跌倒**：动态双足掉电、无姿态反馈或失去支撑时不存在通用安全保持姿态；DAMPING、零力矩、刹车和抱死的风险也取决于物理位置、旁人距离及轮胎/关节构造。

### 表 D7-1：危害清单（至少 8 类）

| H# | 危害/后果 | 触发示例 | 保护目标 | 必须验证的残余风险 |
|---|---|---|---|---|
| H01 | 跌倒/砸人 | 双足失稳、接触错误、地面打滑 | 及时撤销危险运动，限制恢复 | 双足跌落能量不能被软件消除 |
| H02 | 失控移动/撞人 | 速度源断流、源切换竞态 | 有界制动时间/距离 | 下坡/低摩擦可能无法及时停 |
| H03 | 超速/高速冲击 | 原始动作输出超限 | HAL/Guard 逐关节速度、加速度与命令变化率限制 | 物理惯量造成的滞后 |
| H04 | 机械越界/关节损伤 | 错误关节顺序、绝对位置指令 | 机械软限位+驱动限制 | 错标定使软件限位本身错误 |
| H05 | 过流/过温/堵转 | 高增益、碰撞、长时间高扭矩 | 驱动保护+控制律力矩预算 | 电机温度估算偏差、过流瞬态 |
| H06 | 通信断流/实时停顿 | Worker/RT/HAL/总线挂死 | 各层独立截止时间与看门狗 | 总线最后一帧可能被固件保持 |
| H07 | 模型/观测异常 | NaN、张量错位、错误权重 | 加载校验+Golden+运行时有限性与范围 | 错误但数值有限的模型输出 |
| H08 | 非法/重放请求 | 越权 SDK、旧速度包、恶意模型替换 | 鉴权、序号/时间与签名 | 凭证泄露、内部威胁 |
| H09 | 形态切换夹伤 | Q2B/B2Q 有人靠近、支撑不稳 | 进入净空许可+阶段守卫 | 盲区/传感误报、无法停在任意相位 |
| H10 | 意外恢复运动 | 急停后旧 Action 自动恢复 | ESTOP 锁存、人工复位与新 Epoch | 操作者判断错误 |

## D7.2 FMEA 表

FMEA（Failure Mode and Effects Analysis，失效模式与后果分析）在此给出设计版，风险优先数不填写虚构评分。产品、功能安全和本体负责人必须为真实严重度、发生概率和可检测性签发数字及措施有效性。

### 表 D7-2：失效模式、检测、反应、残余风险

| 失效模式 | 第一检测点 | 反应（不能等待推理） | 更低层兜底 | 残余风险/验收证据 |
|---|---|---|---|---|
| Worker 卡在 ONNX | RT 候选 deadline；Worker supervisor | 不采用旧输出，Guard 进入批准的保护 | HAL 命令超时 | 保护姿态受限；注入无限阻塞测试 |
| RT 线程挂死 | HAL `seq/deadline` 看门狗 | HAL 直接拒收/转设备保护 | 驱动器超时/硬件安全链 | HAL 实现缺陷；杀 RT/占核测试 |
| IMU/关节过期或时间倒退 | Snapshot + SafetyKernel | 关键观测 invalid，撤销正常许可 | HAL 反馈看门狗 | 假时间戳仍需传感器自检 |
| Runner 输出 NaN/Inf | Worker/RT 两次有限性检查 | 拒绝整个有影响的候选 | Guard/驱动模式限制 | 有限数错误不一定被发现，Golden 覆盖 |
| 电机过流/过温 | HAL/驱动器 + SafetyKernel | 降额/停机，锁存设备故障 | 驱动器硬限 | 温升有惯性，保护曲线需实测 |
| Q2B 中接触滑失 | 接触/轮速/姿态监测 | phase-specific fallback；无有效回退则保护 | HAL/硬件 | 仍可能倾倒；封闭环境试验 |
| 速度源重放或持续旧非零 | Arbiter source seq/TTL | 丢弃，按速度包络减速 | MotionSafetyKernel 时间检查 | 坡面制动能力不足 |
| 所有权配置重叠 | Registry + JointMux | 禁止加载/提交 | Guard 只接受单一合成目标 | 错误独立 masks 需回放验证 |
| 资产签名不匹配 | Release validator | 资产拒绝激活、保留旧版本 | 只读文件与安全启动 | 可信密钥失窃/供应链破坏 |
| ESTOP 通路被网络阻断 | 硬件安全输入/本地 Safety | 物理急停直接作用硬件 | 驱动器/安全电路 | 电气共因失效需安全分析 |
| SafetyKernel 停机 | RT Lease 到期 | 终止正常输出，进入保护 | HAL 看门狗 | 共同内核/电源故障 |
| 错误关节零点/方向 | 交付映射 Golden、HAL 设备验收 | 加载拒绝或限能停止 | 硬限位/电流保护 | 仅软件验证不足以排除机械错误 |

## D7.3 分层防线与权限

```mermaid
flowchart TB
  T["平台系统模式/任务准入"] --> A["MC PolicyManager + Runner Enter/Exit Guards"]
  A --> R["Runner / Inference 候选"]
  R --> M["JointMux"]
  M --> O["OutputGuard：每拍输出限制"]
  K["MotionSafetyKernel：安全态/短 Lease"] --> O
  O --> H["HAL：序号/新鲜度/关节模式/设备保护"]
  H --> D["驱动器过流、过温和命令保护"]
  E["独立物理急停与安全回路"] --> D
  D --> MOTOR["关节和轮"]
```

### 表 D7-3：各层的权威和不可替代职责

| 层 | 是否依赖 ONNX | 所拥有的权限 | 自己失效时的下一层 |
|---|---|---|---|
| 平台 Safety/SystemMode | 否 | 业务准入、系统 E_STOP 模式、禁止新任务 | MC 自治/硬件链 |
| Runner 自身守卫 | 经典/模型可选 | 只报告能否进入、退出及有效候选 | JointMux/Guard 拒绝 |
| MotionSafetyKernel | **否** | 本地运动安全等级、Lease、故障锁存 | RT 发现失租；HAL 看门狗 |
| OutputGuard (`mc_rt`) | **否** | 唯一正常写 HAL 的命令检查 | HAL 超时独立保护 |
| HAL | **否** | 设备协议校验、超时/模式/驱动安全 | 电机驱动器、硬件急停 |
| 硬件急停 | **否** | 物理断能/安全停止，由电气设计实现 | 机械/电气剩余风险分析 |

**普通 Action 不得选择 `DAMPING`/`ESTOP` 为“特技模式”。** 请求停止可以由上游发起，但保护等级和解除权限必须受平台/本地安全协议约束。

## D7.4 本地安全状态机、锁存与恢复

```mermaid
stateDiagram-v2
 [*] --> SAFE_HOLD: 启动默认
 SAFE_HOLD --> NORMAL: 健康+授权+机械支撑已确认
 NORMAL --> DEGRADED: 可控故障/限速
 DEGRADED --> NORMAL: 回滞+授权+检查
 NORMAL --> SAFE_HOLD: 已验证的受控停车/保持
 DEGRADED --> SAFE_HOLD: 禁止继续移动
 NORMAL --> DAMPING: 姿态失稳或无法安全保持
 DEGRADED --> DAMPING: 失稳/超时
 SAFE_HOLD --> DAMPING: 支撑或反馈失效
 NORMAL --> ESTOP: 硬件/严重事件
 DEGRADED --> ESTOP: 硬件/严重事件
 SAFE_HOLD --> ESTOP: 硬件/严重事件
 DAMPING --> ESTOP: 硬件/严重事件
 ESTOP --> RECOVERY: 硬件复位+人工授权+空场+自检
 DAMPING --> RECOVERY: 人工/安全许可
 SAFE_HOLD --> RECOVERY: 人工/安全许可
 RECOVERY --> SAFE_HOLD: 受控完成
 RECOVERY --> DAMPING: 失败/超时
 RECOVERY --> ESTOP: 严重故障
```

| 迁移 | 进入条件 | 锁存/复位策略 |
|---|---|---|
| NORMAL→DEGRADED | 电量/温度/系统负载轻度异常 | 限速/能力白名单，恢复需要连续健康窗口 |
| 任意正常态→SAFE_HOLD | 安全且**可稳定保持**的减速后姿态 | 危险请求停用，重新准入后才可恢复 |
| 任意→DAMPING | 失稳、关键反馈故障、不满足保持条件 | 故障锁存，恢复需要专门许可 |
| 任意→ESTOP | 物理急停、严重安全触发 | 双重状态：硬件复位及软件锁存；普通 RPC 不得清除 |
| ESTOP/DAMPING→RECOVERY | 传感器有效、环境清空、动作已验证、人工授权 | 新 ExecutionId/Epoch；最多次数和失败目标 |
| RECOVERY→SAFE_HOLD | 物理完成判据+稳定窗口 | 不自动恢复之前任务或非零速度 |

**SafetyLease：** 每份许可绑定 `boot_id, safety_epoch, sequence, issued_mono_ns, expire_mono_ns, permitted_mode_mask`；只有本机 SafetyKernel 有权写（OS 权限保护的专用 SHM），RT 每个 5 ms tick 验证。建议监护频率 100 Hz、Lease 30 ms，若 SafetyKernel 停止续发，RT 最迟在许可到期后的下一个 tick 禁止正常命令；若 RT 自身卡死，HAL 的独立命令看门狗生效。Lease 不承诺 30 ms 以内检测所有故障：故障检测还包含传感器采样、监护周期与判定窗。严重安全中断通过独立事件标志快速撤销，物理急停完全独立。

## D7.5 八种故障逐步走查

### F01：推理挂死

1. Worker 在当前 Epoch 的 ONNX `run()` 中无限阻塞，无法返回候选。
2. RT 在候选 deadline 到时未收到合法 `(epoch,tick)`；**绝不阻塞等待**。
3. RT 对上一次候选只允许在经验证的短 hold 窗内继续整形；超过则 Guard 选择保护目标，并向 SafetyKernel 上报。
4. SafetyKernel 锁存 `INFERENCE_TIMEOUT`，不再授予该类正常运动；Gateway 接收到异步失败事件。
5. 如果 RT 也停止，HAL 在命令看门狗到期后进入驱动级安全状态。
6. 验收：挂死 Worker 不得导致 RT 周期停止、不得无限复发旧命令，必须有触发时刻与输出审计。

### F02：反馈过期/倒退

1. HAL 停止提供新 IMU 或某承重关节反馈，或出现采样时间倒退。
2. Snapshot 记录原始 seq、每源 stamp/age，设置 invalid，**不补零**。
3. Runner 收不到合法的新 StepInput；RT 与 SafetyKernel 独立检查同一源有效性。
4. `OutputGuard` 撤销正常输出，按当前支撑/形态执行经过验证的替代；双足失姿态反馈不承诺 SAFE_HOLD 可行。
5. 状态事件保留 `sensor_id`, `age_ns`, `invalid_reason`；只有重新确认反馈连续性与安全复位后可恢复。
6. 验收：单个关节、IMU、全部反馈分别断流均有不同 fault_mask；无继续正常行走。

### F03：模型输出 NaN/Inf

1. 模型或解码前输出某维 NaN/Inf。
2. Worker 的 tensor validator 拒绝本次输出，不允许 clamp NaN 来伪装为合法值。
3. RT 再次扫描所有活动输出通道；若有非有限值立刻拒绝候选并记录维度索引。
4. Guard 进入安全替代，SafetyKernel 锁存模型故障；该资产版本被标记不可自动再次激活。
5. 验收：每个张量边界、JointMux 和最终 HAL 命令均保证无 NaN/Inf。

### F04：Q2B 切换中急停

1. Q2B 正处于声明不可普通打断的 phase，收到物理急停。
2. 硬件急停直接作用设备安全链，不等待 `can_exit()`、PolicyManager 或 ONNX。
3. 同时 SafetyKernel 锁存 ESTOP、撤销 Lease；RT 停止接收 Q2B 正常候选。
4. 任何晚到的 Q2B 候选均因安全状态/Epoch 被拒收；不能自动执行 B2Q 反向轨迹。
5. 急停解除不恢复 Q2B 或此前速度；新授权下执行环境/支撑检查后才能进入 RECOVERY。
6. 验收：在 Q2B 每个 phase 注入急停，确认物理安全链有效与不自动复动。

### F05：双足动态失稳

1. 姿态、角速度、接触/滑移联合指标超出当前 Balance 认证包络。
2. SafetyKernel 不等待 BalanceRunner 报错，撤销正常输出许可；RT 标记失稳故障。
3. 对当前姿态查询已批准的 `form/support/fault → fallback`：可控时进入受控降能，不可控时交由 HAL/硬件保护。
4. 禁止继续使用上一次 Balance 的正常力矩/位置目标；同时取消 Overlay 和导航速度。
5. 进入 DAMPING/ESTOP 后锁存，自动起身默认禁止。
6. 验收：仿真/HIL 以及封闭环境扰动实验需报告误触发、漏触发、跌落能量与响应时间。

### F06：速度通信断流

1. 导航/遥控 source 不再发新 `seq`，但上一次仍为非零速度。
2. Arbiter 按该来源 TTL 检查 `stamp_robot_ns`（与接收时间及同步质量交叉校验），过期置无效。
3. 输入参考按当前 Action 已验证的制动/减速包络趋于零，不允许继续保留原非零速度。
4. 若反馈表明无法在最大允许停车窗口内稳定，SafetyKernel 升级到保护状态。
5. Task Engine 接收失源事件，不能通过再次发送过期缓存恢复控制。
6. 验收：随机丢包、乱序、网络重放、短抖动、长断流、切换源中断全覆盖。

### F07：越权或重放请求

1. 外部客户端尝试直接设置安全等级为 NORMAL、调用未授权变形，或重放旧速度。
2. Gateway 验证身份、会话权限、来源租约、request_id/seq/nonce/时效；不合法直接拒绝。
3. 禁止将该请求投递到 RT 切换邮箱；不修改 ActionGraph 或 SafetyKernel 锁存。
4. 审计记录来源及拒绝原因，不在日志中保存凭证原文；异常次数达到阈值限流。
5. 如果怀疑安全关键命令通道被入侵，则可升级保护，不以网络异常直接授权新运动。
6. 验收：仿冒 source、非法 ACL、改 payload 重试、过期 seq、未签名资产全部拒绝。

### F08：模型加载失败

1. 新 Action 的模型 SHA 不匹配、tensor shape 错误或运行时预热失败。
2. Registry 标记 `BROKEN/NOT_RELEASED`，Worker 不进入目标 Runner。
3. PolicyManager 终止 PREPARING，若旧 Action 仍在活动 Epoch 且健康，则继续旧合法动作；RT 不提交新 Epoch。
4. 若故障同时影响当前资产，RT 由 Guard 进入保护；禁止“半加载”候选控制。
5. 回滚到经签名的上一个完整 Release，仅在系统安全状态激活。
6. 验收：损坏模型、错版本 ONNX、缺辅助 tensor、模拟 OOM、断电重启均能拒绝且可追溯。

## D7.6 独立性论证与缺口

```mermaid
sequenceDiagram
 autonumber
 participant E as 物理急停
 participant H as HAL / 驱动器
 participant S as mc_safety
 participant RT as mc_rt
 participant W as Worker/ONNX
 participant T as Task/日志
 E->>H: 直接电气安全输入
 H->>H: 驱动器保护（不等MC响应）
 S-->>RT: revoke lease / ESTOP
 RT->>RT: 不再采用任何 Worker 候选
 RT-->>H: 若软件路径有效则发送保护命令
 Note over W,T: 推理挂死或任务/日志崩溃不阻塞以上路径
```

独立性有三个层次：①**逻辑独立**：安全判断和保护函数不调用 `InferenceBackend`、不经 Task Engine、日志仅为旁路；②**调度独立**：Safety/RT/Worker 线程与核资源分开，RT 不持业务锁、无动态分配；③**硬件独立**：在 RT 被杀死、操作系统故障和电源共因故障场景下仍须有 HAL/驱动器/安全电路的已验证保护。前两项是软件方案目标，第三项需要本体/电气团队实际证明；未证明不能宣称功能安全完整。

**功能安全与认证：** 参照 ISO 12100 风险分析、与机器人使用场景相关的安全标准、ISO 13849-1 的 PL 或 IEC 61508 的 SIL 要求应由产品合规负责人做适用性判断及风险分配。本文中的 Guard/Lease 是**工程安全措施**，没有经过第三方认证、诊断覆盖率/失效概率计算、硬件安全完整性证明，**不得直接标为 PL d 或 SIL 2**。最终等级由使用场景、危险分析和验证证据决定。

---

# D8. 并发、实时性与内存

## D8.1 线程与 CPU 资源规划

以**抽象核 H0（HAL）、R0（RT）、S0（Safety）、W0（Worker）、N0（非实时）**说明，待计算平台冻结后映射到物理核；它们不表示 Collie 已有 5 个可专用内核。若核心数量不足，必须重新做共核运行预算/隔离并通过 HIL，不能直接去掉安全调度证明。

### 表 D8-1：进程/线程配置建议

| 进程.线程 | 工作 | 周期/目标 | 优先级建议 | 核/栈建议 | 队列 | 超时/失效处理 |
|---|---|---|---|---|---|---|
| `device_hal.bus_loop` | 执行器命令及反馈 | 设备要求，目标 1 kHz | FIFO 95（示例） | H0 / 128 KiB | 固定 4 槽 | MC 命令 15 ms 超时→设备保护 |
| `mc_rt.control_publish` | SNAP/Arbiter/Switch/Mux/Guard/publish | **5 ms，200 Hz** | FIFO 90 | R0 / 256 KiB | 最新候选 4 槽 | 自监测 WCET，HAL 超时兜底 |
| `mc_safety.monitor` | 独立监控/Lease | **10 ms，100 Hz** | FIFO 88 | S0 / 128 KiB | 重要事件 16 槽 | 不续租→RT 禁止正常输出 |
| `mc_runner_worker.step` | Obs/模型/Codec/Runner | **10 ms，100 Hz** | SCHED_OTHER 或经测试的 DEADLINE | W0 / 512 KiB | snapshot/candidate 各 4 槽 | 超 8 ms 结果作废；超时计数 |
| `mc_runner_worker.loader` | 资源校验/预热 | 事件级 | OTHER | N0 / 512 KiB | 4 个加载请求 | 无法加载→拒新 Action |
| `mc_gateway.rpc` | ROS/DDS/RPC/权限/队列 | 事件 | OTHER | N0 / 512 KiB | 请求 32 槽 | 拒绝/限流 |
| `mc_gateway.status` | 状态/事件/诊断 | 20 ms + 事件 | OTHER | N0 / 256 KiB | 状态 4 / 事件 256 | 丢非关键状态，保留故障序号 |
| `mc_gateway.logger` | 黑匣子与文件 I/O | 异步/降采样 | OTHER | N0 / 512 KiB | 预分配 ring | 磁盘满不阻塞 RT |

`SCHED_FIFO` 数值只为优先级关系示例，部署时需要与 IRQ、HAL 和系统其他实时进程一起审查。优先级高不意味着 CPU 可用；必须核对热节流、IRQ 抢占、内核不可抢占段、cgroup 预算与电源模式。Worker 采用独立核/进程，防止模型引擎阻塞 RT；高优先级 RT 不允许在回调内调用任何可能阻塞的同步 IPC。

## D8.2 RT 路径同步原语规则

| 位置 | 机制 | 允许情况 | 禁止 |
|---|---|---|---|
| HAL→RT Snapshot | 有界单写多读 ring + 序列号/版本一致性检查 | 非阻塞拷贝固定大小结构 | 等待新包、信号量 |
| Worker→RT Candidate | SPSC ring / 最新值邮箱，附完整身份校验 | 无分配、读取验证过的封存块 | 互斥锁、无界队列、指针跨进程 |
| Gateway→RT 切换 | bounded MPSC 控制邮箱，由 RT 单点消费 | 事件拒绝/超时、准备事务不可变 | RPC 回调直接更改活动 Epoch |
| Safety→RT Lease | 单写者只读共享页，序号+过期校验 | 每拍快速读；严重事件独立标志 | RT 等待 Safety 回复 |
| RT→HAL 命令 | 单一写者共享内存 + seq/deadline | 发布最新命令，HAL 拒收旧 seq | ROS callback 直接发同一关节 |
| RT→日志 | 固定环、无阻塞写 | 满时统计丢包 | `malloc/new`、磁盘、格式化大字符串 |
| Worker Runner state | 每实例单线程所有权 | 无跨实例可写状态 | 跨 Runner 共享历史/滤波指针 |

构建期禁止 RT 代码调用：`new/delete/malloc/free`、阻塞 mutex、文件 I/O、DNS、同步 RPC、模型加载、printf、可能分配的异常处理、不可界定时长的 GPU 同步。预分配 `mlockall`/预触页、限制栈深、检查 page fault。`mc_rt` 的所有外部输入通过 fixed-size copy 进入本地只读视图。

## D8.3 WCET 预算与检测

**WCET（最坏执行时间）是控制截止时间证明所需的上界；p99 不等于 WCET。** 下表是要在目标 OS/硬件上验证的**预算要求**，不是已有 WCET 结果。应通过代码路径静态界定 + CPU 压力/IRQ/温度/内存/缓存负载实验获取最坏观测值和安全裕量；极端中断仍须靠 HAL/硬件看门狗处理。

### 表 D8-2：RT 5 ms 主循环预算

| 步骤 | 建议预算 |
|---|---:|
| 获取并冻结 Snapshot（固定长度） | 0.20 ms |
| 校验新鲜度、时基、限速参考 | 0.20 ms |
| 速度来源仲裁/整形 | 0.15 ms |
| 读取候选、Epoch、deadline/CRC | 0.20 ms |
| JointMux 所有权合成 | 0.25 ms |
| 跨拍目标整形/增益转换 | 0.35 ms |
| OutputGuard 逐关节检查 | 0.30 ms |
| HAL 共享内存写发布 | 0.25 ms |
| Tick 统计/状态环记录 | 0.20 ms |
| **合计** | **2.10 ms / 5.00 ms** |
| **调度与抖动保留** | **2.90 ms** |

Worker 10 ms 预算：snapshot/input 0.2、Observation 0.8、Inference 5.0、Codec 0.5、Overlay 0.6、验证/发送 0.5 = **7.6 ms**，保留 2.4 ms。不同 Runner 组合的总预算不能简单套用：两个重型模型同时运行时必须测量总 CPU/GPU 队列，超过预算则拒绝组合或降低能力而不是继续超期运行。

```mermaid
sequenceDiagram
 autonumber
 participant H as HAL 设备环
 participant RT as mc_rt 5ms
 participant W as Worker 10ms
 participant S as Safety 10ms
 H-->>RT: snapshot data (seq,stamp,valid)
 RT->>RT: validate/ref/mux/Guard ≤2.1ms
 RT-->>H: joint command (deadline,seq)
 RT->>W: snapshot+ref at 10ms boundary
 W->>W: obs+inference+codec ≤7.6ms
 W-->>RT: candidate; deadline tick+8ms
 S-->>RT: lease, expiry 30ms
 Note over RT,H: Worker 未完成不能拖慢 RT 5ms；RT 未完成由 HAL 15ms watchdog 保护
```

### 超期判据（建议）

- Worker：晚于其 `deadline_ns` 的结果**一律无效**，不以推理“刚返回”改写有效期。连续一次异常记 warning；连续两次关键推理错过或输出已超 manifest 允许 hold 窗→对应安全保护。具体次数必须按动作的稳定要求测试冻结。
- RT：任何一次 5 ms deadline miss 都记录 `RT_DEADLINE_MISS` 和真实最大时间；若产生不能按时发布的情况，不追赶已过期的旧 tick，遵循 HAL 看门狗/安全接口。不能依赖“超了三次才处理”来保证安全。
- Safety：Lease 不续发到期时 RT 停止正常输出；严重事件在下一 RT tick 检查，不等待一个完整 Lease 周期。
- HAL：若命令源永久无更新，由 HAL 独立看门狗进入保护；**超时阈值和保护模式需固件实测**。

## D8.4 内存与资源故障

### 表 D8-3：预分配容量与 OOM

| 对象 | 初始上界建议 | 分配时机 | 溢出/内存不足 |
|---|---|---|---|
| 关节数组 | `MAX_JOINTS=64`（实际 N 来自 RobotDescription） | 启动 | N>64 拒绝启动该版本 |
| Snapshot ring | 8 槽固定 Snapshot | 启动 | 记录丢帧，不阻塞 RT；关键状态失效保护 |
| Candidate ring | 每 Worker 4 槽，固定 N | 加载 | 只取最新有效，丢过期 |
| 每源速度最新缓存 | 最多 16 source | 启动 | 超过白名单拒绝注册 |
| Runner history | `max_history × tensor_elems`，按 manifest 上界 | 模型加载 | OOM→该 Runner 不开放 |
| Trace 黑匣子 | 64 MiB 默认 ring（仅示例） | 启动 | 满时按保留策略覆盖，故障时冻结窗口 |
| Action 请求队列 | 每来源 8，总 32 | 启动 | `RESOURCE_BUSY` |
| 事件持久化缓冲 | 256 条固定记录 | 启动 | 故障锁存仍不依赖落盘；统计丢失 |

`OOM killer` 杀掉 Worker/Gateway 时不能影响实时控制；杀掉 RT 则 HAL 负责超时保护，不能只靠 OS 进程重启。禁止 RT 在故障时额外分配诊断对象（常见故障放大点）。需对 GPU/NPU 显存/内存独立设配额，禁止推理引擎抢占 HAL/RT 的保底资源。

## D8.5 启动、关闭、故障过载顺序

```mermaid
sequenceDiagram
 autonumber
 participant H as HAL / 驱动
 participant EST as 状态估计/时统
 participant S as SafetyKernel
 participant R as mc_rt
 participant W as Worker
 participant G as Gateway
 participant T as Task / Nav
 H->>H: 先进入设备安全状态，自检/反馈有效
 EST->>EST: 时间/标定/估计质量检查
 S->>H: 读取独立设备健康
 S->>S: 默认 SAFE_HOLD，尚不发正常许可
 R->>H: 建立单写者身份和 IPC，看门狗握手
 W->>W: 资产/Schema/Golden/模型预热
 G->>R: 注册 ActionGraph、只允许已验证 Action
 T->>G: 等待 mc_ready 状态后才允许业务请求
 S-->>R: 首次授权正常 Lease（必要安全条件满足）
 Note over H,T: 关闭反序：先禁业务/速度→完成受控停车→撤许可→停Worker/Gateway→最后HAL安全停机
```

正式启动依赖为 **HAL→时统/估计→Safety/RT→Runner Worker/Registry→Task→Navigation**；HAL 就绪不等于允许运动。关闭时先拒绝新请求并停止速度、完成经验证的停车/安全落位，确认 HAL 已进入自主安全状态，再关闭 MC 与 HAL；**不能先杀 RT 再等待 Runner 优雅退出**。

### 表 D8-4：过载响应

| 过载 | 第一动作 | 持续/升级 | 不允许 |
|---|---|---|---|
| Gateway 请求洪峰 | 令牌桶限流，丢弃无效请求 | 拒绝新 Action | RPC 挤占 RT 核 |
| Worker CPU 过载 | 迟到候选丢弃；停止低优先级 Overlay | Primary 无有效候选→Guard 保护 | 无限排队或直接延长 TTL |
| RT 高抖动 | 记录超期，减少非关键 trace | HAL 超时保护 | 回头补发过时帧 |
| 日志盘满 | 降采样/轮转，冻结故障内存窗 | 诊断告警，不阻塞控制 | 同步 fsync 于 RT |
| 网络拥塞 | 保留最新速度，拒绝旧 seq | 断流减速与保护 | 跟随旧速度永久走 |
| 温度节流 | 限制高负载 Action，禁双推理 | 不能满足截止→安全态 | 靠平均算力保证安全 |
| GPU/NPU reset | Worker 标故障 | 切回已验证 CPU 资产需安全状态重新准入 | 运行中无确认自动换后端 |

## D8.6 ROS/DDS 与实时线程

ROS2/DDS executor 只能在 `mc_gateway` 的普通线程接收网络包、做鉴权、拷贝成已校验固定布局；其回调不调用 `IRunner::step()`、不获取 RT 状态锁、不写 HAL。DDS QoS：速度消息 `KEEP_LAST(1)`、短寿命与明确可靠性选择；Action/Event 采用可靠交付 + 幂等重试，状态 `KEEP_LAST(1)` 并有 50 Hz 心跳。**可靠 DDS 不代替 TTL，DDS liveliness 不代替 HAL 看门狗**。跨板网络断开时本地 Safety/RT/HAL 仍应可完成安全策略。

## D8.7 Q2/Q7 的深化裁决（六要素）

| 问题 | 决策 | 理由 | 替代方案 | 代价 | 切换条件 | 验证方法 |
|---|---|---|---|---|---|---|
| Q2 线程/实时 | HAL、RT、Safety 独立实时资源；Worker 另核且有截止；Gateway 非 RT | 防止推理阻塞/网络回调与电机发布互相影响 | 同进程独核多线程 | IPC/核与功耗成本 | 独立实时 MCU 承担控制+安全后重新设计，但保留同等证明 | 满载、热节流、IRQ、锁竞争、杀进程、HAL 看门狗 |
| Q7 安全 | PlatformSafety 负责策略、MC SafetyKernel 负责运动状态/Lease，OutputGuard 唯一正常出口，HAL/硬件独立 | 防止单点与失效扩散 | 只有 Guard 或只有安全线程 | 多级故障/恢复协议 | 硬件安全控制器承担某一层时可合并软件层，但不得减少有效防线 | 八类故障注入、RT/Worker/Safety 分别故障、急停电气验证 |

**Part 4 本部分完成度：100%（D7–D8 设计稿）；待补：经安全分析批准的保护动作、反馈和驱动超时、核心隔离/WCET 实测、认证适用性与完整故障覆盖率。**

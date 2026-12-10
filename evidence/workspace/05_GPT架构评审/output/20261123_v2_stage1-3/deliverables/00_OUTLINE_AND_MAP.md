# Collie MC V2：00_OUTLINE_AND_MAP

> **交付范围**：Stage 1，仅确定新书结构、概念归属、静态和运行时关系、模块边界、接口骨架及评审问题；**不包含模块正文，不改变现有设计决策**。  
> **状态**：【目录与定位方案，待作者确认】；日期：2026-11-23。  
> **统一主线**：上电 `INIT/UNKNOWN` → 请求 `quad_stand` → `quad_drive` 跟随 → `quad_stop` → 请求 `q2b` → `biped_balance` → `b2q` → 急停 → 人工复位。后面三个变形相关能力在缺少资产及物理证据时保持**禁止激活**；故事用于说明接口，不能代表真机已开放。  
> **写作边界**：本文件是规划稿；拟出版正文只使用“第N篇 / 第N章 / N.M节”。旧章节编号仅保留在文末附录 A。正文不讲版本拼接过程。

## 0. 输入读取与权威顺序

| 输入 | 读取情况 | 用于本阶段的事实与边界 |
|---|---|---|
| GitHub 仓库首页 README | 已打开、已读 | 原始输入与现有文件定位 |
| V1.3 架构合并全文 | 已打开、已读；3,031 行 | 现有模块、生命周期、接口与完整风险清单 |
| V1.3 评审意见 | 已打开、已读 | 50 Hz 口径、P0 未关闭、SIL 非 HIL |
| 50 Hz 决策记录（ADR-25） | 已打开、已读 | 50/200/1k 频率、ZOH、15/20 ms、25 ms |
| V2 重写任务书 | 已打开、已读 | 新书篇章、静态合同子树、模块模板、阶段范围 |
| V1.3 HAL 合同与 Schema Canon | 已额外打开、已读 | HAL 写权限/拒收/看门狗；消息字段与新鲜度的权威优先级 |

**权威顺序**：协议/Schema/HAL 合同（字段与设备行为）→ 已定架构边界（唯一写者、权限与 Epoch）→ 50 Hz 决策（调度口径）→ T1 对照事实 → 教学解释。`50 Hz` 是 V1.3 **设计基线**，`15/20 ms` 是预算目标，【未实测】；T1 的 `100 Hz` 是另一平台的事实，不作为 Collie 配置。

**保留的 P0 警示**：Worker 在 `step()` **之前**发布 `can_exit=READY` 时，RT 可能在 Runner 进入不可中断相位、输出故障或卡住后仍用旧 `READY` 切换。延长到 25 ms 的决策时效不是修复。编码时应把 READY 的生成和最近一次成功完成的 `step/phase/fault` 绑定，并做三类竞态注入；在证明之前，不开放相关切换或真实运动。

## 1. 现稿割裂的根因（8 项）

| # | 读者卡住的位置 | 根因 | V2 的处理方式 |
|---|---|---|---|
| 1 | 明白某个 Runner，却不知道谁叫它运行 | 先讲部件，缺少从任务到电机的一条线 | 第1篇先给同一个“站起来”请求的完整路径 |
| 2 | Manifest、ObsSpec、ActionSpec 像三个系统 | 静态包含关系被画成并列方框 | 合同子树明确：Manifest **拥有**子合同，Runner 是实例 |
| 3 | PolicyManager、Graph、Registry 和 Bundle 关系模糊 | 编排服务、索引数据、合法边、组合结果混为一谈 | 先给概念放置表，再给静态主图，分别标“读/查/产出” |
| 4 | Action、Runner、ActionExecution 都像“动作” | 定义、组合、运行实例、控制代数不是同一维度 | 在全貌章节用同一 `quad_stand` 显示四者差别 |
| 5 | 五个责任区和五个进程似乎是一回事 | 业务职责、进程、线程、CPU 核被放在同一张图 | 静态图、运行时图、部署矩阵分别回答不同问题 |
| 6 | Lease 一多就不知道谁批准谁 | 身份、资源租约、安全许可、设备写权混写 | 四把钥匙作为四个检查点，写清签发者/执行点/失效反应 |
| 7 | 50 Hz、200 Hz、1 kHz 似乎互相矛盾 | 模型更新、RT 发布、设备执行三个时钟未分开 | 一条 20 ms/5 ms 时间轴，明确 ZOH ≠ 200 Hz 推理 |
| 8 | 每章能讲清字段，但软件同事仍无法拆任务 | 上下游接口、失败语义、资产/测试散在各处 | 11 个模块章用统一模板；第3篇集中给唯一接口矩阵与合同 |

**写作判断**：不是再增加术语解释，而是固定四种关系：**谁拥有静态合同、谁在运行时调用谁、数据归谁、权限在哪里检查**。所有图、目录和接口表均围绕这四种关系组织。

## 2. 新书完整目录（正式正文采用全局章号）

> 选用**篇作为阅读阶段、章作为独立议题、节作为稳定定位单位**。章号从 0 开始全书连续，不在每篇重新从 1 计数。这比“同一个 2.1 既代表模块又代表章节”更便于接口引用、代码评审和后续修改。

### 第0篇 读前须知
**第0章 阅读约定与安全边界**
- **0.1** 这本书回答哪些问题、哪些问题不回答
- **0.2** 四类图的图例、箭头与失败分支怎么读
- **0.3** 【设计】【建议】【事实/实测】【待定】的证据等级
- **0.4** Collie 基线与 T1 对照、尚未关闭的 P0、上机边界

### 第1篇 全貌
**第1章 从“站起来”到电机：外部意图与完整故事**
- **1.1** 一个连续的机器人场景与禁用动作说明
- **1.2** Task、Nav、RC、平台 Safety 与 MC 的边界
- **1.3** 一次 `quad_stand` 请求的完整调用路径
- **1.4** 四条流：Action、Velocity、Feedback、Safety
- **1.5** 请求失败时，哪一层负责拦截与报告

**第2章 静态概念：能力、动作、合同、组合与实例**
- **2.1** Behavior、Action、ActionBundle、ActionExecution、Runner 的区别
- **2.2** PolicyManager、ActionGraph、Registry 的读写关系
- **2.3** RunnerManifest 的子合同与外部引用
- **2.4** RobotDescription 与 Release 为何是独立权威
- **2.5** ExecutionKind × BehaviorRole 如何唯一找到 Runner
- **2.6** 静态合同如何生成运行时实例

**第3章 运行时全貌、四把钥匙和单一出口**
- **3.1** Gateway、Worker、RT、Safety 与 HAL 的职责
- **3.2** 运行时总图与进程/线程/内存视图
- **3.3** 50 Hz Worker、200 Hz RT、设备 1 kHz 与 ZOH
- **3.4** Session、ControlLease、SafetyLease、HAL writer 四个门
- **3.5** ActionEpoch 原子交接与旧输出拒绝
- **3.6** `INIT/UNKNOWN`、降级和不依赖推理的保护链
- **3.7** 用十个问题核对是否已经理解总图
- **3.8** 一页总览：五个盒子与失败兜底

**第1篇十问的定位与验收**（只有回答清楚才能开始逐模块阅读）：

| 读者必须回答的问题 | 唯一讲解位置 | 验收时应能说出 |
|---|---|---|
| 有哪些运行时主体？ | 3.1、3.2 | 四个 MC 进程和独立 device_hal 的边界 |
| 一次“站起来”怎么抵达电机？ | 1.3、3.2 | 请求、准入、加载、候选、RT、HAL 的顺序与失败 |
| 哪些是静态合同、哪些是运行时对象？ | 2.1–2.4 | Manifest/Graph 是定义，Runner/ActionExecution 是执行实例 |
| 为什么只有 RT 能写 HAL？ | 3.1、3.5 | JointMux/OutputGuard 一处合成，HAL 设备侧再鉴权 |
| Manifest 和 ObsSpec/ActionSpec 什么关系？ | 2.3 | Manifest 拥有并锁定子合同，不是三个平级模块 |
| Action、Bundle、Execution、Runner 什么区别？ | 2.1、2.6 | 定义、组合、一次运行、运行计算单元四种不同身份 |
| 四把钥匙在哪里生效？ | 3.4 | Session、ControlLease、SafetyLease、HAL writer 的不同签发/检查点 |
| 50 Hz 与 200 Hz 怎么同时成立？ | 3.3 | Worker 每 20 ms 更新目标，RT 每 5 ms ZOH 并重检 Guard |
| ActionEpoch 解决什么问题？ | 3.5 | 新旧动作原子交接，旧 Epoch 候选和设备帧失效 |
| 出故障时谁兜底？ | 3.6、1.5 | Gateway 拒绝、Worker 输出无效、RT 保护、HAL watchdog、硬件急停 |

### 第2篇 核心模块

**共 11 个独立模块章；每章固定 10 节。** 不把 ObsSpec/ActionSpec 设为独立服务：它们属于 Manifest 静态子合同，在观测/动作执行章说明如何被消费。也不把模块章等同于进程：多个模块可以运行在同一个线程中。

**第4章 Gateway 与 PolicyManager**
- **4.1** 一句话职责
- **4.2** 你在总图中的位置：固定主图裁图与高亮
- **4.3** 边界：做什么 / 不做什么
- **4.4** 内部设计：请求受理、身份与租约检查、合法路径选择、切换准备；按“状态与数据 / 正常与异常流程 / 线程周期和内存”三段展开
- **4.5** 上游接口：接口矩阵 ID / 生产者 / 时效 / 校验 / 失败
- **4.6** 下游接口：接口矩阵 ID / 消费者 / 时效 / 校验 / 失败
- **4.7** 与 MC 框架的连接：RPC、SHM、配置、事件、所有权
- **4.8** 关键不变量和失败方式：安全或逻辑不变量、最坏动作
- **4.9** 配置、资产和测试：Release、Golden、SIL/HIL、验收证据
- **4.10** 常见误解：至少三条，回到贯穿场景

**第5章 ActionGraph 与 ActionBundle**
- **5.1** 一句话职责
- **5.2** 你在总图中的位置：固定主图裁图与高亮
- **5.3** 边界：做什么 / 不做什么
- **5.4** 内部设计：合法边、Primary/Overlay、owns_mask、组合冲突；按“状态与数据 / 正常与异常流程 / 线程周期和内存”三段展开
- **5.5** 上游接口：接口矩阵 ID / 生产者 / 时效 / 校验 / 失败
- **5.6** 下游接口：接口矩阵 ID / 消费者 / 时效 / 校验 / 失败
- **5.7** 与 MC 框架的连接：RPC、SHM、配置、事件、所有权
- **5.8** 关键不变量和失败方式：安全或逻辑不变量、最坏动作
- **5.9** 配置、资产和测试：Release、Golden、SIL/HIL、验收证据
- **5.10** 常见误解：至少三条，回到贯穿场景

**第6章 Registry、RunnerManifest 与 Loader**
- **6.1** 一句话职责
- **6.2** 你在总图中的位置：固定主图裁图与高亮
- **6.3** 边界：做什么 / 不做什么
- **6.4** 内部设计：静态合同子树、版本/哈希、资产加载、唯一工厂；按“状态与数据 / 正常与异常流程 / 线程周期和内存”三段展开
- **6.5** 上游接口：接口矩阵 ID / 生产者 / 时效 / 校验 / 失败
- **6.6** 下游接口：接口矩阵 ID / 消费者 / 时效 / 校验 / 失败
- **6.7** 与 MC 框架的连接：RPC、SHM、配置、事件、所有权
- **6.8** 关键不变量和失败方式：安全或逻辑不变量、最坏动作
- **6.9** 配置、资产和测试：Release、Golden、SIL/HIL、验收证据
- **6.10** 常见误解：至少三条，回到贯穿场景

**第7章 Worker 与 Runner Runtime**
- **7.1** 一句话职责
- **7.2** 你在总图中的位置：固定主图裁图与高亮
- **7.3** 边界：做什么 / 不做什么
- **7.4** 内部设计：Runner 生命周期、50 Hz tick、历史与候选、退出判据 P0；按“状态与数据 / 正常与异常流程 / 线程周期和内存”三段展开
- **7.5** 上游接口：接口矩阵 ID / 生产者 / 时效 / 校验 / 失败
- **7.6** 下游接口：接口矩阵 ID / 消费者 / 时效 / 校验 / 失败
- **7.7** 与 MC 框架的连接：RPC、SHM、配置、事件、所有权
- **7.8** 关键不变量和失败方式：安全或逻辑不变量、最坏动作
- **7.9** 配置、资产和测试：Release、Golden、SIL/HIL、验收证据
- **7.10** 常见误解：至少三条，回到贯穿场景

**第8章 ObservationBuilder、InferenceBackend 与 ActionCodec**
- **8.1** 一句话职责
- **8.2** 你在总图中的位置：固定主图裁图与高亮
- **8.3** 边界：做什么 / 不做什么
- **8.4** 内部设计：逐维观测、模型输入输出、方向与增益解码；按“状态与数据 / 正常与异常流程 / 线程周期和内存”三段展开
- **8.5** 上游接口：接口矩阵 ID / 生产者 / 时效 / 校验 / 失败
- **8.6** 下游接口：接口矩阵 ID / 消费者 / 时效 / 校验 / 失败
- **8.7** 与 MC 框架的连接：RPC、SHM、配置、事件、所有权
- **8.8** 关键不变量和失败方式：安全或逻辑不变量、最坏动作
- **8.9** 配置、资产和测试：Release、Golden、SIL/HIL、验收证据
- **8.10** 常见误解：至少三条，回到贯穿场景

**第9章 mc_rt、Snapshot 与 VelocityArbiter**
- **9.1** 一句话职责
- **9.2** 你在总图中的位置：固定主图裁图与高亮
- **9.3** 边界：做什么 / 不做什么
- **9.4** 内部设计：5 ms 实时循环、反馈快照、速度仲裁与时效；按“状态与数据 / 正常与异常流程 / 线程周期和内存”三段展开
- **9.5** 上游接口：接口矩阵 ID / 生产者 / 时效 / 校验 / 失败
- **9.6** 下游接口：接口矩阵 ID / 消费者 / 时效 / 校验 / 失败
- **9.7** 与 MC 框架的连接：RPC、SHM、配置、事件、所有权
- **9.8** 关键不变量和失败方式：安全或逻辑不变量、最坏动作
- **9.9** 配置、资产和测试：Release、Golden、SIL/HIL、验收证据
- **9.10** 常见误解：至少三条，回到贯穿场景

**第10章 SwitchCoordinator 与 ActionEpoch**
- **10.1** 一句话职责
- **10.2** 你在总图中的位置：固定主图裁图与高亮
- **10.3** 边界：做什么 / 不做什么
- **10.4** 内部设计：准备、退出判据、Epoch 交接、HAL 预备；按“状态与数据 / 正常与异常流程 / 线程周期和内存”三段展开
- **10.5** 上游接口：接口矩阵 ID / 生产者 / 时效 / 校验 / 失败
- **10.6** 下游接口：接口矩阵 ID / 消费者 / 时效 / 校验 / 失败
- **10.7** 与 MC 框架的连接：RPC、SHM、配置、事件、所有权
- **10.8** 关键不变量和失败方式：安全或逻辑不变量、最坏动作
- **10.9** 配置、资产和测试：Release、Golden、SIL/HIL、验收证据
- **10.10** 常见误解：至少三条，回到贯穿场景

**第11章 JointMux、OutputGuard 与 ModeTransition**
- **11.1** 一句话职责
- **11.2** 你在总图中的位置：固定主图裁图与高亮
- **11.3** 边界：做什么 / 不做什么
- **11.4** 内部设计：逐关节合成、保护检查、模式切换包络；按“状态与数据 / 正常与异常流程 / 线程周期和内存”三段展开
- **11.5** 上游接口：接口矩阵 ID / 生产者 / 时效 / 校验 / 失败
- **11.6** 下游接口：接口矩阵 ID / 消费者 / 时效 / 校验 / 失败
- **11.7** 与 MC 框架的连接：RPC、SHM、配置、事件、所有权
- **11.8** 关键不变量和失败方式：安全或逻辑不变量、最坏动作
- **11.9** 配置、资产和测试：Release、Golden、SIL/HIL、验收证据
- **11.10** 常见误解：至少三条，回到贯穿场景

**第12章 SafetyKernel 与 SafetyLease**
- **12.1** 一句话职责
- **12.2** 你在总图中的位置：固定主图裁图与高亮
- **12.3** 边界：做什么 / 不做什么
- **12.4** 内部设计：INIT/UNKNOWN、安全态、租约、故障锁存与恢复；按“状态与数据 / 正常与异常流程 / 线程周期和内存”三段展开
- **12.5** 上游接口：接口矩阵 ID / 生产者 / 时效 / 校验 / 失败
- **12.6** 下游接口：接口矩阵 ID / 消费者 / 时效 / 校验 / 失败
- **12.7** 与 MC 框架的连接：RPC、SHM、配置、事件、所有权
- **12.8** 关键不变量和失败方式：安全或逻辑不变量、最坏动作
- **12.9** 配置、资产和测试：Release、Golden、SIL/HIL、验收证据
- **12.10** 常见误解：至少三条，回到贯穿场景

**第13章 HAL 与 device_hal**
- **13.1** 一句话职责
- **13.2** 你在总图中的位置：固定主图裁图与高亮
- **13.3** 边界：做什么 / 不做什么
- **13.4** 内部设计：唯一 writer、设备命令、拒收/ACK、看门狗与驱动；按“状态与数据 / 正常与异常流程 / 线程周期和内存”三段展开
- **13.5** 上游接口：接口矩阵 ID / 生产者 / 时效 / 校验 / 失败
- **13.6** 下游接口：接口矩阵 ID / 消费者 / 时效 / 校验 / 失败
- **13.7** 与 MC 框架的连接：RPC、SHM、配置、事件、所有权
- **13.8** 关键不变量和失败方式：安全或逻辑不变量、最坏动作
- **13.9** 配置、资产和测试：Release、Golden、SIL/HIL、验收证据
- **13.10** 常见误解：至少三条，回到贯穿场景

**第14章 MotionStatus、Events、Blackbox 与 Replay**
- **14.1** 一句话职责
- **14.2** 你在总图中的位置：固定主图裁图与高亮
- **14.3** 边界：做什么 / 不做什么
- **14.4** 内部设计：状态快照、故障事件、记录、回放证据；按“状态与数据 / 正常与异常流程 / 线程周期和内存”三段展开
- **14.5** 上游接口：接口矩阵 ID / 生产者 / 时效 / 校验 / 失败
- **14.6** 下游接口：接口矩阵 ID / 消费者 / 时效 / 校验 / 失败
- **14.7** 与 MC 框架的连接：RPC、SHM、配置、事件、所有权
- **14.8** 关键不变量和失败方式：安全或逻辑不变量、最坏动作
- **14.9** 配置、资产和测试：Release、Golden、SIL/HIL、验收证据
- **14.10** 常见误解：至少三条，回到贯穿场景

### 第3篇 接口（先总表，后逐个合同）

**第15章 接口总矩阵和统一规则**
- **15.1** 接口总矩阵：接口 ID、生产者、消费者、传输、频率、校验、失败、权威源
- **15.2** 消息身份、seq、boot_id、epoch、时间戳、TTL 与绝对截止
- **15.3** 坐标系、SI 单位、关节 index 与控制模式
- **15.4** ACK、拒绝、幂等、背压及断链的统一语义

**第16章 外部运动与权限接口**
- **16.1** `ActionRequest / SetBehavior`：Task 到 Gateway
- **16.2** `BodyVelocityRef / SetVelocity`：Nav/RC 到 Gateway 和 RT
- **16.3** `Session / ControlLease`：身份、抢占、失联
- **16.4** `SafetyEvent / SetSafety`：只能收紧许可
- **16.5** `MotionStatus / MotionEvent`：对外完成与故障反馈

**第17章 Gateway 与 Worker 的准备、加载和编排接口**
- **17.1** Runner/Manifest/Release 注册与加载请求
- **17.2** 预热、Golden、可用状态及错误上报
- **17.3** 准备事务、ActionGraph 边校验、Bundle 版本
- **17.4** 配置、文件哈希、Runner 工厂及 HAL 能力查询

**第18章 Worker 与 RT 的每拍接口**
- **18.1** `RobotStateSnapshot` 与 `MotionReference` 的读写
- **18.2** `Candidate / JointTargetArray` 的身份与时效
- **18.3** `SealedExitDecision` 的 P0 警示与非阻塞读取
- **18.4** 实时切换准备、已验证首候选和原子提交

**第19章 RT 与 HAL 的设备合同接口**
- **19.1** HAL writer 的所有权申请、撤销及恢复
- **19.2** `PREPARE_EPOCH` / `PREPARE_MODE` 与异步确认
- **19.3** `HalCommand`、`HalStatus`、序号、CRC 与拒收
- **19.4** 反馈、设备保护、看门狗和总线失联

**第20章 Motion Safety 与设备保护接口**
- **20.1** SafetyKernel 到 RT 的 `SafetyLease`
- **20.2** Safety/RT/HAL 的故障、保护与撤权事件
- **20.3** 物理急停、`INIT/UNKNOWN`、复位授权边界
- **20.4** 安全独立性及不可用路径的判定

**第21章 状态、可观测、资产与回放接口**
- **21.1** 运行状态与事件的追踪 ID
- **21.2** Blackbox 每拍记录的字段、容量和故障窗口
- **21.3** Golden 与 Replay 的输入、输出和差异判据
- **21.4** 发布包、Schema/签名/资产兼容与回滚事件

### 第4篇 横切设计与工程实施
**第22章 时钟、调度和资源预算**
- **22.1** 20 ms 策略周期与 5 ms RT 周期
- **22.2** ZOH、候选首接收截止、25 ms 有效窗口
- **22.3** 线程/核/IRQ、Safety 调度、WCET 与压力测试
- **22.4** 跨板时钟、预分配内存、过载与退化

**第23章 生命周期、切换与功能安全边界**
- **23.1** ActionExecution、Runner、Bundle 的生命周期
- **23.2** Q2B/B2Q 的 phase、守卫、阻断与退路
- **23.3** `can_exit` 竞态的修复条件与故障注入验收
- **23.4** 启动、急停、掉电、故障复位、恢复的状态机
- **23.5** 工程保护、硬件验证与认证边界

**第24章 资产、可回放性与测试准入**
- **24.1** 四级配置与唯一 Schema 源
- **24.2** 完整 Action 包和 Release 的加载顺序
- **24.3** Golden、Blackbox、Replay 与 128 MiB 预算
- **24.4** Unit、SIL、HIL、真机开放边的证据分级
- **24.5** CI、语义校验、网络安全及供应链

**第25章 设计决策、风险与实施计划**
- **25.1** 架构决策记录及替代方案
- **25.2** 未决事项、风险与责任签收
- **25.3** 阶段开发、迁移与切写限制
- **25.4** 旧部署影子双跑、Release 回滚与验收门槛
- **25.5** 非软件评审者的检查表与上机阻断

### 附录（不参与正文章号）
- **附录 A**：旧版编号到新章节的索引（本规划稿末尾已有草案）
- **附录 B**：HAL 合同与设备能力签收表
- **附录 C**：Schema Canon、Manifest、逐维规格和发布清单
- **附录 D**：术语、证据等级与原始事实来源
- **附录 E**：接口字段索引、测试用例与验收证据

**模块章模板冻结规则**：第4至第14章一律使用 `N.1–N.10` 十节。`N.4` 内部设计必须包含“状态与数据 / 正常与失败路径 / 线程周期与内存”；`N.5/N.6` 只引用接口 ID，不在多个模块章复刻协议字段的第二套定义。全书接口字段只有第3篇和权威 Schema/HAL 合同定义。

## 3. 概念放置方案：六个“问题域”，不是六段串联代码

**我建议采用两个正交视角：**① *静态定义面*（意图 → 编排 → 合同），解释“允许做什么、用什么配置”；② *运行执行面*（实例 → 数据 → RT → HAL），解释“当前每拍真的做了什么”。横向另设*权限/验证边带*，不是一个控制层。六类标签仅用于定位，**不得画成 L0→L1→…→L5 的串行执行链**。

| 标签 | 问题域 | 一句话判断 | 阅读时观察什么 |
|---|---|---|---|
| C0 | 意图与产品能力 | 用户想做什么、谁提出？ | Task/Nav/RC 的请求与 Behavior |
| C1 | 编排与控制资源 | 谁选择合法动作、组合与操作者？ | PolicyManager、Graph、Registry、Bundle、ControlLease |
| C2 | 静态合同与发布 | 动作执行需要哪些被签发的定义？ | Action、Manifest 子树、RobotDescription、Release |
| R0 | 运行执行主体 | 哪个组件每拍读写、计算、保护？ | Worker、RT、SafetyKernel、HAL 等 |
| R1 | 运行数据与状态 | 这次执行的身份、输入与结果是什么？ | ActionExecution、Epoch、Candidate、HalCommand、MotionStatus |
| X | 横切权限与证据 | 谁能动，出了事怎么证明？ | 四钥匙检查点、Golden/Blackbox/Replay |

### 3.1 概念放置表（唯一归属，允许跨域引用）

| 概念 | 归属 | 类型与主拥有者 | 关键关系 | 为什么不放在其他域 |
|---|---|---|---|---|

| `Task` | C0 | 外部任务源；平台 | 提交行为请求 | 不在 MC 推理/设备链内 |
| `Nav` | C0 | 外部速度源；导航服务 | 发送 BodyVelocityRef | 不拥有 JointTarget |
| `RC` | C0 | 外部授权遥控源 | 发送速度/停止输入 | 输入优先级不等于设备写权 |
| `Behavior` | C0 | 产品能力定义；任务域 | 映射到可用 Action | 不是模型/运行实例 |
| `PolicyManager` | C1 | 编排服务；mc_gateway | 读 Graph、查 Registry、验 ControlLease、产出 Bundle/切换事务 | 不是 Runner 或静态 Manifest |
| `ActionGraph` | C1 | 合法转移图；Gateway 只读 | 节点引用 Action ID；边供 PolicyManager 选路 | 不是安全状态机，也不拥有 Action |
| `ActionBundle` | C1 | 已解析组合；PolicyManager | Primary + 可选 Overlay slot + owns_mask | 不是执行阶段，也不是 Manifest |
| `Registry` | C1 | 注册表；Gateway，Worker 只读镜像 | 索引 Action/Manifest/Factory/Release | 不是运行中的 Runner |
| `ControlLease` | C1/X | 资源独占许可；Gateway 授予，RT 强制检查 | 绑定 Session、source、scope、TTL | 不是 SafetyLease，不授权物理安全 |
| `Action` | C2 | 可执行静态定义；ActionRegistry | 由 Manifest 实现，被 Graph/Bundle 引用 | 不是 ActionExecution 或 Runner |
| `RunnerManifest` | C2 | 静态合同容器；签名资产包 | 拥有 RunnerSpec、ObsSpec、ActionSpec、AssetRef、GoldenRef、Ownership、Lifecycle | 不是模型文件、不是运行对象 |
| `RunnerSpec` | C2（Manifest 内） | 子合同；Manifest | kind/role/class/backend/ABI/period/budget | 不是独立服务或平级 Manifest |
| `ObsSpec` | C2（Manifest 内） | 子合同；Manifest 按 path+SHA 拥有 | ObsBuilder 按逐维规则读取 | 不是 ObsBuilder/独立进程 |
| `ActionSpec` | C2（Manifest 内） | 子合同；Manifest 按 path+SHA 拥有 | ActionCodec 按逐维规则读取 | 不是 ActionCodec/独立进程 |
| `AssetRef` | C2（Manifest 内） | 子合同；Manifest | 引用模型、轨迹或 BUILTIN 资产 | 不是运行时模型会话 |
| `GoldenRef` | C2（Manifest 内） | 子合同；Manifest | 锁定 Golden 资产路径和哈希 | 不是运行时黑匣子 |
| `Ownership` | C2（Manifest 内） | 逐关节所有权声明；Manifest | Bundle 组合预检，RT 按 Epoch 施行 | 不是第二写者 |
| `Lifecycle` | C2（Manifest 内） | 进入/退出/完成/失败合同；Manifest | 约束 Runner 生命周期与 phase | 不是 Worker 线程本身 |
| `RobotDescription` | C2（外部权威） | 本体事实与标定；本体/HAL | Manifest 通过拓扑/校准哈希引用 | 不能属于单个 Manifest 子树 |
| `Release` | C2（外部权威） | 签名发布包；发布系统 | 签发 Manifest/规格/资产哈希 | 不是 Runner 内部状态 |
| `Gateway` | R0 | MC 非实时进程；mc_gateway | 承载 API、PolicyManager、Registry | 不能写正常关节 |
| `Worker` | R0 | MC 计算进程；mc_runner_worker | 持有 Runner 实例，50 Hz 算候选 | 不能拥有 RT/HAL 写权限 |
| `Runner` | R0 | 运行时实例；Worker | 由 Manifest 装载/enter；每拍 step | 不是静态合同 |
| `ObsBuilder` | R0 | Worker 的模块 | 读取 Snapshot/ObsSpec，构造 tensor | 不定义训练端规格 |
| `InferenceBackend` | R0 | Worker 的模块 | 运行 ONNX/经典后端计算 | 不能提交 ActionEpoch |
| `ActionCodec` | R0 | Worker 的模块 | 按 ActionSpec 解码候选目标 | 不是最终设备保护 |
| `Snapshot` | R0/R1 | 快照生成模块与不可变快照；mc_rt | 对齐反馈，写 RobotStateSnapshot | 不是原始传感器/Worker 共享可写历史 |
| `VelocityArbiter` | R0 | mc_rt 模块 | 检查来源/TTL/权限，生成 MotionReference | 不是导航算法 |
| `SwitchCoordinator` | R0 | mc_rt 模块 | 验证退出判据与准备事务，原子交接 Epoch | 不能阻塞等待 Worker |
| `JointMux` | R0 | mc_rt 模块 | 按 owns_mask 唯一合成所有关节 | 不做模型推理 |
| `OutputGuard` | R0 | mc_rt 模块 | 每 5 ms 校验安全/时效/限幅 | 不是 HAL 固件保护 |
| `SafetyKernel` | R0 | mc_safety 模块 | 独立监控、签发 SafetyLease、锁存故障 | 不是普通关节写者 |
| `HAL / device_hal` | R0 | 设备服务与驱动合同；device_hal | 鉴权/拒收/下发/反馈/本地 watchdog | 不是 Runner，且硬件能力未验证 |
| `Candidate` | R1 | Worker 输出值；Worker 产生、RT 消费 | 带 epoch/tick/snapshot/deadline/mask | 不是设备 HalCommand |
| `HalCommand` | R1 | 设备发令消息；mc_rt 产生 | 唯一正常 writer 向 HAL 提交 | 不是原始 RunnerOutput |
| `MotionStatus` | R1 | 执行状态快照；Gateway 组装/对外发布 | 融合 RT/Epoch/Lease/HAL/phase | 不是独立安全许可 |
| `ActionEpoch` | R1 | 当前控制代数；mc_rt 权威 | 切换成功后旧代数无效 | 不是 Manifest 版本号 |
| `ActionExecution` | R1 | 单次执行身份；Gateway 跟踪，RT 保存活动代数 | 关联 request/execution/phase/epoch | 不是静态 Action |
| `Session` | X | 身份会话；Gateway 签发/检查 | 请求身份与来源关联 | 不能替代 ControlLease |
| `SafetyLease` | X | 短时安全许可；mc_safety 签发/RT 校验 | 随安全状态收紧/失租保护 | 不是操作者资源锁 |
| `HAL writer` | X | 设备写权限；HAL/OS 签发 | 只给 mc_rt 正常写者，支持撤权 | 不能仅靠 writer_id 字段假设拥有权限 |
| `Golden` | X | 验收向量资产；Release/测试管理 | GoldenRef 通过哈希引用，测试载入/回放 | 不是在线控制输入 |
| `Blackbox` | X | 故障前后记录；RT ring + 非实时归档 | 记录 Snapshot/候选/Guard/ACK | 不是同步日志/输出通道 |
| `Replay` | X | 离线回放工具 | 重算输入、Codec/Mux/Guard/时序 | 不在 5 ms RT 热路径 |

**归属的两个细节**：`ControlLease` 的裁决权在编排侧，但 RT 也必须核验它是否有效；所以主归属 C1，权限检查同时属于 X。`Snapshot` 一方面指“RT 生成快照的逻辑模块”，另一方面指快照数据；正文会分别称 `SnapshotBuilder`（执行模块）与 `RobotStateSnapshot`（数据合同），不创建第二份 Schema。`ActionExecution` 的任务生命周期由 Gateway 追踪，当前生效的 `ActionEpoch` 和所有权以 RT 为准，不允许 Gateway 直接写 RT 活动状态。

### 3.2 静态概念主图：能力、编排、合同（Panel A，12 个主节点）

```mermaid
flowchart LR
  subgraph C0["C0 意图与产品能力"]
    SRC["Task / Nav / RC"]
    BEH["Behavior"]
  end
  subgraph C1["C1 编排与资源"]
    PM["PolicyManager"]
    AG["ActionGraph"]
    REG["Registry"]
    BUN["ActionBundle"]
    CL["ControlLease"]
  end
  subgraph C2["C2 静态合同与发布"]
    A["Action"]
    M["RunnerManifest"]
    RD["RobotDescription"]
    REL["Release"]
  end
  R["Runner 实例（Worker）"]
  SRC -->|提出意图| BEH
  BEH -->|请求映射| PM
  PM -->|读合法边| AG
  PM -->|查注册项| REG
  PM -->|校验资源| CL
  PM -->|形成组合| BUN
  AG -.->|节点引用 ID| A
  BUN -.->|primary/overlay 引用| A
  REG -.->|索引| M
  A -.->|由其实现| M
  M -.->|外部拓扑引用| RD
  REL -.->|签发其哈希| M
  M -.->|装载时实例化| R
```

**读图三句话**：横向是“意图定义→编排决策→静态合同→运行实例”，不是 CPU 上的执行顺序。纵向同一框里是同一类问题，不表示每个方框有单独进程。发生引用不匹配时，Gateway/Loader 拒绝准备 Action，不能通过模糊选择或默认模型继续。

**图例**：`-->` 表示服务使用或编排关系，`-.->` 表示静态引用/签发/实例化；“拥有”由下一张子树中的 `*--` 组合表示；Golden/Blackbox/Replay 不进入这张控制关系图。

### 3.3 RunnerManifest 子树：必须保留组合与引用的区别（Panel B）

```mermaid
classDiagram
  class RunnerManifest {
    +manifest_id
    +version
    +action_id
    +release_status
  }
  class RunnerSpec {
    +execution_kind
    +behavior_role
    +class_id
    +backend_id
    +period_ms: 20
    +worker_budget_ms: 15
  }
  class ObsSpec
  class ActionSpec
  class AssetRef
  class GoldenRef
  class Ownership
  class Lifecycle
  class RobotDescription
  class Release
  class Runner
  RunnerManifest "1" *-- "1" RunnerSpec : contains
  RunnerManifest "1" *-- "1" ObsSpec : owns by path + SHA
  RunnerManifest "1" *-- "1" ActionSpec : owns by path + SHA
  RunnerManifest "1" *-- "1" AssetRef : contains
  RunnerManifest "1" *-- "1" GoldenRef : contains
  RunnerManifest "1" *-- "1" Ownership : contains
  RunnerManifest "1" *-- "1" Lifecycle : contains
  RunnerManifest ..> RobotDescription : references topology/calibration
  Release ..> RunnerManifest : signs content
  RunnerManifest ..> Runner : instantiates at load/enter
```

**关键判据**：`ObsSpec`、`ActionSpec` 即使在物理目录里是 CSV 文件，仍是 Manifest **拥有的子合同**（用 path+SHA 锁定版本），不能当成 Manifest 的同级服务；`RobotDescription` 是本体事实，`Release` 是发布签发，二者在 Manifest 外；`Runner` 只在 Worker 运行时存在。**八个常见 Runner 类名**是工厂实现集合，不代表八个独立的静态合同类型，`ExecutionKind × BehaviorRole` 通过 `RunnerSpec` 选择唯一工厂。

### 3.4 四把钥匙：独立的检查点，不组成“权限层”

```mermaid
flowchart LR
  S["Session：身份"] -->|Gateway 验身份| G["Gateway / PolicyManager"]
  C["ControlLease：运动资源"] -->|Gateway 裁决 + RT 复核| G
  G -->|受理并准备| RT["mc_rt 唯一出口"]
  SL["SafetyLease：安全许可"] -->|每 5 ms 校验| RT
  RT -->|HalCommand| HAL["device_hal"]
  WL["HAL writer：设备写权"] -->|HAL 设备侧鉴权| HAL
  HAL -->|有效且硬件许可才执行| DEV["电机/轮"]
```

**读图**：四把钥匙分别由会话/资源仲裁/安全监护/设备侧签发；RT 不因上游已经验过而跳过 Lease，HAL 不因 RT 自称 `writer_id` 而允许写设备。任意钥匙缺失或过期，都不能解释成“可以继续上一次动作”。这张图只表达准入与检查，**不是**新增进程层级。物理急停直接作用硬件保护链，不需四钥匙成立。

### 3.5 覆盖检查（全部必需概念逐项核对）

- **意图（4/4）**：☑ `Task`、☑ `Nav`、☑ `RC`、☑ `Behavior`。
- **编排（5/5）**：☑ `PolicyManager`、☑ `ActionGraph`、☑ `ActionBundle`、☑ `Registry`、☑ `ControlLease`。
- **合同（11/11）**：☑ `Action`、☑ `RunnerManifest`、☑ `RunnerSpec`、☑ `ObsSpec`、☑ `ActionSpec`、☑ `AssetRef`、☑ `GoldenRef`、☑ `Ownership`、☑ `Lifecycle`、☑ `RobotDescription`、☑ `Release`。
- **运行时（12/12）**：☑ `Worker`、☑ `Runner`、☑ `ObsBuilder`、☑ `InferenceBackend`、☑ `ActionCodec`、☑ `Snapshot`、☑ `VelocityArbiter`、☑ `SwitchCoordinator`、☑ `JointMux`、☑ `OutputGuard`、☑ `SafetyKernel`、☑ `HAL / device_hal`。
- **数据/状态（5/5）**：☑ `Candidate`、☑ `HalCommand`、☑ `MotionStatus`、☑ `ActionEpoch`、☑ `ActionExecution`。
- **横切（6/6）**：☑ `Session`、☑ `SafetyLease`、☑ `HAL writer`、☑ `Golden`、☑ `Blackbox`、☑ `Replay`。

**额外检查**：☑ `Gateway`、☑ `mc_rt`、☑ `mc_safety` 作为部署主体在模块矩阵中出现；☑ Manifest 子树七类子合同全部组合；☑ `RobotDescription/Release` 为外部引用；☑ `ActionGraph` 不含安全态节点；☑ `ActionBundle` 不是执行阶段；☑ `ActionEpoch` 不是 Manifest 字段；☑ `Golden/Blackbox/Replay` 不进入 RT 控制管道；☑ `SafetyLease/HAL writer` 不是普通动作优先级。

## 4. 运行时管道图（与静态合同图分开）

```mermaid
flowchart LR
  EXT["Task / Nav / RC"] -->|Action 事件 / 速度引用| G["mc_gateway\nPolicyManager"]
  G -->|准备与 enter；事件 IPC| W["mc_runner_worker\n50 Hz / 20 ms"]
  W -->|Candidate + ExitDecision\n≤15 ms 首接收截止| R["mc_rt\n200 Hz / 5 ms"]
  G -->|Switch/Lease 只读准备态| R
  R -->|HalCommand 200 Hz\n唯一正常写者| H["device_hal\n目标 1 kHz"]
  H -->|驱动执行| D["电机 / 轮 / 传感器"]
  D -->|关节/IMU/接触反馈| H
  H -->|反馈与 HalStatus| R
  R -->|Snapshot + MotionReference\nWorker 取样 50 Hz| W
  S["mc_safety\n100 Hz + 异步故障"] -->|SafetyLease 30 ms；撤权| R
  S -.->|保护事件，非正常关节命令| H
  R -->|状态/事件/黑匣子 ring| G
```

**读图三句话**：从左向右是业务请求、非实时计算、实时关节出口、设备执行；从右向左是物理反馈。纵向的 Safety **独立监护**正常链，不要求先完成推理才能撤销许可。失败时 Gateway 可以拒绝业务，Worker 可以丢弃迟到候选，RT 可以拒绝旧 Epoch/过期数据，HAL 独立拒收并按设备合同保护。

**关于执行链与数据链**：`ActionBundle`/Graph/Manifest 属于 **控制面配置与准备**，不在每 5 ms 的发令热路径上；Worker 每 20 ms 使用 Manifest 子合同构造观测、运行 Runner/Inference、ActionCodec；RT 每 5 ms 做 Snapshot/VelocityArbiter/SwitchCoordinator/JointMux/OutputGuard，然后唯一写 HAL。Blackbox 是旁路观测，不改变实时输出决策。

### 4.1 20 ms 和 5 ms 的同一时间轴（仅示意，非实测）

| 时间 | Worker（50 Hz） | RT（200 Hz） | HAL/设备（1 kHz 目标） |
|---|---|---|---|
| `t=0 ms` | 读取新 Snapshot，开始一次 `step()` | 独立执行快照/Guard/发布当前有效目标 | 按设备自身节拍执行已接受的命令 |
| `t=5,10 ms` | 正在计算；RT **不等待** | 若前一候选仍有效则 ZOH；否则保护 | 不依赖推理结果返回 |
| `t≈15 ms` | 最迟在当前策略拍的 **15 ms 首消费截止**前给出有效候选【设计预算】 | 若年龄、Epoch、Lease、Guard 合格则可接受新候选 | 每条 HalCommand 均独立校验 |
| `t=20,25,30 ms` | 下一次策略拍；历史按 20 ms 更新 | 通常保持上一有效目标；**每 5 ms 重新验证** | 设备侧持续执行与监控 |
| `t≈35 ms` | 下一候选最迟截止【预算】 | 接受新候选或按过期规则保护 | 继续独立看门狗 |

**关键区分**：`tick + 15 ms` 是候选首次提交的计算截止；`25 ms` 是经过批准、已经生效候选的最大保持年龄与退出决策有效性上界，**两者不是同一个时效**。名义上一个 20 ms 策略目标对应四个 5 ms RT 拍；这叫 ZOH，不是线性插值，也不是模型 200 Hz 运行。实际上接收相位和调度抖动会影响具体四拍位置，因此必须按 deadline、age 和有效标志判断，而不是固定“无条件重发四次”。

`can_exit` **仍为 P0**：读取已封存 `READY` 不等于它已经和最新成功 `step()` 结果建立一致性。切换提交路径暂以“受控禁用/软件测试”为门槛，不能把 25 ms 作为安全证明。

### 4.2 Running Example 的 13 个接口节点（仅定位，不写实现）

| # | 发生什么 | 责任位置 | 失败由谁拦 |
|---|---|---|---|
| 1 | Task 提出 `quad_stand` | 外部意图 | Task/Gateway 拒无效请求 |
| 2 | Gateway 验 Session/ControlLease | `mc_gateway` | Gateway 拒无权源 |
| 3 | PolicyManager 查 ActionGraph | Gateway 内编排 | 非法边拒绝 |
| 4 | Registry 找 Action/Manifest/Release | Gateway+Loader | 未签发或不兼容拒绝 |
| 5 | 组合 Primary/Overlay 的 Bundle | Gateway 内编排 | mask 冲突拒绝 |
| 6 | Worker load/enter Runner | Worker | 载入、Golden/预热不通过则不激活 |
| 7 | RT 获取 Snapshot/有效速度参考 | `mc_rt` | 反馈/时间基无效进入保护 |
| 8 | Worker 依据 ObsSpec 构造 tensor | Worker | 缺必要维度拒候选 |
| 9 | Runner/Backend 执行，Codec 按 ActionSpec 解码 | Worker | 超期/NaN 不产生有效候选 |
| 10 | Worker 发 Candidate 与封存退出决策 | Worker→RT | RT 校验身份、时效；退出决策 P0 警告 |
| 11 | RT 校验准备事务并切换 ActionEpoch | SwitchCoordinator | 不满足准入不提交，严重故障保护 |
| 12 | JointMux/OutputGuard 合成并检查 | `mc_rt` | 冲突/超限/Lease 失效拒绝正常发令 |
| 13 | RT 写 HalCommand，HAL 校验并执行 | `mc_rt`→HAL | HAL 拒收/看门狗/物理急停 |

**场景位置**：上电 `INIT/UNKNOWN` 时，第 2/7/11/12 步没有运动准入，禁止用未确认姿态进入保持；四轮跟随时 Nav 通过独立速度流改变参考；变形先走 Graph 的 `quad_stop` 边，Q2B/B2Q/Balance 在证据不足时为禁用资产；途中急停绕开 ActionGraph，直接由安全/硬件链保护。

## 5. 模块归属矩阵（逻辑模块 ≠ 进程 ≠ 线程）

| 模块 | 进程 / 线程 | 拥有的可写状态或只读配置 | 输入→输出 | 明确不负责 |
|---|---|---|---|---|
| MotionApiAdapter | `mc_gateway.rpc`，事件/非实时 | 请求幂等缓存、鉴权结果；不拥有动作状态 | RPC/DDS→已验证领域请求 | 不运行模型、不写 RT 活动 Epoch |
| PolicyManager | `mc_gateway.orchestrator`，事件/非实时 | ActionExecution 业务阶段、准备事务、仲裁队列 | 请求/Graph/Lease→Bundle/prepare | 不调用 HAL，不同步等待 RT 控制拍 |
| ActionGraph / Registry | `mc_gateway` 只读已签发数据；Loader 可读副本 | Action/边/Factory 索引、Release 标识 | manifest/graph→查找结果 | 不是单独进程，不生成控制候选 |
| ControlLeaseArbiter | `mc_gateway`，事件/非实时 | owner/scope/seq/expiry、撤权事务 | 来源会话/抢占→租约镜像 | 不取代 SafetyLease，不能批准物理保护解除 |
| RunnerLoader | `mc_runner_worker.loader`，非实时 | 模型会话/内存预分配、验收缓存 | Manifest/asset/Golden→可运行实例 | 不在 RT 线程加载文件，不批准未签发资产 |
| RunnerRuntime | `mc_runner_worker.step`，**50 Hz / 20 ms** | Runner 内部状态、phase、历史、hidden/filter | StepInput→RunnerOutput/ExitDecision | 不决定 HAL 发令生效 |
| ObservationBuilder | 同 Worker step | 由 Manifest 驱动的本实例 tensor/history buffer | Snapshot/ObsSpec→命名 tensor | 不自定 ObsSpec、不过载新默认值 |
| InferenceBackend | 同 Worker step | session、backend 私有 buffer | tensor→raw output | 不控制实时总线 |
| ActionCodec | 同 Worker step | 只读 ActionSpec、本拍候选编码槽 | raw output→Candidate | 不执行 HAL 设备方向重复变换 |
| SnapshotBuilder | `mc_rt.control_publish`，**200 Hz / 5 ms** | Snapshot 固定 ring、有效位、seq/时间 | HAL feedback→RobotStateSnapshot | 不做推理；不能用期望值假装传感器 |
| VelocityArbiter | 同 RT 线程 | 每源最新 seq/TTL、有效参考 | BodyVelocityRef→MotionReference | 不规划路径，不判断产品目标 |
| SwitchCoordinator | 同 RT 线程 | 唯一 active ActionEpoch、当前所有权、提交阶段 | 已准备 Bundle/封存判据→原子切换 | 不等待 Worker `can_exit()` 或 HAL ACK |
| JointMux | 同 RT 线程 | 当前 Epoch 允许的关节合成槽 | primary/overlay Candidate→JointTargetArray | 不允许覆盖式双写 |
| ModeTransitionEngine | 同 RT 线程 | mode plan 执行阶段与已确认模式 | mode plan/HAL ACK→受控模式目标 | 不猜未知 HAL 模式，不绕 Guard |
| OutputGuard | 同 RT 线程 | 界限检查状态、最近有效输出年龄 | 合成目标/Lease/反馈→允许或保护 | 不是硬件急停，也不代替驱动器保护 |
| MotionSafetyKernel | `mc_safety.monitor`，**100 Hz**，独立安全核【建议】 | SafetyState、安全 epoch、SafetyLease、故障锁存 | 反馈/事件→许可或撤销 | 不是第二个正常关节写者 |
| HalContractServer | `device_hal.bus_loop`，**1 kHz 目标【待验证】** | writer token/active_epoch/seq/模式/驱动看门狗 | HalCommand→设备/ACK、反馈 | 不做任务编排或模型推理 |
| Status/EventPublisher | `mc_gateway.status`，**50 Hz**及事件 | 最近完整状态、事件 seq | RT/Safety/HAL→MotionStatus/Event | 状态上报不能代替设备保护 |
| BlackboxRecorder | RT 只写预分配 ring；Gateway/logger 非实时归档 | 事件窗口、record_count、丢记录计数 | 每拍记录→`.mcbx` | 不同步写磁盘、不阻塞 RT |
| Replay/GoldenVerifier | 离线 `tools/test` | 输入样例、对比结果及证据签名 | 记录/Golden→差异报告 | 不参与在线控制 |
| Task/Nav/RC | 外部平台进程 | 意图/路径/遥控输入 | 意图/速度→MC Gateway | 不拥有 MC 内部线程、不能写 HAL |

**读表方法**：先看“进程/线程”确定故障隔离，再看“拥有状态”确定竞态责任，最后看“不负责”检验边界。`mc_rt` 下列多个逻辑模块**共用同一个 5 ms 实时线程**，不是每个方框独占 CPU 核；`HAL` 是独立设备合同/进程，**不计入四个 MC 进程**。CPU 核绑定、真实 IPC 布局与 WCET 需目标平台验证。

## 6. 接口总矩阵骨架（第3篇统一展开，不在模块章重复定义）

> **字段源优先级**：生成型 IDL（`proto`）和 `schemas` → `HAL_CONTRACT` / `SCHEMA_CANON` → 文档解释。下表写关键身份、单位和时效以便定位；`【待定义】` 表示现有资料未给出可直接编译的跨进程 IDL，不把建议名称冒充已实现接口。

| ID | 接口 / 数据 | 生产者 → 消费者 | 传输 | 频率 / 时效【设计基线】 | 核心校验 / 失败动作 | 主要权威 / 拟写章节 |
|---|---|---|---|---|---|---|
| I01 | `ActionRequest / SetBehavior` | Task→Gateway | RPC | 事件；`timeout_ms` 相对截止 | Session、ACL、Lease、幂等；拒绝/排队 | proto/Schema；16.1 |
| I02 | `BodyVelocityRef`（Nav） | Nav→Gateway→RT | DDS→定长 IPC | 来源约 10–50 Hz；独立 `ttl_ms` | source/seq/frame/TTL，失联制动 | proto；16.2 |
| I03 | `BodyVelocityRef`（RC） | RC→Gateway→RT | DDS/受权桥接 | 源约 50 Hz；短 TTL | 新 seq/资源独占，过期制动 | proto；16.2 |
| I04 | `Session` 授权 | 平台/SessionMgr→Gateway | 受信 RPC | 建立/续期/撤销事件 | 身份过期拒新动作 | 身份/ACL 策略；16.3 |
| I05 | `ControlLease` 申请/撤销 | Gateway Arbiter→Gateway/RT | RPC + 只读镜像 | 事件/TTL，续租门槛待压测 | 同 scope 只能一 owner；失租禁正常输入 | proto + lease 合同；16.3 |
| I06 | `SafetyEvent / SetSafety` | 平台 Safety→MC Safety/Gateway | 受信事件 IPC | 异步故障 | 只能收紧安全权限；故障锁存 | proto/安全策略；16.4 |
| I07 | `PrepareAction / LoadRunner` | Gateway→Worker Loader | 有界 IPC【待定义】 | 事件；不占 RT | Manifest/Asset/拓扑 SHA，失败不激活 | Manifest/schema；17.1 |
| I08 | `PrepareResult / RunnerReady` | Worker Loader→Gateway | 有界 IPC【待定义】 | 事件；准备期限 | 预热/Golden/错误，失败标 BROKEN | Loader 合同；17.2 |
| I09 | `PreparedSwitch/Bundle` | Gateway→RT | 预分配控制邮箱【待定义】 | 事件；绝对 `deadline_ns` | Graph 边、owns_mask、首候选准备；失败不提交 | switch IPC；17.3/18.4 |
| I10 | `RobotStateSnapshot` | RT→Worker | 只读 ring/SHM | RT 200 Hz 更新；Worker 50 Hz 取样 | boot/seq/各传感器年龄，无效不推理 | Snapshot ABI + Schema Canon；18.1 |
| I11 | `MotionReference` | RT Arbiter→Worker | 固定 IPC/只读缓存【待定义】 | Worker 每 20 ms 使用最近有效值 | 速度源/Frame/TTL；失联归零或保护 | MotionReference 合同；18.1 |
| I12 | `Candidate / JointTargetArray` | Worker→RT | SPSC ring/SHM | 50 Hz；**tick+15 ms 首截止**；hold≤25 ms | boot/epoch/tick/snapshot/mask/finite；过期丢弃 | IPC/Schema Canon；18.2 |
| I13 | `SealedExitDecision` | Worker→RT | 封存 mailbox | 50 Hz；valid≤25 ms；名义 seq 差≤4 | READY 竞态**P0未修**；无最新成功 step 时不得用于切换【修复提案】 | proto/Schema Canon + P0 验收；18.3 |
| I14 | `SafetyLease` | SafetyKernel→RT | 只读 SHM + 异步撤销 | Safety 100 Hz；Lease 30 ms | lease/safety epoch/expiry，失租禁正常输出 | Safety 合同；20.1 |
| I15 | `HalOwnershipRequest/Revoke` | RT→HAL | 特权 IPC | 上电/撤权事件 | OS 身份、writer token；越权拒收 | HAL Contract；19.1 |
| I16 | `HalEpochPrepare` | RT→HAL | 特权 IPC + 状态镜像 | 切换准备，非阻塞 | old/new epoch/tx_id；未准备不切 | HAL Contract；19.2 |
| I17 | `HalModePrepare` | RT→HAL | 特权 IPC + 状态镜像 | ModeTransition 事件，非阻塞 | plan_id/mode 能力；失败保护 | HAL Contract；19.2 |
| I18 | `HalCommand` | **mc_rt→HAL（唯一正常 writer）** | 独占 SHM/驱动合同 | **200 Hz / 5 ms**；HAL 看门狗上限 15 ms【待硬件签收】 | seq/epoch/deadline/CRC/mode/N；拒收不续狗 | HAL Contract/proto；19.3 |
| I19 | `HalStatus` / ACK | HAL→RT/Safety | 只读状态镜像 | ACTIVE 期间≥200 Hz【建议】；状态 age 门槛需确认 | ack seq/reject/active_writer/fault；拒收进入保护 | HAL Contract；19.3/20.2 |
| I20 | `JointState / IMU / contact` | HAL→RT SnapshotBuilder | SHM/设备反馈 | 目标 200–1000 Hz，按硬件【待定】 | sample timestamp/valid/seq；陈旧则禁对应动作 | RobotDescription/HAL；19.4 |
| I21 | 物理急停 | 急停链→驱动/执行器 | 独立硬件 | 异步，设备响应待验证 | 不依赖 Worker/RT/网络；故障锁存 | 电气安全合同；20.3 |
| I22 | `MotionStatus` | RT/Safety/HAL→Gateway→Task/HMI | 本地状态 + DDS | **50 Hz**状态 + 事件 | seq/phase/stable/switch_ready/fault；过期 UNKNOWN | proto/Schema Canon；16.5 |
| I23 | `MotionEvent/FaultEvent` | Gateway/Safety/RT→Task/HMI/审计 | DDS/事件环 | 变化即触发 | trace/execution/epoch/故障；重要事件需可重建 | proto/事件合同；16.5/21.1 |
| I24 | `RunnerManifest/ObsSpec/ActionSpec` | Release→Registry/Loader | 只读签名文件 | 加载/发布时 | SHA、topology、tensor IO、mask；不匹配拒激活 | schema/Schema Canon；17.4/21.4 |
| I25 | `RobotDescription` 与标定 | 本体/HAL→Loader/RT/HAL | 签名配置 | 启动前冻结 | 关节方向/顺序/模式，未确认禁正常运动 | 本体合同；17.4/21.4 |
| I26 | `Golden` | 资产签发/验证工具→Loader/CI | 离线夹具 | 预热/发布时 | 逐维误差与哈希；失败标不可用 | Manifest GoldenRef/测试；21.3 |
| I27 | `Blackbox` 记录流 | RT/Worker→Logger/Replay | 预分配 ring→异步文件 | RT 200 Hz、Worker 50 Hz；故障窗 30+10 s | 容量/CRC/身份/时间；满不得阻塞 RT | Blackbox 合同；21.2 |
| I28 | `Replay` 输入输出 | 黑匣子/Golden→离线工具/CI | 文件 + 测试协议 | 离线 | 同 Release 重算/diff；失败给可追踪报告 | 测试接口；21.3 |

**跨接口不变量**：I12 是“算法候选”，I18 才是“设备命令”；两者不可合并。I13 的 `READY` 只能证明退出意向，不能绕开 I14/I16/I18 的安全与设备准入。I05 控制权的申请不等于 I15 设备写权。I22 是状态报告，不是解除安全锁存的指令。

## 7. 需要作者拍板的 5 个问题（给出默认方案与阻断）

| 优先级 | 必须拍板的问题 | 建议默认决策 | 谁签收 / 关闭证据 | 未关闭阻断什么 |
|---|---|---|---|---|
| **P0** | `can_exit` 的发布顺序和 phase 一致性如何修？ | **只允许最近成功 `step()` 完成后发布 READY**，绑定 completed-step/phase/fault 版本；RT 仅非阻塞读；在 Worker 挂死/NaN/不可中断 phase 三种注入下 0 次错误提交 | Runner/RT 负责人 + 安全评审；SIL + 调度注入 | 任何依赖退出判据的动作切换、实机变形 |
| **P0** | 首版哪些形态与动作允许激活？双足是动态平衡还是锁止？ | 仅签发证据完整的四足基础动作；`q2b/b2q/biped_balance/recovery` 保持 DISABLED；未知支撑保持 `INIT/HAL_SAFE` | 本体 + 运控 + 产品 + 安全；支撑/接触/phase 资产与逐边 HIL | 双足、变形、恢复、未知姿态启动 |
| **P0** | HAL/device_hal 是否真有独立超时保护、writer ACL 和模式切换能力？ | 软件按完整合同编码；**未证实 15 ms watchdog、HAL_SAFE_OUTPUT、双写拒收前不得上机** | HAL/固件 + 电气/安全；杀 RT/断总线/双写注入波形 | 全部真实电机正常写入 |
| **P1** | Collie 的拓扑、时钟、设备节拍和 50 Hz WCET 如何冻结？ | 关节表/标定/拓扑 SHA 唯一，跨板时钟须证明；Worker 15/20 ms、RT 5 ms、HAL 1 kHz 仅目标；未测之前只影子/SIL | 本体 + 平台 + RT/运控；标定签名、时钟映射、满载 WCET/HIL | Release APPROVED 与对应运动开放 |
| **P1** | `SealedExitDecision` 的快照序差能否放宽为 5？ | **当前按 Schema Canon ≤4 且 age≤25 ms**；若要 5，必须先统一生成协议/校验器并用抖动数据与故障注入证明 | RT + Worker + 安全 + Schema 维护者；同一 CI/HIL 判据 | 任何自定义放宽的切换提交逻辑 |

**特别区分**：上表的“建议”是本书写作的默认方案，不代表设备/安全团队已批准。第一项是**现有 P0 的明确修复提案**，并非宣称 V1.3 已修。第三、第四项阻断实机，不能靠文档完成或 36 个 SIL 合同测试替代。

## 8. Stage 1 自检与后续写作准则

| 检查项 | 本阶段结果 |
|---|---|
| 输入文件 | 指定五项均已打开；HAL 与 Schema 权威附录也已读取 |
| 现稿根因 | 8 项（≤10），逐项指向结构处理 |
| 书籍目录 | 第0–4篇，正文第0–25章，严格使用“第N篇/第N章/N.M节” |
| 模块模板 | 11 个模块章，均已列出 N.1–N.10 十节 |
| 概念放置 | 六个问题域；全部指定概念逐项勾选 |
| Manifest 硬约束 | RunnerSpec/ObsSpec/ActionSpec/AssetRef/GoldenRef/Ownership/Lifecycle 为其子合同；外部 RobotDescription/Release；运行时 Runner |
| 主图 | 静态概念/Manifest 子树/四钥匙/运行时管道分图，避免混维度 |
| 模块归属 | 列到具体进程/线程、数据所有权及“不负责” |
| 接口矩阵 | I01–I28，覆盖外部、Gateway、Worker、RT、HAL、Safety、资产和回放 |
| 50 Hz 一致性 | 50 Hz Worker、200 Hz RT、ZOH、15/20 ms、25 ms；T1 100 Hz 只对照 |
| P0 与实机边界 | 明确保留；不将 SIL/合同测试写成 HIL 或实机通过 |
| 待拍板 | 5 项，均有默认值、责任方和明确阻断范围 |

**继续写作的约束**：模块章中的任一接口必须引用 I01–I28 的 ID；静态类名通过 Registry 与 Manifest 双维规则定位；每章“你在这里”只能高亮本文件的主图，不引入第二套概念树；每章用同一故事里的一步说明输入、输出和失败。新增接口时先扩展总矩阵、再扩展合同和测试，不在模块章临时生造字段。

**Stage 1 结论**：目录、概念放置、模块归属和接口骨架已给出，可用于作者评审；**尚未进入正文重写**，未完成真实代码/设备验证，**不可上机**。

## 附录 A. 旧版 D0–D16 → V2 新章节映射（旧编号只在本附录使用）

> 本附录是溯源索引，不是正文的组织方式。**旧编号只在本表及附录标题中使用**；正文按意图→概念→模块→接口→横切的阅读路线展开。同一旧章可能拆到多个新章，但字段规范只能落在第3篇一次。

| 旧位置 | V2 新章 / 节 | 处理原则 |
|---|---|---|
| D0 执行摘要与决策 | 第1章、第3章、第25章 | 一页结论在全貌，决策依据集中在实施篇 |
| D1 架构总览 | 第1章、第3章、第4章、第9章、第12–13章 | 上下文、部署和安全出口各归其位 |
| D2 领域模型 | 第2章、第3章、第5章、第7章、第10章、第12章、第23章 | 静态对象和运行实例分开；状态机集中索引 |
| D3 Runner 框架 | 第6–8章、第18章、第23章 | Runner/Manifest/推理的概念与接口分开；保留 P0 |
| D4 编排与组合 | 第4–6章、第10章、第16–18章 | PolicyManager、Graph、Bundle、Lease 有唯一主章 |
| D5 每拍链路 | 第8–11章、第18–19章、第22章 | 计算、RT、Guard、时间预算分块且接口只定义一次 |
| D6 上下游接口 | 第15–21章 | 所有字段、频率、单位、失败与来源集中维护 |
| D7 安全与故障 | 第12–13章、第20章、第23章 | 安全服务、设备合同、物理风险分层 |
| D8 并发与实时 | 第7章、第9章、第12–13章、第22章 | 线程归属在模块章，调度预算集中在第22章 |
| D9 配置与资产 | 第2章、第6章、第17章、第21章、第24章 | Manifest 静态合同、发布与加载各有责任 |
| D10 可观测与回放 | 第14章、第21章、第24章 | 在线旁路和离线验证分开 |
| D11 测试与验收 | 第23–25章 | P0、SIL/HIL、真实开放边按准入层级管理 |
| D12 网络安全 | 第4章、第13章、第16章、第24章 | 身份、设备写权、签名与入侵验证 |
| D13 ADR | 第25章 | 决策与替代方案统一索引 |
| D14 风险与未决 | 第25章 | 责任方、证据、阻断项统一索引 |
| D15 实施路线 | 第25章 | 从影子模式到单写者切换、回滚 |
| D16 评审清单 | 第3章、第25章 | 总览自测与项目签收清单分开 |

**映射完整性**：17/17；原始代码/字段以协议与 HAL 合同为权威，旧文本中重复的状态表、术语表和频率解释将去重，不在 V2 再复制多个定义。


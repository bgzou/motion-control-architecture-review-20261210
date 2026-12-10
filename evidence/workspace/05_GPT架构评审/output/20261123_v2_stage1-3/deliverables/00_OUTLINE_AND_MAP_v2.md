# Collie MC V2 — 00_OUTLINE_AND_MAP_v2

> **范围**：Stage 1 修订，只确定书籍结构、概念关系、模块归属、接口映射及签收问题；**不写模块正文、不擅自修改 V1.3 决策、不批准实机运行**。  
> **冻结输入**：GitHub `bgzou/motion-runner-arch-review-20261122`，commit [`a93d5897055d7db2cf54af33415ef06b7d5989b3`](https://github.com/bgzou/motion-runner-arch-review-20261122/commit/a93d5897055d7db2cf54af33415ef06b7d5989b3)（2026-11-23）；Stage 1 前版为本轮容器内 `/mnt/data/00_OUTLINE_AND_MAP.md`。  
> **证据标记**：`【SDK 原文】` 表示仓库引用的 T1 SDK 类型/枚举文本，不表示 Collie 接口已实现；`【依 A 拟定】` 表示产品架构章节的命名/字段草案；`【本章新造】` 是本规划新增的 V2 ID/Adapter/映射建议；`【设计】/【待定】/【未验证】` 是工程成熟度。  
> **主线示例**：上电 `INIT/UNKNOWN` → `quad_stand` → `quad_drive` → `quad_stop` → 请求 `q2b` / `biped_balance` / `b2q`（尚未开放）→ 突发急停 → 人工复位。拒绝/禁用动作在故事中只演示**接口路径和保护反应**，不是实机能力声明。

## 0. 输入、访问情况与版本固定

| 实际读取的输入 | 位置/版本 | 用途与边界 |
|---|---|---|
| 上一版 Stage 1 | 本轮挂载的 `00_OUTLINE_AND_MAP.md`（本地文件，55 KiB，非 Git commit） | 本轮修订的基线；保留 I01–I28，新增 E 系列及必要 I 项 |
| GitHub 仓库 README | `README.md` @ `a93d589` | 目录与历史证据地图 |
| V1.3 全文 | `v1.3/merged/` 的 V1.3 50Hz 全文 @ `a93d589`（blob `8e4d90178955d5a6b425ec6417cc8374f2b42ecd`） | 运行时、合同、模块与 50 Hz 主线 |
| V1.3 评审 | `v1.3/REVIEW_V1.3.md` @ `a93d589` | 尚未关闭的竞态和实机阻断 |
| V2 重写任务书 | `PROMPT_FOR_GPT_V2_RESTRUCTURE.md` @ `a93d589` | 新书结构与模块章模板 |
| V1.3 频率依据 | `v1.3/ADR-25_策略频率50Hz.md` @ `a93d589` | 50/200 Hz、ZOH、15/20 ms、25 ms 的设计基线 |
| 设备合同 | `v1.3/merged/Appendix_A_HAL_Contract.md` @ `a93d589` | 唯一 writer、ACK/拒收、Epoch 预备、独立 watchdog 的待验证要求 |
| Schema Canon | `v1.3/merged/Appendix_B_Schema_Canon.md` @ `a93d589` | 领域消息字段、时效及 Graph/Manifest 根结构 |
| 产品架构第 3 章 | `architecture/architecture-design.md` §3.6.4/§3.6.5、§3.8.2 @ `a93d589`，Git blob `26f7994205b92a928198388388e609bbd65a0d87` | 产品 Topic/Service，T1 SDK 对标，`SetMcAction`、`McCommonState` 字段来源 |
| 任务/系统状态章节 | `architecture/task-engine-and-state-machine.md` §5.7 @ `a93d589`，blob `6bc45c036184fd107f6814c64e48d62d919e91ad` | IF-TS-05/06/11/15，task_engine/state_machine 权责 |
| 安全模块章节 | `architecture/security-module-architecture.md` §12.7 @ `a93d589`，blob `265f46a5a5516dfb1bc686de10613219b16be9ff` | IF-SEC-01/02/06；全局 E_STOP 权威仅 state_machine |
| `quadruped-feature-spec` 独立附件/文件夹 | **未找到可读取的独立附件** | **没有冒称已读此附件**；上面三个同主题的 GitHub 原始文档已实际阅读，不能保证它们与该附件的后续未上传修改相同 |

**取证规则**：产品路径 `/robot/...` 来自本仓库**产品架构拟定**，不能当作已部署 SDK 实测。其 T1 对标 `aimdk_msgs` 的字段或枚举，只有在原文明确标记时才称 `【SDK 原文】`。新书正文不沿用旧章号和版本合并叙事；旧章映射仅在附录 A。

## 1. 六项定点修订摘要

| 编号 | 前版问题 | 本轮 Stage 1 决策 | 落点与验收 |
| --- | --- | --- | --- |
| S1-01 | 模块章名义上独立、实际多个逻辑模块共章；前版 11 章 | 改为 **14 个模块章（第4–17章）**，每章统一十节；多模块章分别列每个模块上/下游接口 | §2 目录、§3 逐模块主图定位表、§10 归属表；相互可按模块名连接 |
| S1-02 | 前版把内部领域接口误当产品对外入口 | 定义 **E01–E14 产品接口 crosswalk**；产品 Topic/Service 是 canonical external，I01–I30 只在 Adapter 后使用 | §7 产品 crosswalk、§11 E/I 矩阵；覆盖题设所有产品入口 |
| S1-03 | 将输入源优先级/租期与内部资源租约混为同一把钥匙 | 将 **InputSourceLease（1000 ms 默认）** 与 **ControlLease（500/150 ms 设计值）** 独立建模；跨层有条件映射 | §5 权限侧栏、§7.2 续租与失效；禁止拿来源优先级直接授予电机写权 |
| S1-04 | McCommonState 与 MotionStatus 缺产品到内部字段归属 | 唯一对外 canonical = **McCommonState**，MotionStatus 仅内部视图；逐字段标生产者、必需性、证据等级 | §8 完整字段归属表；状态缺失不得静默冒充正常 |
| S1-05 | 上游只写泛化 Task/Nav/RC，系统急停权威模糊 | C0 明列 **task_engine、state_machine、platform Safety**，全局 E_STOP 仅 state_machine 权威；MC 只做本地保护 | §4 两栏主图、§6 运行图、E09–E14 |
| S1-06 | 旧静态图像 C0→C1→C2 调用链 | 静态总图分 **定义面 C0/C1/C2** 与 **运行面 R0/R1**；引用/实例化/授权以虚线说明，四钥匙独立侧栏 | §4 静态图 + 子合同图，图内明确“不是调用顺序” |

### 1.1 现稿为什么割裂：本轮保留并补齐的八项诊断

1. 产品 Service/Topic 与内部领域对象重名，没有标清 Adapter 所在位置。  
2. `InputSourceLease` 与 `ControlLease` 都叫“控制权”，却有不同的寿命、触发和作用域。  
3. `McCommonState` 与 `MotionStatus` 似乎都要向平台发布，造成两个状态权威。  
4. `task_engine`、`state_machine` 和 platform Safety 没有在总图中同时出现；系统 E_STOP 容易被 MC 本地状态冒名。  
5. Manifest、Graph、Bundle、Runner 的所有权/引用/实例化关系容易被当成一条函数调用链。  
6. 一章写了几个逻辑模块，但没有分别提供上/下游表，拆任务时接口责任不明。  
7. 旧数字动作 ID 与内部字符串 Action/Graph 双份维护，容易产生映射漂移。  
8. 50 Hz Worker、200 Hz RT、设备侧频率属于不同周期，且 `can_exit` 竞态仍可能发生，不能以时效 25 ms 掩盖。

**本轮不做的事**：不产生任何生产协议/安全阈值、不修改现有 Runner 实现、不把 `can_exit` P0 标为已修、不执行 HAL HIL/实机测试。

## 2. 新书目录（篇—章—节）

第0篇「读前须知」；第1篇「全貌」；第2篇「核心模块」；第3篇「接口」；第4篇「横切设计与落地」；外加附录 A–E。新书正文采用从第0章到第30章的连续章号；章节名不含历史版本/旧章编号。

### 第0篇 读前须知

**第0章 阅读协议与可信边界**：0.1 本书读者及范围；0.2 主图图例与“你在这里”裁图；0.3 【设计】【建议】【实测】【待定】证据分级；0.4 产品接口与内部 Adapter 的权威顺序；0.5 实机阻断与已知竞态。

### 第1篇 全貌

**第1章 一次“站起来”：从任务到电机**：1.1 上电未知姿态；1.2 `task_engine` 受理及系统门控；1.3 `SetMcAction` 经 Gateway Adapter 的 13 步；1.4 四足跟随与输入源租约；1.5 变形请求被拒绝及急停/复位；1.6 四条流与失败路径。  
**第2章 静态概念与合同子树**：2.1 Behavior/Action/Bundle/Execution/Runner；2.2 PolicyManager/Graph/Registry；2.3 Manifest 包含 RunnerSpec/ObsSpec/ActionSpec/AssetRef/GoldenRef/Ownership/Lifecycle；2.4 RobotDescription 与 Release 外部引用；2.5 静态面与运行面分栏；2.6 数值动作兼容映射与唯一事实源。  
**第3章 运行时全貌与四把钥匙**：3.1 五个运行主体及 `task_engine/state_machine/platform Safety`；3.2 Worker→RT→HAL、反馈与 Safety 侧路；3.3 50/200/1000 Hz 与 ZOH；3.4 Session、InputSourceLease/ControlLease、SafetyLease、HAL writer（其中输入源租约是产品前置权，仍只有四类底层安全检查点）；3.5 ActionEpoch 与单一写者；3.6 SystemState/NOT_READY/E_STOP 权威；3.7 **产品外部接口 crosswalk 导读**（第16章前出现，字段定义集中第3篇）；3.8 十个读完自测问题。

### 第2篇 核心模块（14章）

> **统一章模板**：每章 `N.1` 一句话职责，`N.2` 原总图裁图高亮，`N.3` 做/不做，`N.4` 内部设计（数据/流程/线程内存），`N.5` 上游，`N.6` 下游，`N.7` MC 框架连接，`N.8` 不变量/失败，`N.9` 配置/测试，`N.10` 常见误解。**凡章节包含多个逻辑模块，N.5/N.6 必须分别为各模块建立独立子表**；模块章只引用 E/I ID，不复制权威消息字段。  
> 章节号是**书籍组织**，不是进程号或线程号。逻辑模块可同线程/同进程。第7章的 Manifest 是静态合同，Loader 才是运行服务；第17章 Replay 为离线工具而非同一 Gateway 线程。

**第4章 Gateway**（主模块：ProductApiAdapter、 InputSourceAdapter、 GatewayRpc）  
4.1 一句话职责；4.2 在总图的位置（高亮节点）；4.3 做什么/不做什么；4.4 内部设计（**产品 Topic/Service Adapter、身份与幂等、输入源租约的产品镜像**；数据/正常与失败/线程与内存）；4.5 上游接口（分模块子表）；4.6 下游接口（分模块子表）；4.7 与框架的接口；4.8 不变量、保护和失败；4.9 配置、资产与测试；4.10 常见误解与 Running Example。

**第5章 PolicyManager**（主模块：PolicyManager、 ControlLeaseArbiter）  
5.1 一句话职责；5.2 在总图的位置（高亮节点）；5.3 做什么/不做什么；5.4 内部设计（**任务裁决、ActionExecution 业务期、内部 ControlLease、准备事务**；数据/正常与失败/线程与内存）；5.5 上游接口（分模块子表）；5.6 下游接口（分模块子表）；5.7 与框架的接口；5.8 不变量、保护和失败；5.9 配置、资产与测试；5.10 常见误解与 Running Example。

**第6章 ActionGraph 与 ActionBundle**（主模块：ActionGraph、 ActionBundleResolver）  
6.1 一句话职责；6.2 在总图的位置（高亮节点）；6.3 做什么/不做什么；6.4 内部设计（**合法边与 Primary/Overlay 组合，组合判定不能混进安全态**；数据/正常与失败/线程与内存）；6.5 上游接口（分模块子表）；6.6 下游接口（分模块子表）；6.7 与框架的接口；6.8 不变量、保护和失败；6.9 配置、资产与测试；6.10 常见误解与 Running Example。

**第7章 Registry、RunnerManifest 与 Loader**（主模块：Registry、 RunnerManifestContract、 RunnerLoader）  
7.1 一句话职责；7.2 在总图的位置（高亮节点）；7.3 做什么/不做什么；7.4 内部设计（**静态 Manifest 合同、工厂选择、签名包预加载和 Golden**；数据/正常与失败/线程与内存）；7.5 上游接口（分模块子表）；7.6 下游接口（分模块子表）；7.7 与框架的接口；7.8 不变量、保护和失败；7.9 配置、资产与测试；7.10 常见误解与 Running Example。

**第8章 Worker 与 Runner Runtime**（主模块：WorkerScheduler、 RunnerInstance）  
8.1 一句话职责；8.2 在总图的位置（高亮节点）；8.3 做什么/不做什么；8.4 内部设计（**50 Hz Runner 实例与 sealed 候选、P0 可退出判据**；数据/正常与失败/线程与内存）；8.5 上游接口（分模块子表）；8.6 下游接口（分模块子表）；8.7 与框架的接口；8.8 不变量、保护和失败；8.9 配置、资产与测试；8.10 常见误解与 Running Example。

**第9章 ObservationBuilder**（主模块：ObservationBuilder）  
9.1 一句话职责；9.2 在总图的位置（高亮节点）；9.3 做什么/不做什么；9.4 内部设计（**逐维观测、训练时序、历史缓冲、缺失处理**；数据/正常与失败/线程与内存）；9.5 上游接口（分模块子表）；9.6 下游接口（分模块子表）；9.7 与框架的接口；9.8 不变量、保护和失败；9.9 配置、资产与测试；9.10 常见误解与 Running Example。

**第10章 InferenceBackend 与 ActionCodec**（主模块：InferenceBackend、 ActionCodec）  
10.1 一句话职责；10.2 在总图的位置（高亮节点）；10.3 做什么/不做什么；10.4 内部设计（**推理端口/推理超时以及训练输出到规范关节目标的解码**；数据/正常与失败/线程与内存）；10.5 上游接口（分模块子表）；10.6 下游接口（分模块子表）；10.7 与框架的接口；10.8 不变量、保护和失败；10.9 配置、资产与测试；10.10 常见误解与 Running Example。

**第11章 mc_rt 与 Snapshot**（主模块：McRtControlLoop、 SnapshotBuilder）  
11.1 一句话职责；11.2 在总图的位置（高亮节点）；11.3 做什么/不做什么；11.4 内部设计（**唯一 5 ms 实时执行循环及不可变 RobotStateSnapshot**；数据/正常与失败/线程与内存）；11.5 上游接口（分模块子表）；11.6 下游接口（分模块子表）；11.7 与框架的接口；11.8 不变量、保护和失败；11.9 配置、资产与测试；11.10 常见误解与 Running Example。

**第12章 VelocityArbiter**（主模块：VelocityArbiter）  
12.1 一句话职责；12.2 在总图的位置（高亮节点）；12.3 做什么/不做什么；12.4 内部设计（**连续速度源过滤、产品 InputSourceLease 与内部 ControlLease 联合验证**；数据/正常与失败/线程与内存）；12.5 上游接口（分模块子表）；12.6 下游接口（分模块子表）；12.7 与框架的接口；12.8 不变量、保护和失败；12.9 配置、资产与测试；12.10 常见误解与 Running Example。

**第13章 SwitchCoordinator 与 ActionEpoch**（主模块：SwitchCoordinator、 ActionEpochStore）  
13.1 一句话职责；13.2 在总图的位置（高亮节点）；13.3 做什么/不做什么；13.4 内部设计（**退出/进入守卫、Epoch 预备与原子交接、过期 READY P0**；数据/正常与失败/线程与内存）；13.5 上游接口（分模块子表）；13.6 下游接口（分模块子表）；13.7 与框架的接口；13.8 不变量、保护和失败；13.9 配置、资产与测试；13.10 常见误解与 Running Example。

**第14章 JointMux、OutputGuard 与 ModeTransition**（主模块：JointMux、 OutputGuard、 ModeTransitionEngine）  
14.1 一句话职责；14.2 在总图的位置（高亮节点）；14.3 做什么/不做什么；14.4 内部设计（**逐关节所有权合成、安全限幅与控制模式无跳变切换**；数据/正常与失败/线程与内存）；14.5 上游接口（分模块子表）；14.6 下游接口（分模块子表）；14.7 与框架的接口；14.8 不变量、保护和失败；14.9 配置、资产与测试；14.10 常见误解与 Running Example。

**第15章 SafetyKernel 与 SafetyLease**（主模块：SafetyKernel、 SafetyLeaseIssuer）  
15.1 一句话职责；15.2 在总图的位置（高亮节点）；15.3 做什么/不做什么；15.4 内部设计（**100 Hz 本地安全许可、故障锁存与保护；非系统 E_STOP 权威**；数据/正常与失败/线程与内存）；15.5 上游接口（分模块子表）；15.6 下游接口（分模块子表）；15.7 与框架的接口；15.8 不变量、保护和失败；15.9 配置、资产与测试；15.10 常见误解与 Running Example。

**第16章 HAL 与 device_hal**（主模块：HalContractServer、 DeviceBusDriver）  
16.1 一句话职责；16.2 在总图的位置（高亮节点）；16.3 做什么/不做什么；16.4 内部设计（**设备唯一 writer、命令拒收、ACK、固件看门狗和反馈**；数据/正常与失败/线程与内存）；16.5 上游接口（分模块子表）；16.6 下游接口（分模块子表）；16.7 与框架的接口；16.8 不变量、保护和失败；16.9 配置、资产与测试；16.10 常见误解与 Running Example。

**第17章 MotionStatus、Events、Blackbox 与 Replay**（主模块：MotionStatusBuilder、 ProductStatePublisher、 EventPublisher、 BlackboxRecorder、 ReplayTool）  
17.1 一句话职责；17.2 在总图的位置（高亮节点）；17.3 做什么/不做什么；17.4 内部设计（**内部状态/产品状态适配、异步观测、故障记录与离线回放**；数据/正常与失败/线程与内存）；17.5 上游接口（分模块子表）；17.6 下游接口（分模块子表）；17.7 与框架的接口；17.8 不变量、保护和失败；17.9 配置、资产与测试；17.10 常见误解与 Running Example。

### 第3篇 接口（先产品，再内部；字段只定义一处）

**第18章 产品接口总览与兼容 Adapter**：18.1 E 系列产品 Topic/Service 总矩阵；18.2 `SetMcAction` 与 `GetMcAction`；18.3 `SetMcInputSource` 与速度 Topic；18.4 `McCommonState` 唯一对外状态；18.5 全身/预设动作；18.6 `SystemState`、SystemMigrate 与 E_STOP；18.7 数值 McAction 到内部 Action 的映射合同。  
**第19章 内部接口总矩阵与共用规则**：19.1 I01–I30 全表；19.2 身份/时基/单位/seq/epoch；19.3 校验/拒绝/背压；19.4 各产品 Adapter 的错误返回对照。  
**第20章 Gateway、PolicyManager、Loader 间接口**：20.1 I01/I04/I05/I29/I30；20.2 I07/I08/I09；20.3 I24/I25；20.4 撤权与准备失败。  
**第21章 Worker、RT 与策略数据接口**：21.1 I10 Snapshot；21.2 I11 MotionReference；21.3 I12 Candidate；21.4 I13 SealedExitDecision 与尚未修复的竞态；21.5 50 Hz/200 Hz 时序与无锁约束。  
**第22章 RT、Safety、HAL 与设备接口**：22.1 I14/I06/I29；22.2 I15/I16/I17；22.3 I18 HalCommand；22.4 I19 HalStatus；22.5 I20 设备反馈/I21 物理急停；22.6 设备保护合同及失联。  
**第23章 状态、事件与发布/验证接口**：23.1 I22/I23 产品状态适配；23.2 I26 Golden；23.3 I27 Blackbox；23.4 I28 Replay；23.5 发布校验/验收证据。

### 第4篇 横切设计与落地

**第24章 时间、调度与资源上界**：24.1 策略 50 Hz、RT 200 Hz、HAL/驱动候选 1 kHz；24.2 20 ms/5 ms 时间轴、ZOH；24.3 15/20 ms Worker 预算/25 ms 候选年龄；24.4 Safety 100 Hz/30 ms Lease 与 HAL watchdog；24.5 WCET、IRQ、内存、跨时钟验证。  
**第25章 生命周期、变形与急停权威**：25.1 ActionExecution/Runner/ActionEpoch；25.2 ActionGraph/Transition phase 与 disabled 边；25.3 `can_exit` P0 与故障注入门；25.4 `INIT/UNKNOWN`、系统 E_STOP 与本地保护；25.5 状态复位/授权。  
**第26章 资产、回放与机器可校验性**：26.1 四级配置/唯一 Schema；26.2 Manifest/RobotDescription/Release 签名；26.3 McAction 映射与 CI 漂移检测；26.4 Golden/Blackbox/Replay；26.5 测试层级与 HIL 门槛。  
**第27章 安全、网络与现场治理**：27.1 危害与失效模型；27.2 平台 Safety vs MC Safety vs 电气保护；27.3 API 身份/防重放；27.4 OTA/密钥与调试；27.5 功能安全认证边界。  
**第28章 设计决策与迁移路线**：28.1 ADR 与变更规则；28.2 阶段开发与独立仓；28.3 影子双跑但设备单写；28.4 Release 回滚；28.5 团队签收/风险。  
**第29章 测试、验收与证据汇总**：29.1 Unit/Schema/SIL；29.2 HIL/硬件 E_STOP；29.3 切换竞态/模式/输入源失租；29.4 实机开放边；29.5 产品层跨域接口验收。  
**第30章 评审检查与结论**：30.1 运行链正确性；30.2 合同和接口追溯；30.3 未决/阻断清单；30.4 源码与规格变更检查；30.5 结论、风险和签收。

**附录 A**：历史章节到新书定位；**附录 B**：HAL 合同（引用设备合同原文，不另造字段）；**附录 C**：Schema Canon/数据字典；**附录 D**：证据来源、SDK 与产品差异；**附录 E**：E/I/IF 索引及 CI 映射表。

## 3. 章节 → 模块 → 静态主图节点（逐模块覆盖）

下表中 `C0/C1/C2` 是**定义面类别**，`R0/R1` 是**运行面类别**，`X` 是侧栏。主图节点代码：`C0a=产品意图/系统权威`、`C1p=编排`、`C1g=Graph/Bundle`、`C1r=Registry`、`C2m=Manifest/Action`、`C2e=RobotDescription/Release`、`R0w=Worker`、`R0t=mc_rt`、`R0s=mc_safety`、`R0h=device_hal`、`R1d=运行数据/状态`、`Xg=许可/验证侧栏`。**任一模块至少有一处主图定位；共章模块逐行登记**。

| 模块章 | 该章实际负责的模块/数据合同 | “你在这里”主图节点 | 上游接口 ID（对应 N.5 子表） | 下游接口 ID（对应 N.6 子表） |
| --- | --- | --- | --- | --- |
| 第4章 | ProductApiAdapter | C0a→C1p | E01/E02/E07/E08/E06 | I01/I22 |
| 第4章 | InputSourceAdapter | C0a→C1p | E03/E04/E05 | I30/I05 |
| 第4章 | GatewayRpc | C1p | E01/E07/E08 | I01/I07 |
| 第5章 | PolicyManager | C1p | I01/I05/I24 | I07/I09 |
| 第5章 | ControlLeaseArbiter | C1p/Xg | I30/I04 | I05/I09 |
| 第6章 | ActionGraph | C1g | I24 | I09 |
| 第6章 | ActionBundleResolver | C1g | I01/I24 | I09/I07 |
| 第7章 | Registry | C1r | I24/I25 | I07 |
| 第7章 | RunnerManifestContract | C2m | I24/I25 | I07/I08 |
| 第7章 | RunnerLoader | R0w | I07/I24/I26 | I08/I12 |
| 第8章 | WorkerScheduler | R0w | I10/I11/I07 | I12/I13 |
| 第8章 | RunnerInstance | R0w | I10/I11/I24 | I12/I13 |
| 第9章 | ObservationBuilder | R0w | I10/I11/I24 | I12 |
| 第10章 | InferenceBackend | R0w | I10/I24 | I12 |
| 第10章 | ActionCodec | R0w | I24/I10 | I12 |
| 第11章 | McRtControlLoop | R0t | I10/I12/I14/I19 | I18/I22 |
| 第11章 | SnapshotBuilder | R0t/R1d | I20 | I10 |
| 第12章 | VelocityArbiter | R0t | I02/I03/I05/I30 | I11 |
| 第13章 | SwitchCoordinator | R0t | I09/I13/I14/I19 | I16/I18 |
| 第13章 | ActionEpochStore | R1d/R0t | I09/I16 | I12/I18 |
| 第14章 | JointMux | R0t | I12/I24 | I18 |
| 第14章 | OutputGuard | R0t | I12/I14/I20 | I18 |
| 第14章 | ModeTransitionEngine | R0t | I17/I19/I24 | I18 |
| 第15章 | SafetyKernel | R0s | I06/I20/I29 | I14/I23 |
| 第15章 | SafetyLeaseIssuer | R0s/Xg | I06/I20 | I14 |
| 第16章 | HalContractServer | R0h | I15/I16/I17/I18 | I19/I20 |
| 第16章 | DeviceBusDriver | R0h | I18 | I20/I19 |
| 第17章 | MotionStatusBuilder | R1d | I19/I12/I14 | I22 |
| 第17章 | ProductStatePublisher | C0a/R1d | I22/I30 | E02/E06 |
| 第17章 | EventPublisher | R1d | I14/I19 | I23 |
| 第17章 | BlackboxRecorder | Xg/R1d | I10/I12/I18 | I27 |
| 第17章 | ReplayTool | Xg | I27/I26 | I28 |

**模板实施规则**：每个 `N.5` 与 `N.6` 对本表列出的每一模块各给一张子表，分别填写生产者/消费者、传输、时效和失败；`N.4` 也按模块拆开内部状态。ActionGraph、Manifest、ActionEpoch 等**不是独立线程**：作为数据/合同在子表中记录加载/查询/发布边界。`InferenceBackend`/`ActionCodec` 在一个 Worker tick 内组合调用；不能因为本书分章就制造跨进程 RPC。

## 4. 概念放置、静态定义面/运行面与覆盖

### 4.1 放置规则（五类位置 + 侧栏，不是函数流水线）

- **定义面 C0（产品命名与权限触发）**：`task_engine` 的离散动作、导航/遥控速度、`state_machine` 系统状态、platform Safety 入口、Behavior。它们告诉 MC **“请求和外部权威是什么”**。
- **定义面 C1（编排与授权选择）**：PolicyManager、ActionGraph、ActionBundle、Registry、内部 ControlLeaseArbiter；InputSourceLease 的产品兼容状态由 Gateway Adapter 持有，**与内部 ControlLease 分开**。
- **定义面 C2（静态合同/签发）**：Action、RunnerManifest 子树、独立 RobotDescription/Release；描述“什么资产允许生成 Runner”。
- **运行面 R0（执行主体）**：Worker/Runner/ObsBuilder/Inference/Codec、mc_rt/Snapshot/Arbiter/Switch/Mux/Guard、SafetyKernel、HAL/device_hal。这里才有周期和线程。
- **运行面 R1（数据/状态）**：ActionExecution、ActionEpoch、Candidate、HalCommand、MotionStatus，以及反馈 Snapshot 的值对象；不是额外进程。
- **侧栏 X（四个许可与证据）**：Session；ControlLease（产品前置另有 InputSourceLease）；SafetyLease；HAL writer；Golden/Blackbox/Replay 属于证据旁路，不能插入 RT 发令路径。

### 4.2 静态主图：左定义面、右运行面（主节点数≤12）

> **静态定义关系，不是调用顺序。** 两栏表示对象的身份与归属；**虚线**只表示 references / instantiates / authorizes，不表示线程同步调用。进程数据链另见 §6。

```mermaid
flowchart LR
  subgraph DEF["定义面（C0 / C1 / C2）——请求语义、编排与合同"]
    direction TB
    C0["C0 产品意图和全局权威：task_engine / state_machine / platform Safety / Nav / RC / Behavior"]
    PM["C1 PolicyManager"]
    GRAPH["C1 ActionGraph + ActionBundle"]
    REG["C1 Registry"]
    MAN["C2 Action + RunnerManifest（子合同见下图）"]
    EXT["C2 RobotDescription + Release（外部权威）"]
    PM -->|读合法边/求组合| GRAPH
    PM -->|查 ID 和资产| REG
    GRAPH -.->|引用 Action| MAN
    REG -.->|引用 Manifest| MAN
    MAN -.->|references| EXT
  end
  subgraph RUN["运行面（R0 / R1）——实例、实时数据、设备保护"]
    direction TB
    WORK["R0 Worker + Runner"]
    RT["R0 mc_rt：Snapshot / Arbiter / Switch / Mux / Guard"]
    SAF["R0 SafetyKernel"]
    HAL["R0 HAL/device_hal"]
    DATA["R1 Candidate / Epoch / HalCommand / MotionStatus / ActionExecution"]
  end
  C0 -.->|authorizes：产品/SystemState 门控| PM
  MAN -.->|instantiates：预加载后生成| WORK
  GRAPH -.->|prepared bundle：由 RT 验证后生效| RT
  C0 -.->|安全策略/状态来源，不是第二 E_STOP 权威| SAF
  WORK -.->|produces candidate / state| DATA
  RT -.->|owns epoch / emits command| DATA
  RT -.->|normal writer only| HAL
  SAF -.->|authorizes SafetyLease| RT
```

**图例**：实线 = 定义面内的“读/查/组合”关系；虚线 = 静态引用/实例化/授权关系（**不是调用时序**）；包含由下一张树的 `*--` 表示；验证/回放用侧栏展示。  
**三句话读图**：左边确定请求、Graph、Manifest 和签发；右边说明实例真正运行时落在哪些进程。连接两栏的虚线只说明“根据什么创建/批准什么”，真正每拍数据流在第6节。失败示例：Registry 查不到 Action 对应的已批准 Manifest 时，不能产生可执行 Runner；RT 也不能从空资产猜出关节命令。

### 4.3 Manifest 子合同（与定义/运行面正交的局部放大图）

```mermaid
classDiagram
  class RunnerManifest
  class RunnerSpec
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
  RunnerManifest "1" *-- "1" ObsSpec : owns path+SHA
  RunnerManifest "1" *-- "1" ActionSpec : owns path+SHA
  RunnerManifest "1" *-- "1" AssetRef : contains
  RunnerManifest "1" *-- "1" GoldenRef : contains
  RunnerManifest "1" *-- "1" Ownership : owns mask
  RunnerManifest "1" *-- "1" Lifecycle : owns guards
  RunnerManifest ..> RobotDescription : references
  Release ..> RunnerManifest : signs
  RunnerManifest ..> Runner : instantiates
```

**注意**：`ObsSpec/ActionSpec` 即使物理上是单独 CSV，仍由 Manifest 的 `path+SHA` 锁定，**不能画成 Manifest 的兄弟节点**。RobotDescription 是本体定义，Release 是外部发布权威，Runner 才是 Worker 中的运行实例。`GoldenRef` 是合同里的引用记录，`Golden` 是实际离线测试资产。

### 4.4 权限/证据侧栏（不画成系统层）

```mermaid
flowchart LR
  SG["Session：身份真实性"] -.->|Gateway 检查| A["产品 Gateway Adapter"]
  IS["InputSourceLease：产品速度源，默认1000ms"] -.->|Adapter 查询当前有效持权源| A
  CL["ControlLease：MC 资源，500ms/150ms"] -.->|Gateway 授权 + RT 复核| R["mc_rt"]
  SL["SafetyLease：本地安全许可30ms"] -.->|RT 每拍检查| R
  R -.->|唯一正常设备写者| H["device_hal"]
  WL["HAL writer：OS/token设备许可"] -.->|HAL 验证| H
  G["Golden / Blackbox / Replay：验证与回放"] -.->|旁路，不控制电机| R
```

`InputSourceLease` 是**产品速度源兼容协议**，不是给传统“四钥匙”再造一条硬件门。四类基本检查点仍是身份、MC 资源、MC 安全许可和 HAL 写许可；对于速度通道，还要求产品输入源有效。缺少任何必要许可：不能继续正常动作。E_STOP 的单一全局状态权威由 `state_machine` 持有；MC SafetyKernel 的 `INIT/DAMPING/ESTOP` 是**本地保护态**而不是第二个 `/robot/system/state` 发布者。

### 4.5 概念放置表（唯一主归属；关系允许跨栏）

| 概念 | 主位置 | 性质/谁负责 | 关键关系 | 为什么不是别处 |
| --- | --- | --- | --- | --- |
| task_engine | C0 产品/意图 | 产品任务运行时 | 拥有任务 ID，调用 SetMcAction | 不是 MC PolicyManager |
| state_machine | C0 产品/意图 | 系统状态服务 | 拥有 SystemState 与全局 E_STOP | 不是 MC SafetyKernel |
| platform Safety | C0 产品/意图 | 安全策略/统一急停入口 | 接入 IF-SEC-01/02，提出迁移请求 | 不是系统 E_STOP 的第二权威 |
| Task/Nav/RC | C0 产品/意图 | 外部意图/速度源 | Task 离散动作、Nav/RC 连续速度 | 不能写 HalCommand |
| Behavior | C0 产品/意图 | 外部能力名 | 解析到产品动作/动作类 | 不是 Runner 实例 |
| Gateway/ProductAdapter | C1 编排/资源 | 接口适配服务 | E 系列转 I 系列并合并返回 | 不是 HAL Writer |
| PolicyManager | C1 编排/资源 | 编排服务 | 读 Graph、Registry，生成 Bundle 与准备事务 | 不是 Runner |
| ActionGraph | C1 编排/资源 | 合法转移图 | nodes 引用 Action、edges 控合法迁移 | 不是安全状态机 |
| ActionBundle | C1 编排/资源 | 组合定义/实例化结果 | Primary+Overlay、owns_mask | 不是阶段时序 |
| Registry | C1 编排/资源 | 只读注册表 | 索引 Action/Manifest/Factory/Release | 不是运行 Runner |
| InputSourceLease | C1 编排/资源 | 产品输入源占用记录 | Adapter 管 1000ms 默认失联窗口 | 不是内部 ControlLease |
| ControlLease | C1 编排/资源 | 内部资源排他租约 | Gateway 裁决，RT 复核，500/150ms | 不是 HAL writer/SafetyLease |
| Action | C2 合同/资产 | 可执行动作定义 | Graph 节点 ID 与 Manifest 绑定 | 不是一次 ActionExecution |
| RunnerManifest | C2 合同/资产 | 静态合同容器 | 拥有七类子合同 | 不是 Worker/Runner |
| RunnerSpec | C2 合同/资产 | Manifest 子合同 | kind/role/backend/ABI/period/budget | 不是独立进程 |
| ObsSpec | C2 合同/资产 | Manifest 子合同 | 观测张量逐维定义，path+SHA 持有 | 不是 ObservationBuilder |
| ActionSpec | C2 合同/资产 | Manifest 子合同 | 输出解码逐维定义，path+SHA 持有 | 不是 ActionCodec |
| AssetRef | C2 合同/资产 | Manifest 子合同 | MODEL/TRAJECTORY/BUILTIN 引用 | 不是推理会话 |
| GoldenRef | C2 合同/资产 | Manifest 子合同 | 引用 Golden 的哈希/路径 | 不是每拍输入 |
| Ownership | C2 合同/资产 | Manifest 子合同 | 声明每关节 owns_mask | 不是第二写者 |
| Lifecycle | C2 合同/资产 | Manifest 子合同 | 进入/退出/完成/失败条件 | 不是本体状态机 |
| RobotDescription | C2 合同/资产 | 外部本体权威 | 拓扑/方向/校准引用 | 不能由单个 Manifest 拥有 |
| Release | C2 合同/资产 | 外部发布签发 | 签名整包与合同 SHA | 不是运行时状态 |
| Worker | R0 运行主体 | 推理进程 | 每20ms调用 Runner | 不能直接写 HAL |
| Runner | R0 运行主体 | Worker 内运行实例 | 按 Manifest enter/step/exit | 不是静态 Manifest |
| ObservationBuilder / ObsBuilder | R0 运行主体 | Worker 模块 | 按 ObsSpec 构造 tensor | 不能自造训练字段 |
| InferenceBackend | R0 运行主体 | Worker 模块 | 命名张量到 raw outputs | 不是 RT 控制器 |
| ActionCodec | R0 运行主体 | Worker 模块 | ActionSpec 解码成候选 | 不能单独发令 |
| mc_rt | R0 运行主体 | 实时进程 | 5ms唯一正常关节出口 | 不是推理线程 |
| Snapshot / SnapshotBuilder | R0 运行主体 | RT 模块与快照 | HAL 反馈时间对齐 | 不是 Worker 拥有的可写反馈 |
| VelocityArbiter | R0 运行主体 | RT 模块 | 过滤源权/seq/TTL | 不是导航规划 |
| SwitchCoordinator | R0 运行主体 | RT 模块 | 切换准备与 Epoch 提交 | 不能同步等 Worker |
| JointMux | R0 运行主体 | RT 模块 | 逐关节唯一合成 | 不能最后写者赢 |
| OutputGuard | R0 运行主体 | RT 模块 | 时效/限幅/许可检查 | 不替代设备 watchdog |
| ModeTransitionEngine | R0 运行主体 | RT 模块 | 模式渐变与 HAL 异步确认 | 不跳过设备能力验证 |
| SafetyKernel | R0 运行主体 | MC 本地安全进程 | 撤 SafetyLease/执行本地保护 | 不是 SystemState 权威 |
| HAL / device_hal | R0 运行主体 | 设备层进程/驱动合同 | writer鉴权、ACK、watchdog/反馈 | 不是 Runner |
| ActionExecution | R1 运行数据 | 一次请求的执行实例 | Gateway 追踪，RT 只认活动 Epoch | 不是 Action 静态定义 |
| ActionEpoch | R1 运行数据 | RT 活动代数 | 旧输出在新代数后失效 | 不是模型版本 |
| Candidate | R1 运行数据 | Worker 候选 | 带 epoch/snapshot/deadline/mask | 不是设备命令 |
| HalCommand | R1 运行数据 | RT 发出的设备合同消息 | 携 seq/deadline/CRC/epoch | 不是 RunnerOutput |
| MotionStatus | R1 运行数据 | MC 内部状态视图 | Adapter 组装对外 McCommonState | 不是第二外部 Topic |
| McCommonState | R1 运行数据 | 产品对外状态合同 | 50Hz 产品状态唯一出入口 | 不是内部 MotionStatus |
| RobotStateSnapshot | R1 运行数据 | 只读快照值 | RT 构造、Worker 取样 | 不是原始传感器硬件 |
| Session | X 权限/证据 | 身份凭据 | Gateway 审核 | 不是运动资源租约 |
| SafetyLease | X 权限/证据 | 本地许可 | SafetyKernel 发，RT 校验 | 不是产品 E_STOP 权威 |
| HAL writer | X 权限/证据 | 设备端唯一写权 | HAL/OS 签发令牌 | 不是 writer_id 字段自己证明 |
| Golden | X 权限/证据 | 发布验收资产 | 由 GoldenRef 引用 | 不是在线输入 |
| Blackbox | X 权限/证据 | 记录系统 | RT预分配ring+异步落盘 | 不阻塞5ms热路径 |
| Replay | X 权限/证据 | 离线分析工具 | 重算/对比故障输入输出 | 不是控制执行进程 |

### 4.6 必需概念覆盖核验

| 类别 | 明确覆盖（逐项打勾） |
|---|---|
| 意图 | ☑ Task ☑ Nav ☑ RC ☑ Behavior ☑ **task_engine** ☑ **state_machine** ☑ **platform Safety** |
| 编排 | ☑ PolicyManager ☑ ActionGraph ☑ ActionBundle ☑ Registry ☑ ControlLease ☑ **InputSourceLease** ☑ Gateway Adapter |
| 合同 | ☑ Action ☑ RunnerManifest ☑ RunnerSpec ☑ ObsSpec ☑ ActionSpec ☑ AssetRef ☑ GoldenRef ☑ Ownership ☑ Lifecycle ☑ RobotDescription ☑ Release |
| 运行时 | ☑ Worker ☑ Runner ☑ ObservationBuilder/ObsBuilder ☑ InferenceBackend ☑ ActionCodec ☑ mc_rt ☑ Snapshot ☑ VelocityArbiter ☑ SwitchCoordinator ☑ JointMux ☑ OutputGuard ☑ SafetyKernel ☑ HAL/device_hal ☑ ModeTransition |
| 数据/状态 | ☑ Candidate ☑ HalCommand ☑ MotionStatus ☑ ActionEpoch ☑ ActionExecution ☑ McCommonState ☑ RobotStateSnapshot |
| 横切 | ☑ Session ☑ SafetyLease ☑ HAL writer ☑ Golden ☑ Blackbox ☑ Replay |

**分类自检**：Manifest 的七个子合同不与 Manifest 平级；RobotDescription/Release 不由 Manifest 拥有；ActionBundle 不作为执行阶段；ActionEpoch 属 RT；ControlLease 与 InputSourceLease 不合并；外部 McCommonState 只有一个 canonical Publisher。

## 5. 双租约、系统权威与状态出口

### 5.1 外部输入源租约 ≠ 内部运动资源租约

| 维度 | 产品 `InputSourceLease`（IF-TS-11） | 内部 `ControlLease`（I05） |
|---|---|---|
| 归属 | Gateway 的 **InputSourceAdapter/ProductInputSourceRegistry**，按产品外部合同管理 | Gateway 的 **ControlLeaseArbiter**；RT 仅读单调版本/有效性镜像 |
| 控制什么 | 哪个产品速度源的 `source` 当前有效、优先级及超时；连续 velocity 使用 | 动作或速度资源 `scope` 的排他控制，防并发任务/动作争用 |
| 字段 | `source.name`、`priority ∈ [0,100]`、`timeout_ms`（默认1000）、`operation` | `lease_id/session_id/owner_source_id/scope/seq/ttl_ms/expires_mono_ns/priority/state` |
| 生命周期 | `ADD/MODIFY/DELETE/DISABLE/ENABLE`，按源状态与优先级选当前输入源 | `IDLE/REQUESTED/GRANTED/RENEWING/REVOKING/REVOKED/EXPIRED` |
| 续租触发 | **有效** velocity 包继续喂狗；静默到 `timeout_ms` 自动释放；正常结束显式 DELETE | 设计默认 TTL 500 ms，续租周期≤150 ms；由 MC 资源仲裁端按当前有效业务/速度授权续租 |
| 抢占 | 高优先级源先占、等优先级先到先用；产品语义只决定速度源 | 作用域内撤旧 ControlLease，完成停车/保护后再授新资源 owner；不越过 Safety |
| 失效反应 | 此 source 不再被消费、按产品优先级选择有效次序；**当前速度不自动无限持续** | RT 禁正常新参考/新动作，已运行动作按形态选择批准的停车/保护 |
| 正常动作入口 | `SetMcAction` 的独立离散通道，**不要求先持有产品 InputSourceLease** | ActionRequest 的资源仍需要适用的内部授权（不能等同速度源权） |
| 状态查询 | `get_current_input_source` + `McCommonState.input_source` | `MotionStatus.control_lease_id/state`（仅内部状态） |
| 安全边界 | 产品来源优先级**不是**硬件安全许可 | 不取代 Session、SafetyLease、HAL writer 或硬件急停 |

**Adapter 映射顺序（仅合同规划）**：E03 管产品源表（I30）；当选中来源且速度新鲜、系统状态可运行时，Gateway 向 I05 请求/续授 velocity scope；E05 的每个速度帧先过产品 source/seq/TTL，再过 I05 的当前资源许可，经 I02/I03 投递 VelocityArbiter。**不允许简单令 `ControlLease.expiry = InputSourceLease.expiry`**。举例：源静默 300 ms 时产品 `InputSourceLease`（1000 ms）可能尚未失效，但内部控制可能因缺乏续租依据而先失租；RT 按速度 TTL 停车，不等产品 1000 ms 到期才制动。产品源到 1000 ms 后才释放来源并回落优先级。`MODIFY` 不能绕过当前内部资源占用确认；`DISABLE/DELETE` 在内部撤租/停车路径传递撤权；所有跨层过程都有 event/ack 和拒绝原因。

**需避免的时间概念混用**：输入源 `timeout_ms=1000` 是**静默续租窗口**；内部 `ControlLease=500/150` 是 MC 资源排他时效；`BodyVelocityRef.ttl_ms` 是单个速度指令的有效时间；Worker 候选 `max_hold=25 ms` 是策略输出新鲜度；SafetyLease `30 ms` 是本地安全许可；HAL 设备 watchdog 建议 `15 ms` 是连续有效设备命令间隔。六个时间窗口彼此不同，不能互相替代。

### 5.2 全局 E_STOP 单一权威

- `task_engine`：拥有任务实例，离散动作经 **IF-TS-15** `/robot/mc/set_action`；连续技能的输入源申请经 **IF-TS-11**。二者是**产品级不同通道**。
- `state_machine`：拥有 `SystemState`、全局 `E_STOP` 和迁移白名单，发布 **IF-TS-05** `/robot/system/state`，受理 **IF-TS-06** `SystemMigrate`；RPC 受理不等于状态迁移完成。
- `platform Safety`：提供 **IF-SEC-01** `/robot/safety/trigger_estop` 和 **IF-SEC-02** `/robot/safety/release_estop`，对 `state_machine` 发迁移请求；解除需要人工确认。安全模块可以上报限制/拒绝，但**不再发布第二份全局 E_STOP 状态**。
- `MC SafetyKernel`：独立判断本地失稳、反馈失效、Lease 撤销、Guard 保护；它可以立即停止 MC 正常运动，向平台报告并请求全局急停，但**不得把本地 `ESTOP` 枚举冒充全局 `SystemState.E_STOP`**。MC 的 `INIT/UNKNOWN` 本地门与产品 SystemState 门分别生效；系统非就绪/状态过期→`NOT_READY`/禁正常动作。硬件急停直接经电气/驱动链，不能等待平台 Topic。

**认证边界**：以上是产品接口与软件设计；E_STOP 单一状态权威不等于急停的物理停止时间已通过验证。软件 `mc_safety` 与 HAL 的保护和驱动器急停需要真实设备/HIL 证据。 

## 6. 运行时管道（唯一正常关节出口）

```mermaid
flowchart LR
  TE["task_engine
SetMcAction"] -->|"E01：请求/响应，事件"| GA["mc_gateway
产品 Adapter + PolicyManager"]
  NRC["Nav/RC
InputSource + velocity"] -->|"E03/E05：source+velocity，约10–50Hz"| GA
  GA -->|"I07：prepare/加载，事件；失败拒绝"| W["mc_runner_worker
Runner/Obs/Inference/Codec
50Hz，20ms"]
  GA -->|"I09：PreparedSwitch，事件；失败保持旧Epoch"| RT["mc_rt
Snapshot/Arbiter/Switch/Mux/Guard
200Hz，5ms"]
  RT -->|"I10/I11：Snapshot+Reference，20ms采样；失效不推理"| W
  W -->|"I12/I13：Candidate+Exit，50Hz；过期拒绝"| RT
  RT -->|"I18：唯一 normal HalCommand，200Hz；拒收保护"| HAL["device_hal
硬件接口/ACK/watchdog
1kHz目标，待验证"]
  HAL -->|"设备总线；断链设备保护"| MOT["电机/轮/IMU"]
  HAL -->|"I19/I20：ACK+反馈；失联禁正常运动"| RT
  SM["state_machine
SystemState/E_STOP 权威"] -->|"E09：SystemGate，事件+心跳；NOT_READY"| GA
  PS["platform Safety
trigger/release_estop"] -->|"E10–E13：迁移/限令，事件"| SM
  PS -->|"I06：安全约束，失效保护"| SAFE["mc_safety
SafetyKernel 100Hz"]
  SAFE -->|"I14：SafetyLease 30ms；失租保护"| RT
  RT -->|"I22：内部状态镜像50Hz"| GA
  GA -->|"E06：McCommonState 50Hz；缺失标UNKNOWN"| TE
  EST["物理急停"] -.->|"硬件直接保护；不等待MC或网络"| MOT
```

**图例**：实线箭头=运行中数据/IPC；点线=独立物理保护；每条箭头标识 E/I、周期或事件及失败行为。图里“平台 Safety → state_machine”的迁移由 **IF-TS-06** 执行，E10/E11 只是触发/人工解除入口；该图箭头用一个合并说明避免画出第二个全局 E_STOP 主体。四个 MC 进程为 `mc_gateway/mc_runner_worker/mc_rt/mc_safety`，`device_hal` 是独立设备进程，不属于四个 MC 进程。

**20 ms + 四个 5 ms 示例**（【设计】而非已测）：

```text
RobotStateSnapshot: s0 ----------------------------- s1（下一策略采样）
Worker 50 Hz:         读s0 → Obs → Inference → Codec → candidate q0（预算15ms）
mc_rt 200 Hz:         0ms  5ms  10ms  15ms |20ms 25ms ...
ZOH:                  q_prev... q0   q0   q0 | q0（若仍fresh）→q1 ...
HAL/驱动目标:          1ms或设备周期采样最新有效命令（待硬件证实）
```

ZOH 是“**已收到且通过验证的最新候选**保持”，不是保证在 t=0 恰好获得 `q0`；Worker 可在 15 ms 内才返回，因此**不保证每个候选严格对应四条从整点开始的 RT 发布**。RT 每 5 ms仍检查来源权限、SafetyLease、epoch、反馈和候选年龄；超过 25 ms 不得继续正常重复旧目标。T1 的 100 Hz 是另外一台设备的参考事实，不写入 Collie 的配置口径。**已知 P0**：V1.3 的 Worker 在 `step()` 前发布 `can_exit=READY`，可能随后挂死/出 NaN/进入不可中断 phase；25 ms 时效扩大风险而非修复；需要下一阶段编码前关闭，不能上机。

## 7. 产品 canonical external API → MC 内部接口 crosswalk

> **原则**：本表左列 E 系列对应产品对外接口，**右列 I 系列仅是 MC 内部领域/IPC/资产接口**。对外 SDK/ROS 只看到 `/robot/...` 产品接口，不直接绑定 `SetBehavior/BodyVelocityRef/MotionStatus`。产品接口状态由 E06 `McCommonState` 唯一对外发布；内部 I22 不是第二个产品 Topic。

### 7.1 Crosswalk（完整产品入口）

| V2 接口 ID | 产品接口/IF 编号 | 产品 Topic/Service | 方向 | 产品语义 | V2 内部接口 | Adapter/归属 | 频率/超时 | 失败 | 来源等级 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| E01 | SetMcAction / IF-TS-15 | /robot/mc/set_action | task_engine → MC | 离散 McAction 数值 ID；单目标受理，不将中间路径作为 RPC 参数 | I01、I07/I09 | Gateway.ProductApiAdapter → PolicyManager | RPC事件；`timeout_ms`按产品合同 | 空 source/未知 ID/门控失败→拒绝；受理≠完成 | 【SDK原文对标字段】+【依A拟定路径】 |
| E02 | GetMcAction / IF-TS-15 查询侧 | /robot/mc/get_action | Task/HMI ← MC | 返回 current_action/source/status/switch_ready，不把状态100等同物理稳定 | I01 的 execution 关联 + I22 → 产品兼容 ID 映射 | Gateway.ProductStatePublisher | RPC按需；返回最新状态年龄 | 状态过期→NOT_READY/UNKNOWN，不造正常 | 【SDK原文对标】+【依A拟定】 |
| E03 | SetMcInputSource / IF-TS-11 | /robot/mc/set_input_source | task_engine/技能执行器/RC → MC | ADD/MODIFY/DELETE/DISABLE/ENABLE；product InputSourceLease | I30 → I05；I02/I03 准入 | Gateway.InputSourceAdapter | RPC事件；优先级0–100，静默默认1000ms | 无权/非法操作拒绝；超时移除源并撤内部权 | 【SDK原文对标语义】+【依A拟定路径】 |
| E04 | GetCurrentInputSource / IF-TS-11 查询侧 | /robot/mc/get_current_input_source | 外部 → MC → 外部 | 查询当前 product 持权源（非内部资源 lease） | I30 产品只读镜像 + I05 内部 lease 诊断（不能替代产品源） | Gateway.InputSourceAdapter | RPC按需 | 过期/源不存在→明确 NONE/UNKNOWN | 【SDK原文对标】+【依A拟定】 |
| E05 | LocomotionVelocity | /robot/mc/locomotion/velocity | Nav/RC/跟随 → MC | 带 `source` 的连续速度；不得抢占输入源 | I30 + I05 检查→I02/I03 | Gateway.VelocityAdapter → RT.VelocityArbiter | Topic，建议≥10Hz；指令有自己的 TTL | 无当前源权/过期/seq倒退丢弃并制动 | 【SDK原文对标】+【依A拟定】 |
| E06 | McCommonState | /robot/mc/common/state | MC → task_engine/HMI/平台 Safety | **唯一产品对外 MC 状态 Topic**，包含 input_source/action_info/form/安全派生 | I22 → McCommonStateAdapter | Gateway.ProductStatePublisher | Topic **50Hz**；过期标UNKNOWN | 缺状态发布 UNKNOWN/valid；不默认 switch_ready | 【依A拟定字段】、T1 50Hz参照 |
| E07 | SetMcPresetMotion | /robot/mc/set_preset_motion | Task/HMI → MC | 指定 area 的预设局部动作 → Overlay slot/OverlayRunner | I01 → I07/I09，组合规则 | Gateway.OverlayAdapter → PolicyManager | RPC事件；启动/取消有内部deadline | mask冲突/主动作未稳定/未开放→拒绝 | 【SDK原文对标字段】+【依A拟定路径】 |
| E08 | SetMcMotion | /robot/mc/set_motion | Task/HMI → MC | Whole-body 动作：PRELOAD / EXECUTION → Playback 或 ONNX Runner | I01 → I07/I08/I09 | Gateway.MotionAdapter → Loader/PolicyManager | RPC事件；异步预加载，完成看状态 | 类型/资产/发布不匹配→拒绝，不模糊猜算法 | 【SDK原文对标字段】+【依A拟定路径】 |
| E09 | SystemState / IF-TS-05 | /robot/system/state | state_machine → MC/平台 | 整机 SystemState 权威、NOT_READY 门控；含E_STOP | I29 SystemGateSnapshot | Gateway.SystemGateAdapter → RT/Safety只读 | Topic，事件+约1Hz心跳【依A拟定】 | NOT_READY/过期禁止新动作及正常运动准入 | 【依A拟定】 |
| E10 | TriggerEStop / IF-SEC-01 | /robot/safety/trigger_estop | App/RC/SDK → platform Safety | 请求全局E_STOP，不由MC自建同名状态 | I06 本地保护 + E12 迁移；I21 独立硬急停旁路（非RPC转发） | platform Safety → state_machine | Service事件；受理不等于迁移完成 | 认证/幂等，任何保护不等待回包 | 【本产品新造；见安全章节】 |
| E11 | ReleaseEStop / IF-SEC-02 | /robot/safety/release_estop | App/人工确认 → platform Safety | 人工确认解除全局E_STOP并请求白名单迁移 | E12 + I29；I21 硬急停复位须另行物理确认 | platform Safety → state_machine | Service事件；人工确认，不自动恢复 | 缺人工确认拒绝；仍需 INIT/自检 | 【本产品新造；见安全章节】 |
| E12 | SystemMigrate / IF-TS-06 | /robot/system/migrate | platform Safety/运维 → state_machine | 全局状态迁移（含E_STOP↔STANDBY）单一权威 | E09 → I29，I06 本地保护；I21 是独立物理兜底 | state_machine，非 MC 服务 | Service事件；异步确认通过E09 | 非法迁移拒绝；受理≠成功 | 【依A拟定】 |
| E13 | SetSafetyLimit / IF-SEC-06 | /robot/mc/set_safety_limit | platform Safety → MC | 限速/动作档约束只能收紧正常准入 | I06 + I29（系统门） | Gateway.SafetyAdapter → mc_safety | Service事件 | 越权放宽拒绝；不替代E_STOP | 【本产品新造参照】 |
| E14 | SafetyStatus / IF-SEC-03 | /robot/safety/status | platform Safety → MC/Task | 平台安全事实和等级的只读镜像，不是系统 E_STOP 状态 | I06 + I29 | Gateway.SafetyAdapter/MC SafetyKernel | Topic事件+1Hz心跳【依A拟定】 | 失联按本地安全门控保护，不自解锁 | 【本产品新造；见安全章节】 |

### 7.2 两条容易混淆的链（跨层分工示例）

**站起来（离散动作）**：`task_engine` → E01（数值 `McAction=101`，仅兼容建议值）→ Gateway `McActionMap` 解析 `action_id=quad_stand` → I01 `ActionRequest` → PolicyManager 检查 SystemGate/Session/内部 ControlLease/Graph/Release → I07 Loader → I09 Switch → I12 候选 → I18 HAL。**不需要预先执行 E03**；E03 是速度源协议。E02/E06 观察真实状态，受理成功不能代表站稳。

**跟随速度（连续指令）**：任务经 E03 登记 `follow` 并竞争 product InputSourceLease；E04 可以查当前持权 source。每个 E05 velocity 先更新产品输入源活性（source/seq/priority/watchdog），InputSourceAdapter 仅在其有效且内部 I05 已授予适当 velocity scope 时映射 I02；RT 根据内部 lease、速度消息 TTL 和 SystemGate 验证，失效按批准制动包络停车。若产品源在 1000ms 内仍登记，但 velocity 已过单包 TTL 或 ControlLease 已于 500ms 失效，仍**必须提前停车**。内部 500ms 租约默认最多 150ms 续租一次；没有新鲜且被批准的业务依据就停止续租。

**身份字段规范**：外部 `McAction.value` 是产品兼容数值 ID，不是 Worker 的 `class_id`；外部 product `source` 是来源名称，不是 OS 认证凭据；内部 `Session`、lease、Epoch、Manifest/Release 的认证和检查不能由 Adapter 省略。

## 8. McCommonState ↔ MotionStatus：产品唯一状态的字段归属

> **单一对外 canonical**：E06 `/robot/mc/common/state`（McCommonState）。I22 `MotionStatus` 是内部状态视图，由 `mc_rt`/Gateway 汇聚；产品 Adapter **只发布一个 McCommonState**。原始产品架构中 `McCommonState` 扩展字段属于【依 A 拟定】，只有 T1 官方对标的结构名/特定片段能标【SDK 原文】；没有确认的字段保持 explicit UNKNOWN/valid=false，**不得用零值伪造物理事实**。本表“必需”是 V2 合同提案，不是已经部署。

| 产品 McCommonState 字段 | 内部 I22 / 派生映射 | 事实生产者/责任归属 | 是否必需（V2建议） | 字段来源 | 缺失/失败语义 |
| --- | --- | --- | --- | --- | --- |
| header.stamp/seq | I22 stamp_robot_ns/seq/boot_id | Gateway ProductStatePublisher + RobotClock | 必需 | 【依A拟定】+【本章新造时基映射】 | 无时钟映射→状态无效/不发布伪新值 |
| input_source.name/priority/timeout | I30 product source mirror；I22 control_lease 是另一字段 | InputSourceAdapter（product source表） | 必需，可为 NONE | 【依A拟定】；source/pri/1000ms语义对标SDK | 不可读→UNKNOWN；不使用内部 ControlLease 冒充 |
| action_info.current_action | I22 current_action→外部 McAction 值 | PolicyManager/RT；McActionMap 对外反向映射 | 必需；未知可 UNKNOWN | 【SDK原文枚举对标】+【本章新造映射表】 | 无唯一映射→UNKNOWN/错误；不得猜数字 |
| action_info.source | I22 source_id/session_id→产品 source | Gateway Session/PolicyManager | 必需；缺失 UNKNOWN | 【依A拟定】 | 无法关联来源→UNKNOWN |
| action_info.status | I22 phase→产品 0/100/200 兼容码 | RT SwitchCoordinator/Gateway 状态聚合 | 必需 | 【SDK原文对标状态值】+【本章新造翻译】 | 100=RUNNING 不代表动作完成；状态过期 UNKNOWN |
| action_info.switch_ready | I22 switch_ready | RT 稳定窗+退出判据+Safety+当前 Epoch | 必需 | 【依A拟定】 | P0未修时不得为危险切换发布可信 READY |
| form_state | I22 form | RT/姿态与接触估计器（经认证的 form） | 必需；允许 UNKNOWN | 【依A拟定】；生产者【本章规划】 | UNKNOWN 禁 Q2B/B2Q/Balance/Recovery |
| fsm_state | I22 local motion phase / local MC FSM 映射 | MC Runner/SwitchCoordinator，**非**state_machine | 必需；UNKNOWN可用 | 【SDK原文对标内部FSM】+【依A拟定字段】 | 不得把本地 ESTOP 编码成全局 SystemState |
| posture（roll/pitch/yaw） | I10 Snapshot IMU/estimator → I22 姿态摘要【建议增加内部状态投影，非 proto 改动】 | HAL IMU/状态估计 → RT | 必需但可 invalid | 【依A拟定】，投影【本章新造】 | 无有效 IMU/时标→invalid；不能默认姿态零 |
| is_moving | I10 观测运动估计 + I22 effective_velocity（参考仅辅助） | RT/状态估计器 | 必需但可 unknown | 【依A拟定】、判据【待定】 | 不可用实际速度时 UNKNOWN，不以 vx_command=0 证明静止 |
| is_fallen | 估计器跌倒/接触/姿态事实 → McCommonState | 姿态估计/MC SafetyKernel（输入从本体） | 必需但可 unknown | 【依A拟定】、阈值【待定】 | 不能反向用 action_done 推断未跌倒 |
| lift_state | 接触/提起估计事实，非 MotionStatus 既有必填字段 | 本体/估计器/感知 → Gateway 状态聚合 | 可选或有效性位必需 | 【依A拟定】；估计器合同【待定】 | 源不存在→UNKNOWN/无效，不填虚构概率 |
| task_info.task_id | I22 execution_id/request_id 的任务关联映射 | task_engine（task_id 权威）+ Gateway 关联表 | 必需；无任务0需另定义 | 【依A拟定】；映射【本章新造】 | 关联丢失不复用过期 task_id |
| held_state | 握持/牵手传感与交互事实（不从 MotionStatus 推导） | 传感/交互模块，Gateway 聚合 | 可选/需 valid | 【依A拟定】、源接口【待定】 | 没来源→UNKNOWN；不由速度零推断 |
| runtime_model | I22 release_id/manifest_sha256/active_primary | Registry/Loader + RT Epoch | 必需，若未运行可NONE | 【依A拟定】+【本章新造映射】 | 资产哈希不符/未知→NOT_READY |
| motion_status | I22 safety_state/latched_fault_code/stable/action_done 等投影 | RT + MC SafetyKernel；字段结构待产品签发 | 必需，枚举待冻结 | 【依A拟定】；映射【待定】 | 不可把本地 PROTECT 写为全局 E_STOP |
| 产品系统态（不属于McCommonState） | E09 `/robot/system/state` → I29 | **state_machine 独家发布** | 另外必须订阅 | 【依A拟定】IF-TS-05 | 过期/NOT_READY 门控；不能从 MC FSM 反向重构 |

**权威边界说明**：I22 `MotionStatus` 按 Schema Canon 仍是完整的内部消息（`boot/request/execution/session/epoch/phase/form/safety/lease/HAL ack/release` 等）。产品消息没有一一对应的内部字段，允许 Adapter 结合 I10、I30、task_engine 关联信息**派生产品字段**，但派生需要显式记录版本和有效位；**不能**在 I22 上临时增加另一套已发布的“canonical 字段”。V2 第3篇必须签署这份 Projection Contract；状态缺失时的返回协议依产品 msg 实际是否支持 valid/optional 再冻结。

## 9. McAction 数值兼容 ID → 内部 Action/Manifest/Graph

> **唯一执行事实源**：已签发 `Registry{action_id → Manifest/RunnerSpec/Bundle}` + `ActionGraph.nodes`；**外部 McAction.value 只是兼容入口/查询编码**。下表数值取自仓库第3章引用的 T1 SDK 片段，**不是 Collie 新机型已支持的 Action 列表**；字符串、清单路径及激活状态均为 **【本章新造提议】**。任何条目未完成产品签发/Release 校验前不得调用真实 Runner。

| McAction.value【SDK片段】 | T1 对标枚举名 | 建议内部 action_id | 建议 Manifest 引用（尚不存在） | ActionGraph.nodes | Collie 发布状态/限制 |
| --- | --- | --- | --- | --- | --- |
| 101 | QUADRUPED_STAND_DEFAULT | quad_stand | manifests/quad_stand.yaml | quad_stand | 四足站立，需本体/限额证据 |
| 102 | QUADRUPED_LOCOMOTION_DEFAULT | quad_drive | manifests/quad_drive.yaml | quad_drive | 四足/轮式移动，形态匹配待确认 |
| 115 | QUADRUPED_READY_STAND_DEFAULT | quad_ready_stand | manifests/quad_ready_stand.yaml | quad_ready_stand | 预备站立；是否独立资产待定 |
| 10 | QUADRUPED_TO_BIPED | q2b | manifests/q2b.yaml | q2b | 变形，未开放 |
| 11 | QUADRUPED_TO_BIPED_ROTATE | q2b_rotate | manifests/q2b_rotate.yaml | q2b_rotate | 带旋转变形；不能静默归并普通 q2b |
| 20 | BIPED_TO_QUADRUPED | b2q | manifests/b2q.yaml | b2q | 变形，未开放 |
| 21 | BIPED_TO_QUADRUPED_ROTATE | b2q_rotate | manifests/b2q_rotate.yaml | b2q_rotate | 带旋转回形，未开放 |
| 201 | BIPED_STAND_DEFAULT | biped_stand | manifests/biped_stand.yaml | biped_stand | 实际需 Balance/静态锁止判定；未开放 |
| 202 | BIPED_LOCOMOTION_DEFAULT | biped_locomotion | manifests/biped_locomotion.yaml | biped_locomotion | 未开放 |
| 300 | BIPED_LOCOMOTION_WBC | biped_wbc | manifests/biped_wbc.yaml | biped_wbc | WBC/动态平衡资产未开放 |

**CI 反漂移合同（V2 拟定，不代表已有实现）**：建立唯一受签发的 `mc_action_compat.yaml`，逐条含 `{product_value, action_id, manifest_id, manifest_version, release_id, graph_node, enabled}`；生成双向适配与枚举静态断言，拒绝未注册数值、重复数值、单一数值对应多 action、graph 不含节点、Manifest.action_id 不一致、Release 未批准却 enabled=true、旧配置还存在第二份映射。`SetMcAction` 不将自动中间路径（如预备站立）当作请求参数；**由唯一 `ActionGraph` 决定**过渡边。只允许 **一个 canonical Graph 文件**，任何 T1 历史 `actions_transfer/action_ruler` 思路不得复制为两套生效的 Collie 图。请求→执行→查询的 ID 正反映射必须用同一机器生成表；任何未匹配 GetAction 返回 UNKNOWN 并附具体错误，不得猜 T1 对应关系。

**查错负例**：SDK 发送 `value=101`，若兼容表映射 `quad_stand` 而 Manifest 记录 `quad_drive`，则 CI/Loader 必须拒绝；若 `value=10` 的 `q2b` 在发布包 DISABLED，则产品 Adapter 应返回 `ACTION_NOT_RELEASED`，不允许根据相近名称跳到 11 或直接调用 Runner。

## 10. 模块归属矩阵（明确哪些“模块”不是独立线程）

> 表中 **50Hz/200Hz/1kHz 是设计基线**；HAL 设备周期与 IRQ/核隔离、Worker/RT WCET 未经 Collie 实机验证。凡标同一线程的逻辑模块共同占用一次 tick 预算。

| 归属章节 | 逻辑模块 | 真实进程/线程 | 拥有的数据 | 不负责 |
| --- | --- | --- | --- | --- |
| 第4章 | ProductApiAdapter/InputSourceAdapter/GatewayRpc | mc_gateway.rpc 非RT | 幂等请求缓存、source注册表/priority/expiry | 不定义动作路径，不运行模型，不写电机 |
| 第5章 | PolicyManager/ControlLeaseArbiter | mc_gateway.orchestrator 非RT | 执行事务、ActionExecution业务态、lease owner/scope/seq/TTL | 不修改 RT 活动 Epoch，不代替平台 task_engine |
| 第6章 | ActionGraph/ActionBundleResolver | mc_gateway 只读配置/事件 | 唯一Graph节点与边、组合/owns_mask | 不把 ESTOP 画成图节点，不直接发布关节 |
| 第7章 | Registry/RunnerManifestContract | mc_gateway.registry / release验证，非RT | Action→Manifest/Factory/Release 索引、只读合同 | Manifest/ObsSpec 不是线程，不在热路径读盘 |
| 第7章 | RunnerLoader | mc_runner_worker.loader 非RT | 模型/轨迹会话、预分配buf、golden结果 | 不修改安全系统态，不抢 HAL writer |
| 第8章 | WorkerScheduler/RunnerInstance | mc_runner_worker.step 50Hz / 20ms | Runner私有phase、历史、StepInput、候选/退出判据 | 不阻塞RT，不在step前发布可误用READY |
| 第9章 | ObservationBuilder | 同 worker.step | 按 ObsSpec 的tensor/history/filter缓冲 | 不自定义模型输入次序 |
| 第10章 | InferenceBackend/ActionCodec | 同 worker.step | backend会话/raw tensor/已解码候选 | 不重复HAL关节方向变换 |
| 第11章 | McRtControlLoop/SnapshotBuilder | mc_rt.control_publish 200Hz / 5ms | 固定Snapshot ring、seq、RT快照、有效位 | 不执行文件读/同步推理/ROS executor |
| 第12章 | VelocityArbiter | 同 mc_rt.control_publish | 按来源最新seq/TTL/内部lease镜像的有效 MotionReference | 不是来源优先级产品权威，不能直接更改 E03 源表 |
| 第13章 | SwitchCoordinator/ActionEpochStore | 同 mc_rt.control_publish | 唯一 active_epoch、prepared事务、旧输出拒绝标记 | RT等Worker/HAL同步ACK=禁止 |
| 第14章 | JointMux/OutputGuard/ModeTransitionEngine | 同 mc_rt.control_publish | 逐关节 owns、Guard状态、模式ramp与已ACK模式 | 不凭未证实的HAL模式发力矩 |
| 第15章 | SafetyKernel/SafetyLeaseIssuer | mc_safety.monitor 100Hz，独立核【建议】 | 局部安全态、SafetyLease seq/expiry/故障锁存 | 不能发布全局 E_STOP/SystemState |
| 第16章 | HalContractServer/DeviceBusDriver | device_hal.bus_loop；1kHz目标【待硬件】 | writer token/有效seq/设备epoch/watchdog/总线状态 | 不执行神经网络、不做Task仲裁 |
| 第17章 | MotionStatusBuilder/EventPublisher | mc_gateway.status 非RT；20ms +事件 | I22状态镜像/事件seq/错误码 | 不把不确定的局部态发布为 SystemState |
| 第17章 | ProductStatePublisher | mc_gateway.status→产品 Topic | McCommonState完整投影、源/任务/感知字段时效 | 不直接将 I22 作为第二产品 Topic |
| 第17章 | BlackboxRecorder | mc_rt 固定ring写；logger异步存储 | 故障前后窗口、完整性/丢录计数 | 不在RT写盘/内存分配 |
| 第17章 | ReplayTool | 离线 tools / CI | 回放输入/Golden diff/版本追溯 | 不参与在线保护链 |

**进程数不变**：MC 四个进程 `mc_gateway`、`mc_runner_worker`、`mc_rt`、`mc_safety`，设备服务 `device_hal` 单列；平台 `task_engine/state_machine/platform Safety` 是外部主体。第4–17章 14 章 ≠ 14 进程、≠14 CPU 核。多模块章的模块拆任务只发生在代码库、输入输出和测试职责上，不制造无必要 IPC。

## 11. 接口总矩阵（产品 E + 内部 I，Stage 1 骨架）

### 11.1 对外 E 系列：**仅产品 API 是 external canonical**

| E ID | 产品接口/IF | 生产者 → 消费者 | 频率/时效 | 失败行为 |
| --- | --- | --- | --- | --- |
| E01 | /robot/mc/set_action (SetMcAction / IF-TS-15) | task_engine → MC | RPC事件；`timeout_ms`按产品合同 | 空 source/未知 ID/门控失败→拒绝；受理≠完成 |
| E02 | /robot/mc/get_action (GetMcAction / IF-TS-15 查询侧) | Task/HMI ← MC | RPC按需；返回最新状态年龄 | 状态过期→NOT_READY/UNKNOWN，不造正常 |
| E03 | /robot/mc/set_input_source (SetMcInputSource / IF-TS-11) | task_engine/技能执行器/RC → MC | RPC事件；优先级0–100，静默默认1000ms | 无权/非法操作拒绝；超时移除源并撤内部权 |
| E04 | /robot/mc/get_current_input_source (GetCurrentInputSource / IF-TS-11 查询侧) | 外部 → MC → 外部 | RPC按需 | 过期/源不存在→明确 NONE/UNKNOWN |
| E05 | /robot/mc/locomotion/velocity (LocomotionVelocity) | Nav/RC/跟随 → MC | Topic，建议≥10Hz；指令有自己的 TTL | 无当前源权/过期/seq倒退丢弃并制动 |
| E06 | /robot/mc/common/state (McCommonState) | MC → task_engine/HMI/平台 Safety | Topic **50Hz**；过期标UNKNOWN | 缺状态发布 UNKNOWN/valid；不默认 switch_ready |
| E07 | /robot/mc/set_preset_motion (SetMcPresetMotion) | Task/HMI → MC | RPC事件；启动/取消有内部deadline | mask冲突/主动作未稳定/未开放→拒绝 |
| E08 | /robot/mc/set_motion (SetMcMotion) | Task/HMI → MC | RPC事件；异步预加载，完成看状态 | 类型/资产/发布不匹配→拒绝，不模糊猜算法 |
| E09 | /robot/system/state (SystemState / IF-TS-05) | state_machine → MC/平台 | Topic，事件+约1Hz心跳【依A拟定】 | NOT_READY/过期禁止新动作及正常运动准入 |
| E10 | /robot/safety/trigger_estop (TriggerEStop / IF-SEC-01) | App/RC/SDK → platform Safety | Service事件；受理不等于迁移完成 | 认证/幂等，任何保护不等待回包 |
| E11 | /robot/safety/release_estop (ReleaseEStop / IF-SEC-02) | App/人工确认 → platform Safety | Service事件；人工确认，不自动恢复 | 缺人工确认拒绝；仍需 INIT/自检 |
| E12 | /robot/system/migrate (SystemMigrate / IF-TS-06) | platform Safety/运维 → state_machine | Service事件；异步确认通过E09 | 非法迁移拒绝；受理≠成功 |
| E13 | /robot/mc/set_safety_limit (SetSafetyLimit / IF-SEC-06) | platform Safety → MC | Service事件 | 越权放宽拒绝；不替代E_STOP |
| E14 | /robot/safety/status (SafetyStatus / IF-SEC-03) | platform Safety → MC/Task | Topic事件+1Hz心跳【依A拟定】 | 失联按本地安全门控保护，不自解锁 |

### 11.2 MC 内部 I 系列：原 I01–I28 保持稳定；仅新增 I29/I30 解决产品门控与来源租约

| I ID | 内部合同/接口 | 生产者 → 消费者 | 传输 | 频率/时效 | 失败 |
| --- | --- | --- | --- | --- | --- |
| I01 | ActionRequest / SetBehavior（领域请求） | Gateway.Adapter → PolicyManager | 内部定长RPC/队列 | 事件；外部timeout_ms转内部deadline_ns | Session/ACL/lease/Graph不通过拒绝 |
| I02 | BodyVelocityRef — Nav/Follow | Gateway.VelocityAdapter → RT Arbiter | DDS Adapter→固定IPC | 约10–50Hz；独立单包TTL | source/seq/frame/lease/TTL错丢弃/制动 |
| I03 | BodyVelocityRef — RC | Gateway.VelocityAdapter → RT Arbiter | 产品Adapter→固定IPC | 约50Hz；独立短TTL | 高优先输入不等于安全权，失效制动 |
| I04 | Session/身份令牌 | 平台身份/SessionMgr → Gateway | 可信RPC | 建立/续期/撤销 | 过期拒新动作 |
| I05 | ControlLease（内部资源独占） | Gateway Arbiter → RT只读镜像 | 特权IPC/只读SHM | TTL500ms/续租≤150ms【设计】 | 撤旧资源权/过期保护，不等同I30 |
| I06 | SafetyEvent/限制（本地域） | platform Safety/Gateway → mc_safety | 可信事件/IPC | 异步，安全事件优先 | 收紧/撤许可，不发布全局E_STOP |
| I07 | PrepareAction/LoadRunner | PolicyManager/Registry → Worker Loader | 有界IPC | 事件、准备期限 | schema/hash/asset错误拒绝加载 |
| I08 | PrepareResult/RunnerReady | Worker Loader → Gateway | 有界IPC | 事件 | 未通过Golden/预热标BROKEN |
| I09 | PreparedSwitch/Bundle | PolicyManager → RT | RT控制邮箱 | 事件、绝对deadline_ns | Graph/mask/新候选不符不提交 |
| I10 | RobotStateSnapshot | RT SnapshotBuilder → Worker | 只读ring/SHM | RT200Hz；Worker50Hz取样 | 时间/关节/IMU invalid保护 |
| I11 | MotionReference | RT VelocityArbiter → Worker | 只读固定IPC | Worker每20ms取有效参考 | 来源失联/时间过期停车 |
| I12 | Candidate/JointTargetArray | Worker → RT | SPSC ring/SHM | 50Hz；tick+15ms deadline，hold≤25ms | 旧epoch/NaN/mask/过期丢弃 |
| I13 | SealedExitDecision | Worker → RT | 封存mailbox | 50Hz，≤25ms；seq差≤4【现行Schema】 | **P0未修**；pre-step READY 不可作为无条件批准 |
| I14 | SafetyLease | SafetyKernel → RT | 只读SHM+撤销标志 | Safety100Hz/Lease30ms【设计】 | 失租禁正常输出 |
| I15 | HAL writer ownership/revoke | RT → HAL | 特权IPC | 启动/撤销事件 | 非唯一OS/token拒绝 |
| I16 | HalEpochPrepare | RT → HAL | 特权IPC/状态镜像 | 切换前异步，不等待 | 缺prepared回执不得切Epoch |
| I17 | HalModePrepare | RT → HAL | 特权IPC/状态镜像 | 模式变更事件 | 模式不支持/未预备拒绝 |
| I18 | HalCommand | 唯一mc_rt → device_hal | 独占设备SHM | 200Hz/5ms，watchdog建议15ms【待验】 | 旧seq/epoch/CRC/权限/过期拒绝且不续狗 |
| I19 | HalStatus/ACK | device_hal → RT/Safety | 只读状态镜像 | ≥200Hz【设计】 | 拒收/ACK过期/状态故障进入保护 |
| I20 | JointState/IMU/Contact | device_hal → RT Snapshot | 反馈ring/SHM | 200–1000Hz目标，待硬件 | 反馈过期/缺失禁相关运动 |
| I21 | 硬件急停直链 | 物理 E-stop → 驱动/电气 | 电气硬线 | 异步/响应待测 | 不依赖MC或平台服务 |
| I22 | MotionStatus 内部状态视图 | RT/安全/HAL → Gateway | 只读镜像 | 50Hz+事件 | 过期标UNKNOWN，Adapter产E06 |
| I23 | MotionEvent/FaultEvent | RT/Safety/Gateway → Task/HMI审计适配 | 事件队列 | 状态变化即时 | 按execution_id/seq重建，丢事件计数 |
| I24 | RunnerManifest/ObsSpec/ActionSpec | Release → Registry/Loader | 签名只读资产 | 启动/发布时 | SHA/spec/schema/后端不符拒绝 |
| I25 | RobotDescription/Calibration | 本体/HAL → Loader/RT | 签名只读配置 | 启动冻结 | 拓扑/方向/标定不匹配禁正常 |
| I26 | Golden fixture | 训练/资产 → Loader/CI | 离线文件 | 预热/发布 | 逐维比较失败不开放 |
| I27 | Blackbox record stream | RT/Worker → 异步Logger | 预分配ring/文件 | RT200Hz + Worker50Hz，30+10s | 超容量标不完整，不阻塞RT |
| I28 | Replay in/out | Blackbox/Golden → ReplayTool | 离线文件/test API | 离线 | 同Release/快照/输出diff可追踪 |
| I29 | SystemGateSnapshot（新增内部只读门） | state_machine E09 + platform Safety → Gateway/RT | Adapter固定只读IPC | 系统事件+约1Hz心跳【产品拟定】 | NOT_READY/过期禁新动作/正常运动 |
| I30 | InputSourceLeaseMirror（新增产品源表内部投影） | Gateway.InputSourceAdapter → RT Arbiter/ControlLeaseArbiter | 只读固定IPC | E03操作+有效velocity续源狗，默认1000ms | 失源移除当前优先级并要求I05撤权 |

### 11.3 接口权威源和无新接口规则

| 类别 | 唯一权威 | V2 不能做的事 |
|---|---|---|
| E01–E14 产品接口 | 产品架构 §3.6.4/§3.6.5、Task §5.7、安全 §12.7；产品字段最终以签发的 `robot_msgs`/IDL 为准 | 不能以内部 `SetBehavior` 等名字替换产品 Topic/Service |
| I01–I06/I22/I23 领域消息 | 现有 `proto` + Schema Canon；I29/I30 是本阶段新增**待编码**投影 | 不能无提案就添加字段/第二个产品状态 Topic |
| I07–I13/I24–I28 | IPC ABI/Registry/Manifest/Schema/Release；细节第3篇冻结 | 不能在模块章再造无编号私有调用 |
| I14–I21 | HAL Contract、物理安全约束及设备签发文件 | 不能把软件 FakeHal 合同测试写成硬件证明 |
| McAction 兼容表 | 拟增 `mc_action_compat.yaml`，与 Registry/Graph/Release 交叉校验 | 不能复制两套独立的动作迁移图 |

**内部接口分配**：I01/I02/I03/I04/I05/I06/I29/I30 位于 Gateway 入口/安全门；I07/I08/I09 位于编排准备；I10–I13 为策略/RT；I14–I21 为设备安全；I22/I23 为状态事件；I24–I28 为资产/证据。I13 的 P0 绝不因分配完整而称已修复。

## 12. 五个待作者拍板的问题（给默认值和阻断）

| 优先级 | 需要拍板 | 建议默认决策（非已批准） | 签收与证据 | 未解决阻断 |
| --- | --- | --- | --- | --- |
| P0 | 产品 `SetMcAction`/`McAction` 数值兼容表：哪些值允许 Collie？ | 先对齐 T1 SDK **已列举 ID** 为兼容输入字典，内部按 signed `mc_action_compat.yaml` 一对一映射；**未批准动作全部 DISABLED**，陌生值直接拒绝 | 产品 + MC + 测试：完整枚举/双向一致性/Release/Graph 自动校验 | SDK 接口兼容上线、新 Action 发布 |
| P0 | InputSourceLease 和内部 ControlLease 双层抢占及续租冲突如何签发？ | 保持产品 1000ms 与内部 500ms/150ms；产品源中选不代表内部授予，速度 TTL 先行停车；离散动作不要求 E03 | task_engine/MC/安全：来源竞争、抢占、丢包、失联和双租约时序 SIL | 连续控制源上线、RC/导航安全接管 |
| P0 | 全局 E_STOP 所有权与系统状态未就绪时的 MC 行为？ | state_machine 是**唯一** SystemState/E_STOP 权威；platform Safety 是触发/解除入口；MC SafetyKernel 仅本地反射和保护；系统状态过期/NOT_READY 禁正常动作 | 平台状态/安全/MC/HAL：E09+E10/E11/E12+独立硬急停注入 | 全局恢复路径、实机安全批准 |
| P0 | `can_exit` pre-step READY 竞态如何关闭？ | 保留现状为 P0 未修：拟由 Worker 在成功 step 后发布 READY，RT 校验最近 step/phase/fault、step 进行中的失效标记，不阻塞；三故障注入均须 0 错提交 | Worker + RT + 安全：READY→50ms hang/NaN/phase变更，epoch/ACK双重观察 | 一切依赖退出判据的切换、变形和真实上机 |
| P1 | McCommonState 产品字段与 Collie 状态估计是否已冻结？ | E06 是唯一对外 canonical；posture/is_fallen/lift_state/held_state 均由数据源提供，空缺显式 invalid；MotionStatus 只为内部 | 产品接口 + 感知/本体 + MC：真实 robot_msgs IDL、有效性位、查询一致性、50Hz状态对齐 | 产品状态 API、依赖安全/形态门控的动作开放 |

## 13. 与前一版 Stage 1 的 diff / changelog

| 变更 | 前版 Stage 1 | 本版 Stage 1 v2 | 校验点 |
| --- | --- | --- | --- |
| 目录 | 第4–14章共11个合章 | 第4–17章严格14章；接口第18–23章；横切第24–30章 | 十四章目录与模块主图表逐项匹配 |
| 产品入口 | I01等直接称 Task→MC 对外接口 | E01–E14 产品 canonical；I 为 MC 内部，Gateway Adapter显式桥接 | E crosswalk 覆盖所有要求 |
| 产品职责 | 仅泛化 Task/Nav/RC | C0 添加 task_engine/state_machine/platform Safety 并分系统态、任务、急停权威 | 全局 E_STOP 仅 state_machine |
| 租约 | 四钥匙图含 ControlLease | InputSourceLease 产品 1000ms 与内部 ControlLease 500/150ms 分离；额外 I30 mirror | 两个生命周期与失联处理不混合 |
| 状态 | I22 MotionStatus 类对外口径 | E06 McCommonState 唯一外部状态；I22 只内部；逐字段原始来源/有效性 | input_source/action_info/form/姿态/跌倒/提起/任务/held/model 全覆盖 |
| McAction | ActionGraph仅字符串 Action | 增加 McAction→ action_id/Manifest/Graph 正反映射与 CI 漂移门 | 未知ID和未签发Release拒绝 |
| 静态图 | C0/C1/C2 图像串行流水线 | 定义面 vs 运行面并列双栏；虚线表示引用/实例化/授权 | 没有将配置静态关系误作调用时序 |
| 章节定位 | 模块章大类描述 | 章节→每一逻辑模块→主图节点→N.5/N.6 ID，逐模块一行 | 多模块每个模块上/下游各≥1 |
| 新增内部投影 | 仅I01–I28，系统门与产品源表混用旧ID | 保留旧ID，新添 I29 SystemGateSnapshot、I30 InputSourceLeaseMirror | 不和 I05/I06 复用概念 |
| 证据可追溯 | V1.3 文件级引用 | Git commit固定+产品3章 blob SHA+SDK原文/依A拟定/本章新造 | 未找到独立 quadruped-feature-spec，明确披露 |

### 13.1 本阶段机器检查规则（交付约束）

1. 目录第4–17章必须正好14章；§3 章节模块表中的 14 个章号均出现，且每个模块有至少一个上游/下游 I/E ID。  
2. E01–E14、I01–I30 必须连续唯一；§7 crosswalk 完整覆盖 `/robot/mc/set_action`、`get_action`、`set_input_source`、`get_current_input_source`、`locomotion/velocity`、`common/state`、`set_preset_motion`、`set_motion`、`system/state`、`safety/trigger_estop`、`safety/release_estop`、`system/migrate`。  
3. Manifest 子树必须包含七类子合同；`RobotDescription/Release` 只有引用/签发关系；Runner 在运行面实例化。  
4. 在正式书写第3篇前，按产品真实 IDL 校对 E06 有效性、source 优先级、各 McAction value；未核对不把拟定映射当 SDK 事实。  
5. `50Hz/200Hz/ZOH/15-20ms/25ms` 必须区分设计与实测；**P0 未修，不可上机**；硬件 HAL 安全与外部系统状态机不能被内部模拟测试代替。

**Stage 1 v2 完成度：12/12 条交付结构项已覆盖；产品映射/状态字段尚需签发，并非实现验收。**  
**已读取**：当前 Stage1、仓库 README、V1.3 全文/评审、ADR-25、V2 任务书、V1.3 HAL/Schema 附录，以及仓库原始产品第3/5/12章（固定 commit）。  
**未决**：§12 五项作者/产品/安全决策；quadruped-feature-spec 独立附件不可用，但对应仓库源码已读取。  
**本阶段未做**：任何模块正文、生产代码、完整IDL、CI运行、HIL和实机试验。  
**下一阶段前置**：作者确认14章分配、E/I接口ID、单一 E_STOP 权威、产品 McCommonState 字段和两级租约语义。  
**不要声称**：已通过系统测试、已修复 pre-step READY、Collie 已实测 50Hz WCET/1kHz HAL、支持双足变形或可以上机。

## 附录 A：历史章节 → 新书篇章映射（旧编号只在本附录）

| 旧位置 | 新书定位 | 处理原则 |
| --- | --- | --- |
| D0 | 第1–3章；第28/30章 | 摘要/决策/评审拆分，正文不再以D编号组织 |
| D1 | 第1–3章；第4/11/15/16章 | 上下文/部署/安全/设备分离 |
| D2 | 第2–3章；第5–8/13/25章 | 定义面和运行实例/状态机分离 |
| D3 | 第7–10章；第21/25章 | Runner及相关合同/退出P0 |
| D4 | 第4–8/12–13章；第18–20章 | 编排、Graph/Bundle/Lease与切换 |
| D5 | 第8–14章；第21–22/24章 | 每拍数据、RT安全与频率 |
| D6 | 第18–23章 | 唯一产品外部crosswalk与内部协议 |
| D7 | 第3/15–16章；第22/25/27章 | 局部安全与全局E_STOP权威区分 |
| D8 | 第8–17章；第24章 | 真实线程分配与WCET |
| D9 | 第2/7/18/20/26章 | 发布、Manifest和机器校验 |
| D10 | 第17/23/26章 | 状态/黑匣子/离线Replay |
| D11 | 第23/25/29/30章 | 测试与逐边签收 |
| D12 | 第4/15–16/18/27章 | 身份/网络/供应链 |
| D13 | 第28/30章 | 设计决策 |
| D14 | 第27/28/30章 | 风险/待定 |
| D15 | 第28/29章 | 代码迁移/阶段/单写切换 |
| D16 | 第3/30章 | 第1篇理解测试 + 评审签收 |

**映射核对**：17/17。附录 A **只负责历史追溯**，不在正文复制旧表、旧术语或旧章节编号。产品 IF-TS/IF-SEC 的新书位置以 §7/§11 的 E/I 矩阵为准。


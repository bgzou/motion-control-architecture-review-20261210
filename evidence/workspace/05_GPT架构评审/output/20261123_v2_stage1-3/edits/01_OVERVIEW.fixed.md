# Collie MC 软件架构书｜第1篇 全貌

> **定位**：理解系统整体关系的正式正文；只讲“请求怎样到达、什么定义什么、谁运行、谁批准、谁保护”，模块内部细节见第4–17章，消息字段合同见第18–23章。  
> **基线**：已确认的 `00_OUTLINE_AND_MAP_v2.md`；产品接口以 `/robot/...` 为唯一外部命名；本文所有产品兼容细节以固定产品文档为来源，未获签发的不写成已部署事实。  
> **成熟度**：架构【设计】，50 Hz/200 Hz 与 15/20 ms/25 ms 为【设计基线】，设备 1 kHz 与看门狗能力【待定、未验证】，**不能据此开放真机运动**。  
> **统一故事**：冷启动 `INIT/UNKNOWN` → `quad_stand` → `quad_drive` → `quad_stop` → 请求 `q2b`、`biped_balance`、`b2q`（仍禁用）→ 急停 → 人工复位。只在已批准条件下讨论真实执行；未批准的动作仅展示拒绝路径。

## 第1章 一次“站起来”：从请求到电机

### 1.1 上电时，为什么不能直接“保持站姿”

机器人刚启动时，软件还不知道当前关节零点、姿态、轮足接触和支撑是否可信。MC 本地状态从 `INIT` 开始，形态为 `UNKNOWN`；HAL 的正常输出许可尚未建立。**不能因为上一次关机前处于站立，就把位置保持命令重新写到电机。**默认设备输出为 `HAL_SAFE_OUTPUT`（正常运动使能关闭；是否支持安全阻尼，以真实 HAL 能力验证为准），而不是未经验证的 `SAFE_HOLD`。平台 `state_machine` 同时发布整机状态；它的系统状态和 MC 的本地保护状态是不同事实。

一条“站起来”的语音或 App 意图，先由平台任务层判断是否允许发出动作请求；MC 负责如何执行该动作。**任务受理不等于驱动器接受命令，驱动器接受命令也不等于机器人已经站稳。**完整链路必须依次回答“可不可以请求、资产在哪里、能不能进入、输出是否有效、设备是否接受、是否稳定完成”。

### 1.2 两种状态权威、一个动作入口

- `task_engine` 拥有任务受理与任务关联，按 IF-TS-15 使用 **E01 `/robot/mc/set_action`** 发离散动作，按 E02 `/robot/mc/get_action` 查询执行情况。
- `state_machine` 独占**全局** `SystemState/E_STOP` 的状态权威，按 IF-TS-05 发布 **E09 `/robot/system/state`**。非就绪态或状态信息失效时，MC 不接受新的正常运动请求，也不沿用旧系统门控许可。
- `platform Safety` 提供 **E10/E11** 急停触发与人工确认解除入口；按 **E12 `SystemMigrate`** 请求 `state_machine` 迁移。它不是第二个全局 `E_STOP` 状态存储器。
- MC 的 `SafetyKernel` 有本地保护与 `SafetyLease` 权限，但**没有资格对外发布第二份全局 E_STOP 状态**。硬件急停可以不经过这些软件接口直接作用于驱动器/电气链。

Running Example 中，产品请求可写为“将 McAction 兼容数值 `101` 解析成 `quad_stand`”。**101 来自 T1 SDK 对照，不证明 Collie 已开放该动作。**是否允许真实执行，必须通过 Collie 的映射表、Registry、Release、状态与硬件验收；否则应拒绝。

### 1.3 从上电到动作完成：13 步调用链

下面 13 步是**职责与消息路径**，不是承诺一次未经验证的真实站立。接口 ID 均沿用已确认的 Stage 1；字段细节只在接口篇定义。

| 步骤 | 谁负责 | 请求、判断或产物 | 失败时如何处理 |
|---|---|---|---|
| **01** | `device_hal` 与 MC 初始化 | 上电进入 `HAL_SAFE`、MC `INIT/UNKNOWN`；采集 I20 反馈 | 反馈/标定未知，禁止 `SAFE_HOLD` 与正常 Action |
| **02** | `state_machine`、`platform Safety` | E09 系统状态门、E14 安全事实同步；I29/I06 形成只读准入镜像 | `NOT_READY`、E_STOP、失联或过期，拒绝正常运动 |
| **03** | `task_engine` | 接收“站起来”意图，关联平台任务并做业务与安全受理 | 任务未批准，不发运动 RPC；不进入 MC 路径 |
| **04** | `task_engine` → Gateway | E01 `SetMcAction` 发送单一目标动作；不是发送中间动作列表 | RPC 鉴权/来源无效/请求重复冲突，按产品合同拒绝 |
| **05** | Gateway `ProductApiAdapter` | 将产品 McAction 兼容值映射为内部 `action_id`，生成 I01 `ActionRequest`；检查 Session、I29 | 找不到唯一映射、系统非就绪，直接拒绝；不猜 Runner |
| **06** | `PolicyManager` | 校验内部 I05 `ControlLease`、合法路径、ActionBundle 组合；创建 `ActionExecution` | 无资源权/边不合法/形态不满足，返回受理失败或受控等待 |
| **07** | `Registry` | 从唯一 Registry 查 Action→Manifest/Factory/Release；读取 I24，并与 I25 本体兼容性核对 | 未签发、拓扑/校准不符，标不可运行，旧动作不受新请求覆盖 |
| **08** | `RunnerLoader` | I07 准备，验证资产/逐维规格、I26 Golden、模型预热和内存；I08 报告准备结果 | Hash/Schema/Golden/预算失败，返回不可用，不触碰 HAL |
| **09** | `PolicyManager` → `SwitchCoordinator` | 将合法 Bundle 和已准备实例通过 I09 提交为**准备事务**；此时不等于已切换 | 准备失败或期限过期，保留旧 Epoch 或走本地保护 |
| **10** | RT 的 SnapshotBuilder、VelocityArbiter → Worker | I20 构造不可变 I10；有需要时以 I11 传入有效参考；Worker 依据 Manifest 在 50 Hz 周期运行 Runner | 反馈/时基/参考无效，不允许产生可用候选 |
| **11** | Worker → RT | I12 候选输出；I13 退出判据仅为待验证切换证据 | 过期、NaN、掩码不符直接拒绝；**当前 I13 存在 P0 竞态，不能作为无条件切换许可** |
| **12** | `mc_rt` → `device_hal` | 每 5 ms 检查 I05/I14/I29/I19 与候选；经 Mux/Guard 后，RT 唯一使用 I18 发 `HalCommand`；HAL 验证权限、seq、Epoch、模式 | Guard 失败不发正常目标；HAL 拒收、看门狗或断链触发保护，不回滚重放旧 Epoch |
| **13** | HAL、RT、Gateway → `task_engine` | I19 ACK/反馈、I22 内部状态汇聚成 E06 `McCommonState` 50 Hz；E02 可查询，只有物理稳定判据通过才对外宣告完成 | ACK 成功但未稳定继续显示进行中；状态缺失或过期发布 UNKNOWN，不能宣告站稳 |

**特别注意步骤 08–12**：Loader 在非实时线程准备资源；RT 不等 Loader、Worker 或 HAL 的同步回复。Runner 的 `enter()` 也不是设备接管。只有 RT 在拍边界验证并提交动作 Epoch，HAL 才可能接受新的正常命令。当前未关闭 `can_exit` 的 P0，因此这里描述的“准许切换”仅是目标设计路径，不是已经通过安全验收的执行路径。

### 1.4 同一个机器人，从站立切到四轮跟随

“跟我走”不是再对 E01 发一次速度动作列表。连续速度走**另一条产品入口**：任务/技能执行器先通过 E03 `/robot/mc/set_input_source` 申请 `InputSourceLease`；Nav 或授权遥控器（RC，Remote Controller）在持有有效产品输入源时通过 E05 `/robot/mc/locomotion/velocity` 发送速度。Gateway 的 `InputSourceAdapter/VelocityAdapter` 转换成 I30、I02（Nav/Follow）或 I03（RC），由 `VelocityArbiter` 在 RT 内校验。

这条速度路径**不经过 `PolicyManager` 的每条离散动作 RPC**，也不能凭 E03 的优先级直接接管 HAL。若四轮移动需要由 `quad_stand` 进入 `quad_drive`，其离散状态变更仍由 ActionGraph/PolicyManager/RT 切换机制完成。速度和动作是不同控制面，最终都汇到同一个 RT 的安全检查和设备出口。

产品 `InputSourceLease` 默认静默窗口是 **1000 ms**（产品对照语义，待签发）；MC 内部 I05 `ControlLease` 初始设计 **500 ms TTL、≤150 ms 续租**。一个速度帧的 TTL 又是第三种时间。即使 1000 ms 内产品输入源仍登记，单帧参考失效或内部租约到期时 RT 必须提前停止正常速度，不能把源表仍存在解释为“可以继续走”。

### 1.5 变形、急停和人工复位如何进入同一故事

机器人先从 `quad_drive` 尝试进入 `quad_stop`，由路径守卫与实际停止条件裁决。`q2b`、`biped_balance`、`b2q` 在现有材料中**没有 Collie 已批准的运动资产、支撑和回退证明**，因此示例将这些请求标为 `ACTION_NOT_RELEASED` 或门控拒绝；不能为讲故事而模拟成已开放的真实运动。

任意阶段收到 E10 急停请求，`platform Safety` 请求 E12 迁移，`state_machine` 通过 E09 发布全局 E_STOP；同时本地 `SafetyKernel` 可以在不等待网络/系统状态迁移完成的条件下撤销 I14，RT 停止正常候选，HAL/物理急停仍保留设备级保护。**这不是三个 E_STOP 权威**：只有 `state_machine` 有全局状态；其余是及时执行保护的独立措施。

解除 E_STOP 必须经 E11 人工确认、E12 合法迁移与 E09 状态确认。MC 即使收到系统已回 STANDBY，仍重新从 `INIT/UNKNOWN` 做反馈/支撑/标定/设备授权检查，不能自动恢复被打断的 ActionEpoch 或旧速度源。

### 1.6 一次请求对应哪四条流

| 流 | 起点与终点 | 关键接口 | 和 Running Example 的关系 |
|---|---|---|---|
| 请求/编排流 | task_engine → Gateway → PolicyManager → Registry/Loader/RT | E01、I01、I07–I09 | 决定可执行的 `quad_stand`，不直接计算电机目标 |
| 反馈/候选/命令流 | device_hal → RT → Worker → RT → HAL | I20、I10/I11、I12/I13、I18/I19 | 传真实反馈、候选和唯一关节命令 |
| 权限/保护流 | state_machine、platform Safety、MC Safety、HAL | E09–E14、I05/I06/I14/I15/I21/I29/I30 | 每个动作和每拍都有必要的准入检查 |
| 状态/证据流 | RT/HAL/安全 → Gateway/记录 → 产品 | I22/I23/I27/I28、E02/E06 | 区分请求已受理、已执行、已稳定与出了什么故障 |

四条流会互相引用，但不等于四个串行进程或四条独立电机通路。全系统仍只有 `mc_rt` 一个正常关节出口。

---

## 第2章 静态概念：定义什么，谁引用谁

### 2.1 五个容易混淆的名词

| 概念 | 精确定义 | 对“站起来”的含义 | 不是什么 |
|---|---|---|---|
| **Behavior** | 产品可见的能力意图 | “站起来”是一项对外能力 | 不是 ONNX，也不是一个 C++ 类 |
| **Action** | 内部可执行动作定义，有唯一 `action_id` | `quad_stand` 是可注册、可查 Graph 节点的动作 | 不是一次请求实例；兼容数字不是唯一执行事实 |
| **ActionBundle** | 一次动作所采用的 Primary Runner 及允许的 Overlay 组合和所有权 | 本次站立只有批准的 Primary，Overlay 按组合白名单控制 | 不是 Runner 执行前的一段时间阶段 |
| **ActionExecution** | 一次请求在本次运行中的执行记录与阶段 | 同一个 `quad_stand` 可以有不同的 execution 和请求来源 | 不是静态 Action，也不是 RT 的 Epoch |
| **Runner** | Worker 内按 Manifest 加载/进入并按周期运行的实例 | 由 Manifest 约束，实际计算目标 | 不是 Manifest 文件，也不是对外产品 API |

另有三个编排角色必须放在这组概念旁边：`PolicyManager` 负责解释、裁决并准备动作；`ActionGraph` 记录**允许哪些 Action 之间转换**；`Registry` 提供 Action、Manifest、工厂与 Release 的唯一索引。`PolicyManager` **读取** Graph/Registry 并生成合法的 Bundle/准备事务，而不是把 Graph 当可执行代码；Registry 也不执行策略。

### 2.2 主图一：静态定义面与运行面两栏

> **静态定义关系，不是调用顺序。** 沿用 Stage 1 的 C0/C1/C2 和 R0/R1 主节点；图中的虚线表示“引用/实例化/授权”，不是“同步函数调用”。最右侧是运行实体的**归属位置**，不是把运行时每拍数据塞进静态图。

```mermaid
flowchart LR
  subgraph DEF["定义面 C0/C1/C2：产品、编排、静态合同"]
    direction TB
    C0["C0 产品意图与全局权威：task_engine / state_machine / platform Safety / Nav / RC / Behavior"]
    GW["C1 mc_gateway Adapters：Product / InputSource / Velocity / SystemGate / Safety"]
    PM["C1 PolicyManager"]
    GRAPH["C1 ActionGraph + ActionBundle"]
    REG["C1 Registry"]
    MAN["C2 Action + RunnerManifest"]
    EXT["C2 RobotDescription + Release：外部权威"]
    PM -->|读合法边、求组合| GRAPH
    PM -->|按 ID 查已批准资产| REG
    GRAPH -.->|references Action| MAN
    REG -.->|references Manifest| MAN
    MAN -.->|references，非拥有| EXT
  end
  subgraph RUN["运行面 R0/R1：实例、状态与设备"]
    direction TB
    WORK["R0 Worker + Runner"]
    RT["R0 mc_rt"]
    SAF["R0 SafetyKernel"]
    HAL["R0 HAL/device_hal"]
    DATA["R1 Candidate / ActionEpoch / HalCommand / MotionStatus / ActionExecution"]
  end
  C0 -.->|task/preset/motion 才到 PM：E01/E07/E08| GW
  C0 -.->|velocity：E03/E05| GW
  C0 -.->|system gate：E09| GW
  GW -->|I01 请求| PM
  GW -.->|I02/I03 速度| RT
  GW -.->|I29 系统门| RT
  MAN -.->|instantiates：加载后生成 Runner| WORK
  GRAPH -.->|prepared bundle：待 RT 验证| RT
  C0 -.->|平台安全事实，不是第二 E_STOP 权威| SAF
  WORK -.->|produces candidate| DATA
  RT -.->|owns Epoch，emits command| DATA
  SAF -.->|authorizes SafetyLease| RT
  RT -.->|normal writer only| HAL
```

**三句话读图：**横向左边回答产品请求来自哪里、哪个服务决定动作、哪份静态文件约束计算；右边回答 Runner、RT、安全和设备在哪里运行。**C0 不是全部直连 PolicyManager**：只有 task_engine 的离散动作/预设/全身动作经 ProductApiAdapter 进入 PolicyManager；Nav/RC 速度经 Gateway 的 VelocityAdapter 到 RT，系统门经 SystemGateAdapter，安全事实经 SafetyAdapter，详见 3.3。纵向区分“定义对象”与“运行对象”，不表示先执行完所有上层节点才启动下层。图中没有画出的高速控制路径由第3章运行主图说明：Registry 查不到获批准资产，整个请求在加载前停止，而不是让 RT 猜一个动作。

**本图图例**：实线=定义面内读取/组合；虚线=引用、实例化、授权等静态关系；下一图的实心菱形=合同包含；验证、黑匣子、回放旁路观察，不进入实时发令链。后续模块章的“你在这里”图只从这套节点、命名和关系裁切并高亮，不重新画一套概念体系。

### 2.3 主图二：RunnerManifest 的子合同树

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

这张图的核心是三个关系动词：**contains/owns** 表示合同容器拥有可校验子规格；**references** 表示引用外部本体定义；**instantiates** 表示 Worker 依据合同创建 Runner 对象。`Release` 负责签发已锁定的资产包，不能被视作 Manifest 自己的一个参数字段。ObsSpec 和 ActionSpec 即使在物理存储上是两个 CSV 文件，也由 Manifest 的版本及摘要锁定，**不是独立于 Manifest 之外各自决定如何运行的平级模块**。

具体而言，RunnerSpec 约束执行机制、行为角色、backend 与 50 Hz 周期；ObsSpec 约束“状态怎样变为模型输入”，ActionSpec 约束“模型输出怎样变为规范关节目标”；AssetRef 指向模型/轨迹/内置执行资源；GoldenRef 指向离线验收向量；Ownership 约束关节拥有范围；Lifecycle 约束进入、退出、完成及失败。它们合起来才足以判断“此 Runner 是否与此机器人及此控制链兼容”。

**GoldenRef 不等于 Golden**：前者是 Manifest 子合同中的校验引用，后者是训练/发布时使用的离线资产。`Blackbox/Replay` 是旁路记录与分析，不是计算电机目标的必经模块。

### 2.4 PolicyManager、ActionGraph、Registry 怎样决定唯一执行对象

对 `quad_stand`，编排路径可按下面顺序理解：E01 数值通过 Gateway 中的 McAction 兼容映射表变成唯一 `action_id`；PolicyManager 从 Registry 查询该 Action 的合法 Manifest/Release，并从 ActionGraph 查当前到目标的合法边；然后组合 Primary/允许的 Overlay 成为 ActionBundle；Loader 按 Manifest 创建 Runner；实际请求生成 ActionExecution；RT 拍边界确认后才产生新的 `ActionEpoch`。

这里必须避免三种“看似能跑”的双事实源：**外部 McAction 数值不直接选择 C++ Runner 类**；Graph 里的 node ID 不独立维护第二套 action 定义；Factory 不靠“模型文件名像轮子/像平衡”来猜 `ExecutionKind×BehaviorRole`。数值映射的唯一性、Graph 节点引用、Registry/Manifest/Factory 完整性要由 CI 联合检查，不能出现两个动作图各说各话。

例如产品兼容数值 `101` 映射 `quad_stand`，只说明存在一条转换规则；若 Registry 中相应 Release 是 `CANDIDATE/DISABLED` 或 RobotDescription 不匹配，Loader 必须拒绝运行。**映射存在 ≠ 能执行；资产被加载 ≠ 已签发真实站立能力。**

### 2.5 四种“不是同一类”的信息

| 类别 | 典型对象 | 生成/拥有者 | 什么时候改变 |
|---|---|---|---|
| 定义/配置 | Action、Graph、Bundle 规则、Manifest/子合同、RobotDescription、Release | Registry/发布系统与产品配置 | 发布/加载阶段，运行中不能随意改活动合同 |
| 运行实例 | Worker 内 Runner、Gateway 的 ActionExecution | Worker、PolicyManager | `load/enter/step/exit` 与请求生命周期 |
| 单拍状态/命令 | I10 Snapshot、I12 Candidate、ActionEpoch、I18 HalCommand | RT、Worker、HAL | 5/20 ms 控制周期及切换事件 |
| 许可/证据 | Session、InputSourceLease、ControlLease、SafetyLease、HAL writer、Golden/Blackbox/Replay | Gateway、Safety、HAL、工具链 | 各自时效/授权/测试阶段，不形成五条串行软件进程 |

**RobotDescription 不能让单个 Manifest 私自改写关节方向**；`ActionSpec.sign` 是模型输出到规范关节方向的转换，硬件关节正方向由 HAL 在 RobotDescription 设备边界处理。这个边界会在第7/10/16章分别解释，不在全貌篇重写字段公式。

### 2.6 定义面与运行面必须能双向追溯

在运行时遇到候选 NaN，应能从 `Candidate` 的活动实例回查 Manifest、模型/ActionSpec、Release 与 RobotDescription；在编排时拒绝 `q2b`，应能从 `action_id` 回查 Release 状态、ActionGraph 的边及未通过的支持条件。只有从定义到运行、从故障回到定义两条追溯同时成立，Registry 才不只是静态文件目录。

这是第7章样板模块的范围：**把静态合同变成唯一、可验证、可加载的 Runner 实例**。它不负责每 5 ms 发目标；第11章的 RT 是唯一正常关节发布者，两章不能因为都接触 Manifest/动作而重叠写设备。

---

## 第3章 运行时全貌：五个主体、四把钥匙、一个出口

### 3.1 哪五个实体真正运行

| 运行主体 | 典型周期 | 负责什么 | 不能做什么 |
|---|---|---|---|
| `mc_gateway` | RPC/Topic 事件；状态发布 50 Hz | 产品 Adapter、PolicyManager、Registry、ControlLease、对外状态 | 不推理、不写 HAL、不持有 RT 活动 Epoch |
| `mc_runner_worker` | **50 Hz / 20 ms** | Runner、ObsBuilder、InferenceBackend、ActionCodec、候选 | 不把推理阻塞传播给 RT，不直接写 HAL |
| `mc_rt` | **200 Hz / 5 ms** | Snapshot、VelocityArbiter、SwitchCoordinator、JointMux、OutputGuard、唯一正常 HAL 命令 | 不做 ROS executor、磁盘 I/O、模型加载或同步推理 |
| `mc_safety` | **100 Hz / 10 ms**【设计】 | 本地故障反应、SafetyLease 与保护约束 | 不发布全局 `SystemState.E_STOP`，不做第二正常关节 writer |
| `device_hal` | **1 kHz 设备环目标**【待定】 | 设备权限/ACK/watchdog/总线、关节/IMU 反馈 | 不做 ActionGraph 业务编排，不执行模型 |

**部署和模块不是同一分类**：在 `mc_rt` 的一个 `control_publish` 线程里依次执行多个逻辑模块，并不意味着每个模块都有一个独立 200 Hz 线程。`RunnerManifest` 更不是可运行线程，它只是数据合同。外部 `task_engine/state_machine/platform Safety` **不包含在五个 MC+设备主体里**，但始终作为产品的权威输入保留在图上。

### 3.2 主图三：R0 运行面（Worker↔RT↔HAL）

> 本图以 Stage 1 的运行面 `R0w/R0t/R0s/R0h` 为固定节点；加上 Gateway 入口 `C1p` 说明信息从哪里来。所有箭头是运行时数据/IPC，不是 Manifest 静态引用。

```mermaid
flowchart LR
  GA["C1p mc_gateway：Adapters + PolicyManager"]
  W["R0w mc_runner_worker：50Hz / 20ms"]
  RT["R0t mc_rt：200Hz / 5ms"]
  S["R0s mc_safety：100Hz / 10ms"]
  H["R0h device_hal：1kHz目标【待验证】"]
  HW["电机/轮/IMU"]
  ST["R1d 运行态与记录镜像"]
  GA -->|I07 资源准备，事件| W
  GA -->|I09 准备切换，事件| RT
  RT -->|I10/I11 Snapshot/Reference：Worker 每20ms取| W
  W -->|I12/I13 Candidate/Exit：50Hz，有效性判断| RT
  S -->|I14 SafetyLease：失租禁运动| RT
  RT -->|I18 正常命令唯一出口：200Hz| H
  H -->|设备周期/独立超时保护| HW
  H -->|I19/I20 ACK与反馈；超时保护| RT
  RT -->|I22/I27 状态/故障记录旁路| ST
  ST -->|I22：只读投影，产品 E06 由Gateway发布| GA
```

**读图三句话：**横向显示 Gateway 的准备工作、Worker 的候选、RT 的复核、HAL 的实际设备接受；图中 `GA` 是 **mc_gateway 进程边界**，内部 Adapter 与 PolicyManager 的分流见 3.3，`Nav/RC` 不经过 PolicyManager。上下旁路是 Safety 许可与状态记录，不能被当作第二个执行出口。空白处没有一个同步等待推理返回的 RT 箭头：RT 只取已经存在且仍有效的数据。任何 IPC 超期、候选错误、HAL 拒收都必须进入已批准保护路径；**不能在高频控制路径中“等一会儿再看”**。

### 3.3 主图四：mc_gateway 内部入口分流

> 这是 Stage 1 的 `C0a/C1p` 裁图加内部细分，只显示已经登记的 Adapter 与 PolicyManager；避免误画成“Nav/RC 每帧经过 PolicyManager”。

```mermaid
flowchart LR
  T["C0a task_engine：离散动作"] -->|E01/E07/E08：RPC事件| PA["C1p ProductApiAdapter"]
  SYS["C0a state_machine / platform Safety"] -->|E09/E13/E14：门控/限令| SG["C1p SystemGateAdapter / SafetyAdapter"]
  N["C0a Nav / RC：连续速度"] -->|E03/E04：注册或查询源| ISA["C1p InputSourceAdapter"]
  N -->|E05：velocity| VA["C1p VelocityAdapter"]
  PA -->|I01 请求| PM["C1p PolicyManager"]
  SG -->|I29/I06 只读门与限制| PM
  ISA -->|I30 源表镜像| VA
  ISA -->|I30：产品源变化影响内部租约| CLA["C1p ControlLeaseArbiter"]
  CLA -->|I05：资源授权| ARB["R0t VelocityArbiter"]
  VA -->|I02/I03 速度参考| ARB
  PM -->|I07/I09：准备 Action/切换| OUT["R0w/R0t Worker与RT（见运行图）"]
  ARB -->|I11：有效参考供 Worker 取用| OUT
```

**图例与边界**：上半 `PA → PM` 是离散动作路径；下半 `ISA/VA → ARB` 是输入源/速度路径。`InputSourceAdapter` 维护的产品源表和 `ControlLeaseArbiter` 授出的内部资源权不是同一个对象；I30 只是投影，不能自动越过 I05。SystemState 的全局 E_STOP 权威在 `state_machine`，Gateway 仅消费镜像。任何错误源/过期包在 Adapter/Arbiter 被拒绝后都不应该改动 RT 当前正常动作。

### 3.4 三种高频周期与 ZOH 为什么不冲突

| 内容 | 周期/数值 | 证据性质 | 作用与边界 |
|---|---:|---|---|
| Collie 策略/Worker | **50 Hz / 20 ms** | 【设计基线】训练 `dt=0.02` | 每 20 ms 调用一次 `step`，不应误当 100 Hz 推理 |
| Worker 计算预算 | **15 ms / 20 ms** | 【设计目标，未测 WCET】 | 迟到结果由 RT 拒绝，不使 RT 等待 |
| `mc_rt` | **200 Hz / 5 ms** | 【设计基线】 | 每 5 ms 复核安全、Epoch、候选和设备状态，并发布正常命令 |
| RT 正常目标更新 | **零阶保持 ZOH** | 【设计基线】 | 同一有效目标可跨多拍重复发布，**不默认做关节插值** |
| 候选到期/最长保持 | **25 ms** | 【设计目标，非永续授权】 | 超期不得继续发布旧正常候选；单独满足还不够，必须过 Guard |
| 本地 Safety | **100 Hz / 10 ms**；Lease **30 ms** | 【设计目标】 | 安全续租与撤销，不取代硬件保护 |
| HAL/驱动 PD | **1 kHz 目标**；watchdog **15 ms 建议** | 【硬件待定】 | 设备可能更快执行内部控制；必须由 HAL 固件/HIL 确认 |
| T1 旧设备对照 | 策略 **100 Hz**；关节约 196 Hz 发布 | 【T1 参考事实】 | 不推断成 Collie 的频率实测或实施能力 |

最简单的频率关系是：**Worker 给出一个目标，RT 在相邻四个 5 ms 拍上尝试发布经重新检查的最新有效目标，HAL/PD 在自己的周期内执行设备侧控制。**“尝试”很重要：Worker 可能在采样后 12–15 ms 才完成，RT 也可能因 25 ms 过期和下一条输出迟到而出现保护间隙。因此不能承诺“每个策略输出恰好四条 HAL 命令”，更不能把 200 Hz 宣称为 200 Hz 推理。

```text
统一设计时轴（示意；不是 Collie 测量波形）
时间 ms：  0     5    10    15    20    25    30    35    40
RT 200Hz： |-----|-----|-----|-----|-----|-----|-----|-----|
Worker：   取s0 → 计算（≤15ms）      取s1 → 计算（≤15ms）
Candidate：              q0                               q1
RT输出：   旧候选/保护 ...          q0（逐拍检查）...过期→保护→q1
```

注意：`25 ms` 只能约束有限时效，**不能证明 `can_exit=READY` 物理上仍可退出**。退出决策的时效校验和“Runner `step` 已成功完成且相位未改变”的判据是两件事。

### 3.5 四把钥匙与额外的产品速度源前置条件

四把钥匙是四种**不同维度**的许可；它们不是四个进程，也不按“先拿到一把就能绕过后几把”的方式工作。

| 检查点 | 主要拥有者 | 对“站起来”的作用 | 失效时的处理 |
|---|---|---|---|
| **Session（身份）** | Gateway/平台身份 | 证明 E01 的请求方有资格发此类请求 | 鉴权失败/会话过期拒绝新动作 |
| **ControlLease（内部资源）** | PolicyManager/ControlLeaseArbiter，RT 镜像 | 为适用的动作/速度 scope 授予排他使用权 | 失租后拒新参考和切换，按动作类型停车/保护 |
| **SafetyLease（本地安全）** | `mc_safety`，RT 每拍校验 | 允许运动类型、限额和本地安全状态 | 过期/撤权即禁止正常输出 |
| **HAL writer（设备写权）** | `device_hal` / OS 特权通道 | 只有当前授权的 RT 才能下发正常设备命令 | 设备拒收/撤权/watchdog 到期，执行硬件合同中的保护 |

**InputSourceLease 是连续速度通道额外的产品前置权。**E03 以来源、优先级 `0–100` 和默认 `1000 ms` 静默窗口管理“谁可发速度”；I05 的 ControlLease 则是 MC 内部对动作/速度资源的排他授权，默认 `500 ms`、续租间隔不大于 `150 ms`，两者不共用同一到期时间。E01 离散站立动作不要求先注册 E03；但它仍受内部资源、安全和设备授权约束。

例如跟随源静默 300 ms，产品 1000 ms 窗口可能尚有效，但最新 E05 速度包可能已经过期，内部 I05 也可能因无新鲜业务依据停止续租。RT 不能等待 1000 ms 才减速；哪怕 InputSourceLease 还存在，也必须按已经批准的制动包络停车。源失联或被 RC 抢占，只改变速度源仲裁，不自动赋予 RC 更高的设备安全权限。

### 3.6 ActionEpoch、系统门控与全局急停

`ActionEpoch` 是 RT 本地单调递增的活动执行代数，不是 Manifest 版本号。旧 Epoch 的候选、旧 `HalCommand` 和等待中返回的 Worker 输出在新 Epoch 提交后必须被拒绝。切换需要准备目标、满足退出条件、具备新候选与安全许可，并与 HAL 的预备/接受合同相匹配。**RT 不同步等待 Worker/HAL**；HAL 设备接受发生在 RT 本地提交之后，新 Epoch 的第一条命令如果被拒绝，只能走保护和撤权，不得悄悄回旧 Epoch。

`SystemState` 是另一套门控：E09 是 `state_machine` 的全局事实；I29 是其在 MC 内的只读镜像。非就绪/过期对应 `NOT_READY`，不应该从 MC 的内部 FSM 推断平台 ACTIVE。全局 E_STOP 唯一权威也在 `state_machine`；`platform Safety` 负责 E10/E11 入口及 E12 迁移请求，`mc_safety` 和 HAL 只负责各自即时保护。急停解除回到 MC `INIT/UNKNOWN`，不自动复用原动作、会话、速度和 Epoch。

**尚未关闭的 P0（切换前硬阻断）**：当前 Worker 会在 `step()` **之前**封存 `can_exit=READY`，随后 `step` 可能挂死 50 ms、产生 NaN/fault 或进入不可打断相位；RT 却仍可能在 25 ms 有效窗中看到看似新鲜的 READY 并提交 Epoch。**“决策未超时”不代表“Runner 最后一次 step 成功、相位还可退出”。**这属于已知竞态，不能写成“已有非阻塞 sealed 邮箱，所以安全”。修复与故障注入验收放在切换模块、接口与横切测试中；本篇不把建议方案冒充现有实现。当前未完成这一 P0 及 HAL/支撑/RT 设备验收，不能上机。

### 3.7 产品接口在哪里，内部字段又在哪里

为了避免出现两份外部 API，本书只允许以下命名顺序：**产品 E 系列 `/robot/...` 为对外事实源 → Gateway Adapter → 内部 I 系列领域对象/IPC。**第三篇是字段唯一解释与校验位置；第4–17章只按 ID 引用它，不重新定义一套消息。

| 产品面 | 主要 E 接口 | Adapter 后对应 | 对外状态/失败 |
|---|---|---|---|
| 离散动作 | E01 SetMcAction、E02 GetMcAction | I01、I07/I09、I22 | 受理≠执行；执行≠物理稳定 |
| 速度/输入源 | E03/E04 Set/Get InputSource、E05 Velocity | I30、I05、I02/I03、I11 | 产品源过期与内部资源失租分开处理 |
| 预设及全身动作 | E07 Preset、E08 Motion | I01、I07/I08/I09 | Overlay mask/资产验证不通过拒绝 |
| 状态 | **E06 McCommonState（唯一对外 MC 状态）** | I22 MotionStatus + I30/任务/感知派生 | 状态未知不猜物理事实 |
| 整机/安全 | E09 SystemState、E10/E11 E-stop、E12 SystemMigrate、E13/E14 安全限制/状态 | I29、I06、I14、I21 | `state_machine` 唯一全局 E_STOP 权威 |

`MotionStatus` 不是第二个产品 Topic；它是内部信息汇聚，Gateway 发布的 `McCommonState` 才是对外状态。产品 `posture/is_fallen/lift_state/held_state/task_info` 若不是 I22 本来就有的字段，Adapter 必须从拥有该事实的估计器、感知或 `task_engine` 派生，并记录有效性，不能在模块章偷偷为 I22 新增字段。数值 `McAction` 只是兼容码，内部 `action_id + Manifest + Graph` 是唯一执行事实源；映射冲突或状态无法反向映射时，不能猜一个兼容数值。

### 3.8 读完第1篇的十个自测问题

1. 哪五个运行主体真正处理 Gateway、Runner、实时发令、本地安全和设备？`task_engine/state_machine` 为什么不算 MC 进程？
2. 一次“站起来”从 `INIT/UNKNOWN` 开始，经 E01、I01、PolicyManager、Registry、Loader、Worker、RT、HAL 到 E06 的 13 步各负责什么？
3. Action、ActionBundle、ActionExecution 和 Runner 的身份分别是什么？谁是静态定义、谁是单次运行？
4. PolicyManager、ActionGraph、Registry 为什么必须同时出现？谁选路径、谁管配置事实？
5. RunnerManifest 与 RunnerSpec、ObsSpec、ActionSpec、AssetRef、GoldenRef、Ownership、Lifecycle 的**包含关系**是什么？它如何引用 RobotDescription 与 Release？
6. 为什么只有 `mc_rt` 拥有正常 HAL 写权？HAL 的 ACK 与设备 watchdog 各验证什么？
7. Session、ControlLease、SafetyLease、HAL writer 四把钥匙各管什么？InputSourceLease 为什么只给速度通道额外加一层产品源门？
8. Worker 50 Hz、RT 200 Hz、设备约 1 kHz 如何同时成立？ZOH 与插值有什么本质区别？为什么不能承诺每个候选恰好被发布四次？
9. ActionEpoch 解决什么旧输出问题？为什么一个未过期的 `can_exit=READY` 仍可能是错误的退出许可？
10. `state_machine`、`platform Safety`、MC SafetyKernel、HAL 和物理急停各在故障时做什么？为什么全局 E_STOP 仍只有一个状态权威？

**第1篇判断边界**：能够回答上述问题，意味着已经把概念、接口和运行路径连在一起；并不意味着产品接口已获正式冻结，也不意味着 50 Hz 的 WCET、候选时效、HAL 看门狗、双足支撑及真实控制模式已通过 HIL。已知 P0 未解决，**不得开展未经批准的真实运动或形态切换**。

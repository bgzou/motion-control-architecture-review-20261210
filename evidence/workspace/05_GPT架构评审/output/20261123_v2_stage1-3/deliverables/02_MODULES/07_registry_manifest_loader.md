# Collie MC 软件架构书｜第2篇 核心模块

# 第7章 Registry、RunnerManifest 与 Loader

> **章内三个对象**：`Registry` 是 Gateway 中的注册与索引服务；`RunnerManifestContract` 是被签名资产锁定的静态合同；`RunnerLoader` 是 Worker 进程中的非实时加载模块。三者放在一章，是因为它们共同回答“某个 Action 应怎样唯一找到一个合法 Runner”，**不是因为它们属于同一进程或一个线程**。  
> **Running Example**：产品入口 E01 收到 T1 兼容数值 `101`，Adapter 将其解析为内部 `quad_stand`；本章回答如何确认这个 `action_id` 有唯一、适配 Collie 的合同和执行实现。兼容 ID 与演示 Action 不代表真实资产已经签发。

## 7.1 一句话职责

**Registry 将 Action 绑定到唯一、可追溯的 Manifest/Release/Factory；RunnerManifestContract 定义 Runner 必须遵守的静态输入输出及生命周期合同；RunnerLoader 在非实时线程内验证、预热并准备 Runner 实例，向编排层报告“可准备/不可准备”，而不是替 RT 执行或发令。**

Loading 不是执行许可。一次 `LoadRunner` 成功，既不代表 ActionGraph 当前有合法路径，也不代表申请者拿到内部 ControlLease，更不代表 HAL 收到或接受过关节命令。把加载准备与实际交接分开，是这个模块组最重要的责任边界。

## 7.2 在总图的位置：C1r / C2m / R0w

下面是第1篇**静态定义面/运行面主图的裁图**，保留相同节点与关系标签，只突出本章的三个落点。黄色边框标出本章，灰色节点是依赖，不是重画一个新架构。

```mermaid
flowchart LR
  subgraph DEF["定义面 C1/C2：编排与合同"]
    direction TB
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
  subgraph RUN["运行面 R0：实例"]
    WORK["R0 Worker + Runner：Loader 在同进程非实时线程"]
  end
  MAN -.->|instantiates：加载后生成 Runner| WORK
  classDef focus fill:#fff2c1,stroke:#ba7a12,stroke-width:3px,color:#1b1b1b
  class REG,MAN,WORK focus
```

“你在这里”的三个位置有意不放在同一框：`REG` 对应 **Registry**，`MAN` 对应 **RunnerManifestContract**，`WORK` 的加载侧对应 **RunnerLoader**。横向表示定义面和运行面的联系；纵向表示 PolicyManager 对 Registry/Graph 的依赖。虚线是静态引用/实例化，不是每 20 ms 从 Manifest 文件发一次 RPC。失败分支是“找不到合法资产 → 不创建可运行实例”，因此不存在绕过签名和预热直接使用模型权重的通道。

## 7.3 做什么、不做什么

| 本章对象 | 做什么 | 不做什么 |
|---|---|---|
| **Registry** | 提供唯一 `action_id`→已锁定的 Action/Manifest/Release/Factory 索引；校验 Graph 节点引用与动作注册一致；把 Loader 需要的只读资产事实交给 I07 准备路径 | 不执行 Runner `step`，不修改活动 Epoch，不从外部 McAction 数值直接猜 C++ 类 |
| **RunnerManifestContract** | 组合并锁定 RunnerSpec、ObsSpec、ActionSpec、AssetRef、GoldenRef、Ownership、Lifecycle 七个子合同；校验 RobotDescription/Release 外部引用；为工厂给出唯一选择依据 | 不拥有 RobotDescription 或 Release，不是运行时 Runner，不独立发布任何关节目标 |
| **RunnerLoader** | 在 Worker 非实时 loader 上校验、预分配、建立 backend 会话、预热及 Golden 比对；向 Gateway 回报 I08；为 Worker 后续调度提供准备好的实例 | 不在 RT 5 ms 线程读盘或分配，不把 I08 READY 等同设备 ACK，不私自发 I18，也不批准危险 Action |

三者和相邻模块的分界是：第5章 PolicyManager **请求**加载和选择；第6章 Graph/Bundle 决定**合法路径和组合**；第8章 Worker/Runner 实例执行 `enter/step/exit`；第13章 RT SwitchCoordinator 决定 **Epoch 是否提交**；第16章 HAL 决定**是否接受设备命令**。

## 7.4 内部设计

### 7.4.1 状态、拥有的数据和唯一选择关系

**Registry 拥有只读索引，不拥有模型运行会话。**发布时建立 `action_id → Action定义 → Manifest ID+版本 → RunnerSpec/AssetRef → factory映射 → 已签发Release` 的一致性索引；ActionGraph 的 `nodes` 是对这些 ID 的引用，不是另一份可以独立发令的动作库。Registry 的活动快照必须跟 Release 一起冻结，不能在 Runner 已运行时通过更新 YAML 将某个 `action_id` 偷换为另一权重。

**RunnerManifestContract 是静态合同容器**，内容如下；这仍是第1篇 Manifest 子树的同一结构，只按本章说明验收责任，不重新定义字段：

| Manifest 拥有的子合同 | 检查什么 | 失败阻断什么 |
|---|---|---|
| `RunnerSpec` | ExecutionKind×BehaviorRole 的 Factory 唯一性、class/backend/ABI、`period_ms=20` 与预算 | 无匹配工厂或频率错不能加载 |
| `ObsSpec` | 每个张量的来源、顺序、单位、坐标、历史、缺失策略与完整行数 | 不能把未知张量作为模型输入 |
| `ActionSpec` | 每个输出维度与规范关节映射、模式、增益/方向、所有权一致 | 不能从模型原始输出猜关节命令 |
| `AssetRef` | 模型/轨迹/内置资源的类别、路径与完整性 | 缺模型、Hash 错或非法 BUILTIN 引用不能加载 |
| `GoldenRef` | 对离线 Golden 数据的只读引用、摘要与兼容版本 | Golden 缺失/不一致不得激活 |
| `Ownership` | 承重/非承重关节 mask、Primary 与 Overlay 的互斥约束 | mask 冲突不能准备 Bundle |
| `Lifecycle` | 进入、退出、完成、故障目标的已批准条件 | 缺必要进入守卫或失败路径不能进入运行 |

Manifest **引用** `RobotDescription`（拓扑、关节正方向、标定、硬件修订）并受外部 `Release` 签发。这里的 “owns ObsSpec/ActionSpec” 指 Manifest 用路径、SHA 和版本**锁定它们作为自身子合同**；不要求把 CSV 全部内嵌成 YAML。`Release.status` 与 Runner 运行时资产状态分开：前者是否准许发布，后者是否加载、可用或活动。`CANDIDATE` 即便通过静态 Schema，也不等于可正常运动。

**Runner 是运行时实例，不是 Manifest 的同义词**。`RunnerLoader` 根据 Manifest 和 Factory 选择构造类与 backend，分配历史/模型会话等资源；接下来由 WorkerScheduler 管理 Runner 的 `enter/step/exit`。Factory 选择必须使用 `(execution_kind, behavior_role) → 唯一 class_id + 允许 backend 集`，不能凭文件路径、动作中文名或优先级推断。对于“四轮 ONNX 行走”，会选择 ONNX×LOCOMOTION 的单一登记实现；WheelDriveRunner 这类名字不是覆盖工厂键的特殊规则。

运行中的 `ActionExecution` 由 PolicyManager 跟踪请求生命周期；`ActionEpoch` 由 RT 持有。Registry 不生成或修改 RT 的活动 Epoch。即使产品兼容动作码相同，两次请求也应该拥有两个执行实例和可追溯的准备结果。

### 7.4.2 一次 `quad_stand` 的正常准备与失败分支

1. Gateway Adapter 通过 E01→I01 解析兼容 ID；PolicyManager 查 Graph 当前合法边，并在 Registry 唯一解析 `quad_stand`。**不存在数值到多个 Manifest 的隐式回退**。
2. Registry 读取冻结的 I24 和 I25，检查 Release、拓扑、标定、RunnerSpec、Factory；失败时给 PolicyManager 明确拒绝，不发“空 Runner”。
3. PolicyManager 经 I07 请求 Worker 的 RunnerLoader 准备；这是一条非实时、有期限的控制接口，不在 RT 线程同步执行。
4. RunnerLoader 逐项验证签名、Hash、Schema、Spec 张量闭合、HAL 模式兼容、内存上界并使用 I26 做 Golden；预热成功后将可用实例交 Worker，I08 回报 Gateway。
5. PolicyManager 可在取得有效 I08 后编排 I09 切换准备。**加载完成只允许进入下一步检查**；目标首候选 I12 必须由第8章运行实例在 I10/I11 输入下计算，不能由 Loader 伪造。
6. 真实切换由第13章 RT 复核 I13/安全许可/HAL 准备，再经 I18 执行；本章到 I08 为止，不以“已加载”宣称 Action 已执行或机器人已站稳。

**失败示例**：如果 `quad_stand` 指向的 Manifest 与机器人关节顺序不一致，Registry/Loader 在 I25 对照时拒绝；如果文件 Hash 正确但模型输出维度和 ActionSpec 不一致，Golden/张量检查拒绝；如果所有离线测试通过但 Release 未 APPROVED，仍不能开放正常运动。如果已有旧 Action 正在有效执行，新的准备失败**不意味着自动停掉旧 Action**；是否允许继续由当前 RT/安全规则决定。

**已知风险**：Worker 在 `step` 前封存 `can_exit=READY` 的 P0 竞态不属于 Loader 能修的故障。`I08=RunnerReady` 与 `I13=退出判据` 是不同的证据，不能用 I08 代替 I13，更不能因为 I08 成功而跳过退出条件。当前 P0 尚未关闭，涉及切换的实机运行禁止放行。

### 7.4.3 进程、线程、周期与内存

| 对象 | 实际位置 | 执行时机 | 内存和实时约束 |
|---|---|---|---|
| Registry | `mc_gateway.registry` / 非实时上下文 | 启动/Release 装载、动作准备查询 | 只读索引快照；不把文件查询放进 RT |
| RunnerManifestContract | **静态资产，不是线程**；Gateway/Loader 共用同一被验证版本 | 发布校验、加载前校验 | 解析与校验发生在非实时路径；已批准版本保持只读 |
| RunnerLoader | `mc_runner_worker.loader` / 非实时线程 | I07 事件驱动，有限准备期限 | 允许有界文件 I/O/预分配/预热；不能和 Worker 50 Hz 执行线程共享未经隔离的可变实例状态 |
| WorkerScheduler/Runner | `mc_runner_worker.step` / 第8章 | **50 Hz/20 ms，预算15 ms【设计】** | 本章仅准备实例；Worker 执行路径固定内存，RT 不等它 |

这里“静态资产”并不代表加载时没有 CPU 工作，而是**Manifest 不拥有执行线程**。模型加载成功后，如果平台 CPU/GPU 资源被热节流，Worker 预算仍可能失效；RT 根据 I12 时效丢弃候选，这不能靠 Loader “上次加载成功”忽略。

## 7.5 上游接口：三个模块分别登记

本节只引用 Stage 1 已批准的 E/I ID。消息字段、单位及失败码的唯一权威在接口篇；表中只说明谁使用这些接口、何时使用以及失败应该由谁处理。

**7.5.1 Registry 的上游**

| ID | 来源/方向 | 传输/时机 | 本模块检查与失败 |
|---|---|---|---|
| **I24** | 签名 Release 资产 → Registry | 只读配置，启动/发布时 | 资产/注册冲突、Release 不可用→不建立可执行索引 |
| **I25** | RobotDescription/Calibration → Registry | 只读配置，启动冻结 | 硬件/标定不兼容→拒绝引用 |

**7.5.2 RunnerManifestContract 的上游**

| ID | 来源/方向 | 传输/时机 | 本模块检查与失败 |
|---|---|---|---|
| **I24** | Release 内 Manifest/ObsSpec/ActionSpec → 合同校验 | 已签名只读资产，加载前 | 子合同缺失、Hash/Schema 不匹配→拒绝 |
| **I25** | 本体与标定 → 合同校验 | 只读配置，启动冻结 | 不允许让 Manifest 改写本体正方向和机械事实 |

**7.5.3 RunnerLoader 的上游**

| ID | 来源/方向 | 传输/时机 | 本模块检查与失败 |
|---|---|---|---|
| **I07** | PolicyManager/Registry → Worker Loader | 有界 IPC，动作准备事件 | 准备超时/重复执行冲突→明确失败 I08，不占 RT |
| **I24** | 已验合同与资产 → Loader | 非实时只读资源 | 模型/轨迹/Spec/Factory 未通过→停止加载 |
| **I25** | RobotDescription/Calibration → Loader | 冻结的设备事实 | topology/方向/标定不兼容→停止加载 |
| **I26** | Golden fixture → Loader | 离线文件/预热或发布验证 | 逐维不一致→禁激活 |

## 7.6 下游接口：三个模块分别登记

**7.6.1 Registry 的下游**

| ID | 目的/方向 | 传输/时机 | 失败后责任 |
|---|---|---|---|
| **I07** | Registry 解析结果经 PolicyManager → Worker Loader | 准备事件；Registry 不独立发第二条 RPC | 未能唯一定位合法 Manifest 时，PolicyManager 不允许发 I07 |

**7.6.2 RunnerManifestContract 的下游**

| ID | 目的/方向 | 传输/时机 | 失败后责任 |
|---|---|---|---|
| **I07** | 合同选择结果成为 Loader 现有准备输入 | 被 I07 引用的冻结资产 | 不合格合同不能随 I07 进入 Worker |
| **I08** | 校验结论影响 Loader 回给 Gateway 的 PrepareResult | 事件回执由 Loader 发，不由合同文件主动发送 | 本合同校验失败映射为 I08 的失败；不伪造 READY |

**7.6.3 RunnerLoader 的下游**

| ID | 目的/方向 | 传输/时机 | 失败后责任 |
|---|---|---|---|
| **I08** | Worker Loader → Gateway/PolicyManager | 事件回执 | 没有有效结果，不允许后续提交准备事务 |
| **I12** | 已加载 Runner 由 WorkerScheduler 在运行时 → RT | **50 Hz 候选，由第8章产生，不是 Loader 自己发布** | Loader 只能交付可运行实例；不能用 I08 假造 I12 |

这些下游表没有新增 IPC：Registry/Manifest 的 I07 是**准备合同中的引用关系**，I08 的唯一实际生产者始终是 Loader，I12 的唯一实际生产者始终是 Worker 运行实例。表格中的“影响”不表示一个新的发布者。

## 7.7 与 MC 框架的连接

| 连接类型 | Stage 1 已批准接口/归属 | 本章遵循的界限 |
|---|---|---|
| 产品 RPC | E01（SetMcAction）、E08（SetMcMotion 预加载）均由第4章 Adapter 处理 | Registry 不暴露新产品 Service，不处理源身份 |
| Gateway 编排 | I01、I07、I08；Graph/Bundle 和资源权由第5/6章控制 | 合同解析不是动作授权，也不替 PolicyManager 决定路径 |
| 模型/本体资产 | I24、I25、I26 | 仅批准且与本体匹配的签名版本可形成正常运动候选 |
| Worker 后继运行 | I10/I11 → Runner → I12/I13（第8–10章） | Loader 不占用 RT 的 5 ms 预算；I13 仍存在 P0 |
| RT/HAL 接管 | I09、I14、I16、I18、I19（第13/15/16章） | I08 准备成功不是 I18 发令授权，更不是 HAL ACK |
| 记录/回放 | I27/I28 由日志/工具模块承担 | Golden 是发布验收证据；黑匣子与 Replay 不是 Loader 的每拍计算环节 |

这里既有“对象关系”（Action 引用 Manifest），又有“具体 IPC”（I07/I08）。前者由 Registry/合同索引实现，不能因为每次逻辑查表都重复定义一个跨进程接口。唯一产品出口仍是 E01/E02/E06 等产品合同；内部 `ActionRequest` 不能绕过 ProductApiAdapter 直接暴露给 App。

## 7.8 关键不变量、失败语义和开放边界

| 关键不变量 | 违规或注入场景 | 必须出现的结果 |
|---|---|---|
| 每个活动 `action_id` 唯一索引到一组已批准静态合同 | 兼容 McAction 数值冲突、Graph 孤立节点、重复 Manifest | CI/加载拒绝，不能按登记顺序任选一个 |
| Manifest 拥有完整七类子合同，Release/RobotDescription 为外部引用 | 缺 ObsSpec 一维、用错误标定、AssetRef Hash 错 | 资产校验 FAIL，不生成可运行 Runner |
| `(ExecutionKind,BehaviorRole)` 工厂确定性 | 四轮 ONNX 同时能被多个类名“合理”匹配 | 不模糊回退，Factory 冲突直接拒绝 |
| Loader 不制造正常关节命令 | 人为令 Loader 给 HAL 发 I18 | 权限拒绝，审计双写/越权行为 |
| 准备、活动、稳定三个状态不可合并 | I08 成功但目标首拍没有/实际支撑未知 | 不进入 RUNNING，不发布物理稳定完成 |
| Release 是不可变的组合资产 | 激活过程中替换某个 CSV 或 ONNX | Hash/Release 不匹配，拒绝使用；不运行中热改 |
| 50 Hz 与模型训练周期一致 | 把 `period_ms=20` 的 Runner 按 10 ms 调用 | 校验器/Worker 调度测试拒绝，不误写成 100 Hz |

**P0 风险不因本章准备成功而消失**：当前 `can_exit=READY` 的生产顺序可让 RT 错误提交。它属于第8/13/21/25章必须修复、必须加入故障注入的上机阻断项。RunnerLoader 只能保证“要进入的实例是完整资产”，不能证明“旧 Runner 此刻可退出”。

## 7.9 配置、资产、测试与验收

| 测试层次 | 具体测试输入 | 通过条件 | 不能证明什么 |
|---|---|---|---|
| **McAction 反漂移 CI** | 外部数值重复、无对应 action_id、Graph 中未知节点、逆向查询映射歧义 | 构建拒绝；每个可开放动作有唯一映射链 | 不证明动作本身平稳、安全 |
| **Registry/Factory CI** | `(kind,role)` 不唯一、backend 越白名单、错误 ABI/版本、未批准 Release | 精确报错，不靠文件名猜测类 | 不证明目标 CPU/GPU 时效 |
| **Manifest/schema 校验** | ObsSpec/ActionSpec 不连续、张量 IO 不闭合、Ownership 冲突、BUILTIN 资产带非法路径 | 校验拒绝，不能留下部分可用记录 | 单纯 JSON Schema 不能覆盖全部跨文件语义 |
| **I25 本体兼容性** | 错拓扑、错方向、错校准、连续轮错误建模 | 加载拒绝且没有设备正常命令 | 不证明真实机械零点测量正确 |
| **I26 Golden** | 同输入按 Manifest 构造 tensor 后与发布 fixture 对比 | 模型、观测、输出、codec 逐维符合已签标准 | 不证明接触、摩擦和真实硬件安全 |
| **I07/I08 准备故障** | 文件丢失、OOM、加载挂死、预热失败、SHA 篡改 | 限时失败；RT 旧活动状态不被错误覆盖 | 不证明 `can_exit` 竞态已修 |
| **发布/回滚** | 签发包缺失、损坏、升级中断 | 不将半套 Release 标可用；回退只能在批准安全状态下进行 | 不证明硬件独立 watchdog |

测试夹具的 16 关节仅用于校验器结构完整性，**不是 Collie 已冻结拓扑**；它不能被转成真实 Release。当前 V1.3 报告中的软件合同/模拟 PASS 不能当成硬件 HIL 证据。目标平台的算力、模型 WCET、真实签名、Factory 与 HAL 能力矩阵的机器文件仍需由责任团队交付和签收。

## 7.10 常见误解：回到“站起来”

1. **“`101` 就是能直接启动站立 Runner 的 ID。”** 不对。它是产品兼容数值对照；内部通过唯一 action_id 查 Graph/Manifest/Release，缺任何签发都拒绝。
2. **“ActionGraph 包含所有 Runner 的代码。”** 不对。Graph 只记录 Action 节点与边；Registry 管资产索引，Worker 才执行 Runner。
3. **“Manifest 就是模型文件，ObsSpec/ActionSpec 是另外两个可选模块。”** 不对。Manifest 是静态合同容器，ObsSpec/ActionSpec 是它锁定的子合同；只有 ONNX 文件不够。
4. **“Loader READY 意味着 RT 可以把电机交给新策略。”** 不对。I08 是准备结果，切换仍须 I09/I12/I13/I14/HAL 条件，且 I13 当前存在 P0。
5. **“Golden 通过代表机器狗能站稳。”** 不对。Golden 证明指定输入输出的部署一致性，不证明支撑、摩擦、力矩包络和机器真实稳定。
6. **“合同、Registry、Loader 在一章，所以同一个进程、同一个循环。”** 不对。Registry 在 Gateway，合同是静态资产，Loader 在 Worker 非实时线程，Runner 才在 50 Hz 线程运行。

**本章进入下一阶段的判断**：已经能根据 `quad_stand` 回答“谁索引、谁签名、谁加载、谁报告、谁真正执行”，也能列出具体的拒绝与 CI 测试；**不表示本章资产已在 Collie 真实硬件上验证，更不表示 P0 已修复或允许上机。**

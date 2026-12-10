# 第2篇 核心模块

# 第6章 ActionGraph 与 ActionBundle

> **本章位置**：C1g：Graph 的合法迁移与 Bundle 的组合约束。本章沿用已确认的 Stage 1 C/R/X 结点编号和接口 E/I 编号；产品接口不在此重新定义字段。

> **Reading Example**：上电 `INIT/UNKNOWN` 后，task_engine 经 E01 申请 `quad_stand`；成功受理不等于站稳。随后 Nav/RC 经 E03/E05 申请有效速度输入，而 Q2B/B2Q、Balance 仍未开放。以下只描述已批准的设计合同，不宣称 Collie 硬件通过。

## 6.1 一句话职责

**ActionGraph 只描述 Action 之间合法的迁移边；ActionBundleResolver 为一次执行确定单个 Primary 和允许的 Overlay slots，并在发布前拒绝关节所有权冲突。**两者是编排的静态定义和组合逻辑，不是设备级安全状态机，更不是某个 Runner 的时间阶段。

## 6.2 在总图的位置（“你在这里”裁图）

本图只截取第1篇同一张静态或运行面主图的有关主节点，保留 **C0/C1/C2/R0/R1** 代码和原有含义。黄色节点为本章焦点；一个 R0w/R0t 框里的多个逻辑模块不是多个线程。

```mermaid
flowchart LR
 subgraph DEF["定义面 C1/C2：第1篇静态主图裁图"]
  PM["C1 PolicyManager"]
  GRAPH["C1 ActionGraph + ActionBundle"]
  MAN["C2 Action + RunnerManifest"]
  PM -->|读合法边/求组合| GRAPH
  GRAPH -.->|引用 Action| MAN
 end
 RT["R0 mc_rt：Snapshot / Arbiter / Switch / Mux / Guard"]
 GRAPH -.->|prepared bundle 由 RT 验证| RT
 classDef focus fill:#fff2c1,stroke:#ba7a12,stroke-width:3px,color:#1b1b1b
 class GRAPH focus
```

**读图三句**：横向表示相邻定义或运行主体的已批准关系；纵向表示一处主节点内部的逻辑职责。实线表示运行数据或定义面读/查，虚线表示引用、实例化或许可（不是同步调用）；旁路保护不参与普通 Action 切换。失败时本章只拒绝/失效自己的结果，后继 RT/HAL 仍按自身设备安全合同保护。

## 6.3 做什么／不做什么

| 本章逻辑模块 | 负责 | 明确不负责 |
| --- | --- | --- |
| ActionGraph | 维护节点为 Action ID、边为 guard/成本/超时的只读图；向 PolicyManager 提供合法路径。 | 不包含 INIT、DAMPING、SAFE_HOLD、ESTOP 等安全态节点；不直接驱动关节。 |
| ActionBundleResolver | 生成 Primary + Overlay 组合、声明所有权 mask 和允许窗口；约束主动作退出时 Overlay 的撤销。 | 不让两个 Runner 同时拥有承重关节，不在同关节上做“最后一个消息生效”。 |


## 6.4 内部设计

### 6.4.1 状态与数据所有权

| 逻辑模块 | 本模块拥有的数据、只读引用与生命周期 |
| --- | --- |
| ActionGraph | Release 冻结的 nodes、edges、guard 引用、超时及 fail target（后者是安全路由，非节点）。 |
| ActionBundleResolver | ActionBundle 的 primary/overlay/slot/owns_mask 及与有效 form 的组合资格。 |


### 6.4.2 正常运行路径（同一个“站起来”示例）

1. `quad_stand` 从已验证的初始状态进入时，PolicyManager 只能沿当前 Graph 的合法边准备；兼容 McAction.value 只经适配表翻成 Graph 节点，不产生第二张图。

2. 在四足稳定站立时，如果 E07 预设头部动作与主 Runner 关节 mask 完全不交，才可以形成包含 Overlay 的新 Bundle，并由 I09 在 RT 原子切换。

3. 从 `quad_drive` 变形到 `q2b`，Graph 可以规划 Stop→Transition，但目标 Release 未批准、支撑未知或安全态不允许时，该边运行上不开放。

### 6.4.3 失败路径与隔离边界

1. Graph 指向未登记 Action、无超时边、引用未知 guard，加载阶段即拒绝整份 Graph；不能靠运行时猜默认行为。

2. 若 primary/overlay mask 重叠，Bundle 在准备阶段就失效；RT 第14章仍逐拍复核，并不是只检查一次。

3. 主策略要退出时必须先停止新增 Overlay、确认其退出/中性状态；超时进入已批准的保护路径。安全抢占永远不需要先走 Graph 普通边。

### 6.4.4 线程、周期与内存

| 职责 | 真实位置 | 周期/时效 | 内存及故障隔离 |
| --- | --- | --- | --- |
| ActionGraph | mc_gateway 只读配置/编排 | Release 装载时构造，运行时查询 | 只读图；无每拍独立线程。 |
| ActionBundleResolver | mc_gateway.orchestrator | I01 请求/组合切换时 | 有界 mask 和预备事务，不持有 HAL writer。 |

**时序证据等级**：Collie 50 Hz Worker/20 ms、15 ms 预算，200 Hz RT/5 ms、ZOH、25 ms 候选与退出决策年龄、100 Hz Safety/30 ms Lease、HAL 独立 watchdog 建议 15 ms，均是【设计/建议】。未提供 Collie 真机 WCET 或独立驱动器 HIL 波形；T1 100 Hz 只能作另外平台的对照。

## 6.5 上游接口（逐模块子表）

**6.5.1 ActionGraph 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I24](../03_INTERFACES.md#i24) | RunnerManifest/ObsSpec/ActionSpec | Release → Registry/Loader | 签名只读资产 | 使用既有合同的输入/证据；启动/发布时。失败：SHA/spec/schema/后端不符拒绝。 |

**6.5.3 ActionBundleResolver 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I01](../03_INTERFACES.md#i01) | ActionRequest / SetBehavior（领域请求） | Gateway.Adapter → PolicyManager | 内部定长RPC/队列 | 使用既有合同的输入/证据；事件；外部timeout_ms转内部deadline_ns。失败：Session/ACL/lease/Graph不通过拒绝。 |
| [I24](../03_INTERFACES.md#i24) | RunnerManifest/ObsSpec/ActionSpec | Release → Registry/Loader | 签名只读资产 | 使用既有合同的输入/证据；启动/发布时。失败：SHA/spec/schema/后端不符拒绝。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 6.6 下游接口（逐模块子表）

**6.6.1 ActionGraph 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I09](../03_INTERFACES.md#i09) | PreparedSwitch/Bundle | PolicyManager → RT | RT控制邮箱 | 借此合同发布或影响后继模块；事件、绝对deadline_ns。失败：Graph/mask/新候选不符不提交。 |

**6.6.3 ActionBundleResolver 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I09](../03_INTERFACES.md#i09) | PreparedSwitch/Bundle | PolicyManager → RT | RT控制邮箱 | 借此合同发布或影响后继模块；事件、绝对deadline_ns。失败：Graph/mask/新候选不符不提交。 |
| [I07](../03_INTERFACES.md#i07) | PrepareAction/LoadRunner | PolicyManager/Registry → Worker Loader | 有界IPC | 借此合同发布或影响后继模块；事件、准备期限。失败：schema/hash/asset错误拒绝加载。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 6.7 与 MC 框架的连接

| 框架切面 | 只引用既有 E/I ID | 本章遵守的合同 |
| --- | --- | --- |
| 注册表和合同 | I24/I25 | Graph 节点引用 Action，Bundle 校验 owns_mask，不复制 ID 映射。 |
| 切换准备 | I01/I07/I09 | PM 解析路径并请求准备；图本身不写关节。 |

**接口事实源**：第3篇 `03_INTERFACES.md` 对所有 ID 的生产者、消费者、数据字段、单位、超时、拒绝和权威源作一次定义。模块表只给参与责任；不在模块章新增 RPC、消息或字段。不允许以“同章”“同进程”为理由绕过已经分配好的边界。

## 6.8 关键不变量、失败模式与审核阻断

| 不可破坏的不变量 | 典型故障注入 | 必须发生的结果 |
| --- | --- | --- |
| Graph 节点仅 Action | 把 SAFE_HOLD 追加到 nodes | schema/CI 拒绝，安全路线单独实施。 |
| 唯一 Graph | 复制 T1 两套 actions_transfer/action_ruler 成两个可执行图 | 构建失败，运行只读一份已签发图。 |
| 组合的每个关节只有一个拥有者 | primary_mask 与 overlay_mask 相交 | Bundle 无法准备；RT 仍二次拒绝。 |
| 不能动态静默增 mask | 运行中 Overlay 直接改写 mask | 必须有新的 Bundle/epoch 事务。 |
| 边的合法性不等于物理可行 | Graph q2b guard 编码成功即开放实机 | 缺批准资产/净空/支撑仍禁止切换。 |

**P0 上机阻断仍有效**：当前 V1.3 的 `can_exit` 在 `step()` 前封存 `READY`，然后模型可能挂死、NaN 或推进到不可中断 phase；RT 仍可能使用 25 ms 内的旧判断提交新 Epoch。本章没有修改该代码或协议，故不能把“已设计保护”说成“切换已安全”。涉及转态/动态平衡/实机运行的批准必须先关闭 P0，并在真实设备上分别验证 HAL/Safety 保护。

## 6.9 配置、资产、测试与证据

| 测试切面 | 输入/注入 | 通过条件或不能声称 |
| --- | --- | --- |
| 图结构 | 非法边、未知节点、重复节点、循环与超时 | 错误 Graph 不能进入 Release。 |
| 路径和开放边 | 已开放边/关闭边/guard WAIT/REFUSE/时间到期 | 可解释拒绝和 fallback，安全态不混入图。 |
| Mask 组合 | Primary+2 Overlay、重叠、缺 owner、动态切换 | 零冲突接受；未覆盖关节显式安全处置。 |
| McAction 兼容 | 数值重复、映射到非 Graph 节点 | CI 对应唯一 action_id、Manifest 和图节点。 |

**验收级别**：Schema、CI、Golden 和 SIL 只能证明软件合同；驱动器独立 watchdog、实时截止、真实摩擦/支撑、急停停止方式需设备 HIL/实际签发证据。资产示例中任何非 Collie 16 关节夹具均不可用于真实关节发令。

## 6.10 常见误解：回到 Running Example

1. “ActionBundle 是从准备到执行的阶段。”——它是 Primary+Overlay 的组合；时间阶段属于 Runner/切换事务。

2. “Graph 包含安全急停节点就更统一。”——硬件急停和 SafetyKernel 永远旁路普通动作图。

3. “外部 McAction=101 直接决定下一个 Runner。”——数值先查兼容表和唯一 Registry，再按 Graph 与 Bundle 验证。

4. “Overlay 只是往主输出上加一个数组。”——必须逐关节所有权互斥；否则有两个控制器争同一电机。

**本章收口**：读者应能在 `quad_stand` 请求中指出本章实际位置、上游及下游 E/I ID、失败导致哪个“正常运动不准入”结果，并能说明为何这仍不构成实机批准。

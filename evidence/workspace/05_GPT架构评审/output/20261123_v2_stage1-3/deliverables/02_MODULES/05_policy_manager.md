# 第2篇 核心模块

# 第5章 PolicyManager

> **本章位置**：C1p：PolicyManager + 内部 ControlLeaseArbiter。本章沿用已确认的 Stage 1 C/R/X 结点编号和接口 E/I 编号；产品接口不在此重新定义字段。

> **Reading Example**：上电 `INIT/UNKNOWN` 后，task_engine 经 E01 申请 `quad_stand`；成功受理不等于站稳。随后 Nav/RC 经 E03/E05 申请有效速度输入，而 Q2B/B2Q、Balance 仍未开放。以下只描述已批准的设计合同，不宣称 Collie 硬件通过。

## 5.1 一句话职责

**PolicyManager 将一个已授权的离散 Action 请求编排为合法、可准备的 ActionExecution；ControlLeaseArbiter 负责 MC 运动资源的排他使用。**两者位于 mc_gateway 的非实时编排职责内，不代替平台 task_engine 的任务焦点仲裁，也绝不直接修改 RT ActionEpoch。

## 5.2 在总图的位置（“你在这里”裁图）

本图只截取第1篇同一张静态或运行面主图的有关主节点，保留 **C0/C1/C2/R0/R1** 代码和原有含义。黄色节点为本章焦点；一个 R0w/R0t 框里的多个逻辑模块不是多个线程。

```mermaid
flowchart LR
 subgraph DEF["定义面 C1/C2：第1篇静态主图裁图"]
  PM["C1 PolicyManager"]
  GRAPH["C1 ActionGraph + ActionBundle"]
  REG["C1 Registry"]
  MAN["C2 Action + RunnerManifest"]
  PM -->|读合法边/求组合| GRAPH
  PM -->|查 ID 和资产| REG
  REG -.->|引用 Manifest| MAN
 end
 RT["R0 mc_rt：Snapshot / Arbiter / Switch / Mux / Guard"]
 GRAPH -.->|prepared bundle 由 RT 验证| RT
 classDef focus fill:#fff2c1,stroke:#ba7a12,stroke-width:3px,color:#1b1b1b
 class PM focus
```

**读图三句**：横向表示相邻定义或运行主体的已批准关系；纵向表示一处主节点内部的逻辑职责。实线表示运行数据或定义面读/查，虚线表示引用、实例化或许可（不是同步调用）；旁路保护不参与普通 Action 切换。失败时本章只拒绝/失效自己的结果，后继 RT/HAL 仍按自身设备安全合同保护。

## 5.3 做什么／不做什么

| 本章逻辑模块 | 负责 | 明确不负责 |
| --- | --- | --- |
| PolicyManager | 将 I01 的目标 Action 交 Graph 规划、Registry 唯一解析、准备 Bundle 与 I07/I09 事务；按 I08 更新 ActionExecution 业务期。 | 不直接计算观测/关节，不做业务长任务排程，不以 I08 READY 决定 HAL 切换。 |
| ControlLeaseArbiter | 在资源 scope 上授予独占 I05；处理抢占、续租、撤权和过期，并与产品 I30 的速度来源条件区分。 | 不管理 E03 的产品 source 表、不按 priority 绕过 SafetyLease、不可撤销硬件急停。 |


## 5.4 内部设计

### 5.4.1 状态与数据所有权

| 逻辑模块 | 本模块拥有的数据、只读引用与生命周期 |
| --- | --- |
| PolicyManager | ActionExecution 的 request/execution、当前准备事务、目标 Bundle、Graph 路径、阶段/期限、取消与错误原因。 |
| ControlLeaseArbiter | 每 scope 当前 owner、lease 状态及单调 seq，建立 I05 固定只读镜像。 |


### 5.4.2 正常运行路径（同一个“站起来”示例）

1. task_engine 经 E01→I01 请求 `quad_stand`。PolicyManager 查 I24 的已冻结 Action/Manifest 和唯一 ActionGraph，确认当前系统门/内部资源权许可。

2. 它对目标 Action 求合法迁移与 Primary/Overlay 组合，请求 I07 Loader；I08 返回可用仅表示下一步可以准备 I09。

3. 在当前 Action 可退出、目标候选与 HAL 准备成立前，原 ActionEpoch 保持 RT 原值；PolicyManager 记录 WAIT_EXIT，不强令其立刻加一。

### 5.4.3 失败路径与隔离边界

1. 若当前动作不允许退出、目标未批准或 Graph 不存在边，明确拒绝/等待/按超时转保护；不能擅自变更 RobotDescription、路径或保护状态。

2. 高优先资源请求可发起撤旧 I05，但必须先经有界停车/保护确认；不允许先给新 owner 再让两个来源同时发速度。

3. `ActionExecution` 只描述业务执行状态；收到 I08 失败时保留旧 Action（若安全有效），并把可恢复/不可恢复原因交 I23，不用“重新试一遍”直接绕过权限。

### 5.4.4 线程、周期与内存

| 职责 | 真实位置 | 周期/时效 | 内存及故障隔离 |
| --- | --- | --- | --- |
| PolicyManager | mc_gateway.orchestrator 非RT | I01/I08/I23 事件驱动 | 事务/注册表只读快照；无强制 5 ms 截止。 |
| ControlLeaseArbiter | 同 Gateway 非RT | 设计 TTL500 ms、续租≤150 ms | I05 一次写入可读镜像，RT 每 5 ms只读并自判过期。 |

**时序证据等级**：Collie 50 Hz Worker/20 ms、15 ms 预算，200 Hz RT/5 ms、ZOH、25 ms 候选与退出决策年龄、100 Hz Safety/30 ms Lease、HAL 独立 watchdog 建议 15 ms，均是【设计/建议】。未提供 Collie 真机 WCET 或独立驱动器 HIL 波形；T1 100 Hz 只能作另外平台的对照。

## 5.5 上游接口（逐模块子表）

**5.5.1 PolicyManager 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I01](../03_INTERFACES.md#i01) | ActionRequest / SetBehavior（领域请求） | Gateway.Adapter → PolicyManager | 内部定长RPC/队列 | 使用既有合同的输入/证据；事件；外部timeout_ms转内部deadline_ns。失败：Session/ACL/lease/Graph不通过拒绝。 |
| [I05](../03_INTERFACES.md#i05) | ControlLease（内部资源独占） | Gateway Arbiter → RT只读镜像 | 特权IPC/只读SHM | 使用既有合同的输入/证据；TTL500ms/续租≤150ms【设计】。失败：撤旧资源权/过期保护，不等同I30。 |
| [I24](../03_INTERFACES.md#i24) | RunnerManifest/ObsSpec/ActionSpec | Release → Registry/Loader | 签名只读资产 | 使用既有合同的输入/证据；启动/发布时。失败：SHA/spec/schema/后端不符拒绝。 |

**5.5.3 ControlLeaseArbiter 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I30](../03_INTERFACES.md#i30) | InputSourceLeaseMirror（新增产品源表内部投影） | Gateway.InputSourceAdapter → RT Arbiter/ControlLeaseArbiter | 只读固定IPC | 使用既有合同的输入/证据；E03操作+有效velocity续源狗，默认1000ms。失败：失源移除当前优先级并要求I05撤权。 |
| [I04](../03_INTERFACES.md#i04) | Session/身份令牌 | 平台身份/SessionMgr → Gateway | 可信RPC | 使用既有合同的输入/证据；建立/续期/撤销。失败：过期拒新动作。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 5.6 下游接口（逐模块子表）

**5.6.1 PolicyManager 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I07](../03_INTERFACES.md#i07) | PrepareAction/LoadRunner | PolicyManager/Registry → Worker Loader | 有界IPC | 借此合同发布或影响后继模块；事件、准备期限。失败：schema/hash/asset错误拒绝加载。 |
| [I09](../03_INTERFACES.md#i09) | PreparedSwitch/Bundle | PolicyManager → RT | RT控制邮箱 | 只产生 prepared switch，RT 才提交 Epoch。；事件、绝对deadline_ns。失败：Graph/mask/新候选不符不提交。 |

**5.6.3 ControlLeaseArbiter 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I05](../03_INTERFACES.md#i05) | ControlLease（内部资源独占） | Gateway Arbiter → RT只读镜像 | 特权IPC/只读SHM | 唯一内部运动资源租约裁决，不把产品 E03 当作已授 ControlLease。；TTL500ms/续租≤150ms【设计】。失败：撤旧资源权/过期保护，不等同I30。 |
| [I09](../03_INTERFACES.md#i09) | PreparedSwitch/Bundle | PolicyManager → RT | RT控制邮箱 | 借此合同发布或影响后继模块；事件、绝对deadline_ns。失败：Graph/mask/新候选不符不提交。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 5.7 与 MC 框架的连接

| 框架切面 | 只引用既有 E/I ID | 本章遵守的合同 |
| --- | --- | --- |
| 离散动作请求 | I01/I04/I29 | PM 只处理已授权、系统态允许的目标 Action。 |
| 合同/准备 | I24/I07/I08/I09 | Graph/Registry/Loader 冻结目标，RT 才决定提交。 |
| 资源租约 | I05/I30 | 500/150ms 的内部租约与 1000ms 产品源表隔离。 |

**接口事实源**：第3篇 `03_INTERFACES.md` 对所有 ID 的生产者、消费者、数据字段、单位、超时、拒绝和权威源作一次定义。模块表只给参与责任；不在模块章新增 RPC、消息或字段。不允许以“同章”“同进程”为理由绕过已经分配好的边界。

## 5.8 关键不变量、失败模式与审核阻断

| 不可破坏的不变量 | 典型故障注入 | 必须发生的结果 |
| --- | --- | --- |
| 任务与动作仲裁分层 | PM 重新决定 task_engine 已拒绝的任务 | 必须拒绝，不得越过 E01 源和系统门。 |
| ActionGraph 独一 | PM 使用单独的 action_ruler 映射避开 Graph | CI 失败；只读唯一 Graph 决策。 |
| 资源 lease 独占 | 两个来源同 scope 同时 I05 GRANTED | 进入强制撤旧/保护，禁止双授权。 |
| 只有 RT 可提交 Epoch | PM 将 PREPARING 视为完成并增加 epoch | 保留旧 RT 状态并记录失败。 |
| 加载不等于运动 | I08 READY 之后立刻回报站稳 | E06 只能来自实际 I22。 |

**P0 上机阻断仍有效**：当前 V1.3 的 `can_exit` 在 `step()` 前封存 `READY`，然后模型可能挂死、NaN 或推进到不可中断 phase；RT 仍可能使用 25 ms 内的旧判断提交新 Epoch。本章没有修改该代码或协议，故不能把“已设计保护”说成“切换已安全”。涉及转态/动态平衡/实机运行的批准必须先关闭 P0，并在真实设备上分别验证 HAL/Safety 保护。

## 5.9 配置、资产、测试与证据

| 测试切面 | 输入/注入 | 通过条件或不能声称 |
| --- | --- | --- |
| Graph 路由 | 合法/非法边、环/孤立节点、超时 | 每个开放边/禁止边有独立结果。 |
| 租约交接 | 抢占、过期、重启、乱序续租、同 scope 并发 | 零双 owner、无旧 lease 续权。 |
| 准备事务 | I07 超时、I08 失败、I09 排队满 | 原活动 Epoch 不受未完成事务影响。 |
| 业务状态 | 受理、准备、切换、稳定与取消的事件序列 | 状态可通过 E02/E06 重建，不把 ACCEPTED 当完成。 |

**验收级别**：Schema、CI、Golden 和 SIL 只能证明软件合同；驱动器独立 watchdog、实时截止、真实摩擦/支撑、急停停止方式需设备 HIL/实际签发证据。资产示例中任何非 Collie 16 关节夹具均不可用于真实关节发令。

## 5.10 常见误解：回到 Running Example

1. “PM 决定机器人现在应该做什么任务。”——任务优先级和焦点在 task_engine，PM 只编排已授权动作。

2. “ControlLease 就是 E03 InputSourceLease。”——前者控制内部运动 scope，后者是产品速度源登记；站起来不需先占 E03。

3. “Graph 走通就能变形。”——Q2B/B2Q 仍 DISABLED，缺支撑、Release、Safety 等准入不能进。

4. “PolicyManager 写 Epoch 就最简单。”——RT 是唯一当前 Epoch 的权威，PM 只发准备事务。

**本章收口**：读者应能在 `quad_stand` 请求中指出本章实际位置、上游及下游 E/I ID、失败导致哪个“正常运动不准入”结果，并能说明为何这仍不构成实机批准。

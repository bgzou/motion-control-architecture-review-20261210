# 评审意见：GPT《Collie MC Service 架构设计 V1.0》（D0–D16）

**评审对象**：`Collie_MC_Architecture_6Parts.zip`（6 部分 + 全文拼接版，2026-11-22）
**评审依据**：`05_GPT架构评审/PROMPT_FOR_GPT.md`、GitHub 输入包、T1 证据分级
**评审结论**：**这是一份质量明显高于“AI 泛泛而谈”的架构设计稿，可以作为下一轮评审基线；但不能作为代码冻结或实机安全批准基线。**
**综合评分**：**87/100**（GPT 自评 95，偏乐观约 8 分）
**一句话**：抽象收得很漂亮，安全与接口的“意识”很强；主要扣分不在想法，而在**若干跨文档不一致、`can_exit` 的执行位置、启动安全态、HAL 合同缺失**这些会直接影响实现的细节。

---

## 1. 交付符合度：几乎没有漏项

| Prompt 要求 | 实际交付 | 判定 |
|---|---|---|
| D0–D16 全覆盖 | D0–D16 全部有实质章节 | ✅ |
| 14 个必须裁决的问题 | D13.2 逐项给出决策/理由/替代/代价/切换/验证 | ✅ |
| 至少 12 张 Mermaid | **31 张**（上下文、进程、模块、部署、类图、状态机、时序） | ✅ 超额 |
| C++ 伪代码 | **8 段**（`IRunner`、`step/enter/can_exit`、`SwitchCoordinator`、`ActionCodec`、`InferenceBackend` 等） | ✅ |
| 至少 5 个 Runner 接口卡 | **8 类 Runner** 全给接口卡 | ✅ 超额 |
| 至少 3 条时序图 | 四轮单拍、Q2B/B2Q、切换中急停，另有推理/启动/双跑 | ✅ 超额 |
| 至少 8 类故障 | 10 类危害 + 12 条 FMEA + **8 个故障逐步走查** | ✅ 超额 |
| 至少 12 条 ADR | **16 条** | ✅ |
| 至少 10 条风险 | **16 条** | ✅ |
| 20 项决策者 checklist | 20 项，含“不过的风险” | ✅ |
| 评分 rubric + 自评 | 有，自评 95 | ✅ |
| 事实/假设/建议/待定 | 全文使用 `【事实 E#/R#/I#/P#/X#】` 等标记 | ✅，但密度不均衡 |

体量：全文 **123,724 字符 / 2,777 行**；六部分分别 421、579、382、356、695、319 行。它不是“只给提纲”，每一节都有表、图、接口或判据。

**加分项**：Part 1 开头明确写了“已读哪些、未逐行审校、HTML 未逐图核查、选读未全读”，没有假装读过全部输入。这在 AI 生成物里很少见，值得保留。

---

## 2. 写得好的地方

### 2.1 真正统一了两套候选抽象

输入里最大的张力是：`IRunner + ActionBundle`（Runner 中心）与 `Behavior + CONTINUOUS/ONE_SHOT + Scope`（简化交付）互相打架。

GPT 没有二选一，而是给出：

> **Behavior（对外能力）→ Action（配置化执行定义）→ ActionBundle（Primary + Overlay + Ownership）→ Runner（内部执行单元）**

并明确：

- `Scope` 只是 `JointGroup` 的配置别名，最终以 **Ownership bitmask** 为准；
- 五类行为（连续、一次性、过渡、叠加、安全）都能用一套 schema 表达；
- 安全动作不是普通 Action，不能由业务请求；
- `TransitionRunner` 独立，不能用两份权重线性插值。

这是整份文档最有价值的一页。它把“产品语言”和“执行语言”分开了，后面所有接口、配置、测试都能挂在这条主线上。

### 2.2 单一关节出口 + Epoch 原子移交，写得比输入更严谨

- `mc_rt` 是唯一正常 HAL 写入者；
- 切换采用 `PREPARING → WAIT_EXIT → ENTERING → 原子提交 Epoch → TRANSITIONING → STABILIZING → RUNNING`；
- 旧 Runner 的 `can_exit` 只代表“可交出”，目标 `enter` 只代表“可准备首帧”，**两者都不等于接管完成**；
- 提交后旧 Epoch 永久失效，迟到候选拒绝；
- `switch_ready` 被严格定义为“物理稳定 + 无切换事务 + 安全允许 + can_exit READY + overlay 满足退出”，不是“动作完成”的同义词。

这部分直接回应了“一个关节出口、一套策略契约、一条可回放链路、一条不依赖推理的安全路径”四个核心要求。

### 2.3 安全成熟度明显高于一般架构稿

- 明确说 **不能承诺软件一定防跌倒**；`SAFE_HOLD` 只在有验证支撑时可用；双足失姿态反馈可能只能 DAMPING；
- 安全链分层：平台安全 → SafetyKernel/Lease → OutputGuard → HAL 看门狗 → 驱动器 → 硬件急停；
- 区分“逻辑独立、调度独立、硬件独立”，并明确 **没有第三方认证就不能标 PL d/SIL 2**；
- 8 个故障走查（推理挂死、反馈过期、NaN、Q2B 中急停、双足失稳、断流、越权、模型加载失败）都落到“谁检测、谁反应、谁兜底、验收什么”；
- `SafetyLease` 30 ms、HAL watchdog 15 ms 都标成“建议初值，需实测”，没有伪造成 T1/Collie 实测。

这是这份文档最可信的部分。

### 2.4 数据合同与资产交付思路正确

- `ObsSpec` 逐维：source/unit/frame/offset/scale/clip/filter/history/missing_policy；
- `ActionSpec` 逐维：mode/scale/default/gain/activation/limit；
- `RunnerManifest` + JSON Schema + SHA + `release.status`；
- `RobotDescription` 只定义一次关节方向/零点/限位，避免每个 Runner 复制；
- Golden Fixture + 黑匣子 + 三种 Replay（纯数据重算 / 锁定 raw 输出 / 端到端时序）。

这套东西比“交一个 ONNX + obs_nums”强一个量级，能真正检出关节顺序、历史帧、滤波、尺度错位。

### 2.5 配置/发布/测试/网络安全都有“可验收”的意识

- 四级配置：本体 / 系统 / Action / 策略；
- A/B 完整 release、签名、SHA、双槽回滚；
- 测试金字塔：Unit → Golden → Graph 全边 → Fault → HIL → 真机开放边；
- 每条真机边有开放记录与签收人；
- STRIDE 威胁表、mTLS/ACL/seq/nonce/签名资产/调试接口物理授权；
- 20 项 checklist 直接给非软件背景决策者用。

---

## 3. 关键问题（按优先级）

### P0-1 `can_exit` 到底在哪执行？与 5 ms RT 截止有冲突

文档里有两处说法：

- D3.1 表：`can_exit()` 允许在 **Worker 控制线程**调用；
- D4.5 时序：`RT->>W: request can_exit(old)`，然后 `W-->>RT: READY/WAIT/REFUSE`。

如果 RT 同步等 Worker 返回，**RT 就可能被 Worker 阻塞**，违反“RT 不等待推理/不阻塞”的核心约束；如果是异步预计算，文档没有定义“决策的新鲜度、快照序号、截止时间、WAIT 的 retry 语义”。

**建议**：二选一并在全文统一：

- **方案 A（推荐）**：`can_exit` 是 RT 本地纯函数，只读 `RobotStateSnapshot` + `RunnerManifest` 的退出阈值，不调用 Worker；Worker 只提供静态阈值。
- **方案 B**：Worker 每拍预计算 `ExitDecision`，带 `snapshot_seq/deadline`，RT 只消费“当前拍已封存”的决策；过期则视为 `WAIT`，绝不同步等。

无论哪种，都要在 `ExitDecision` 里补 `snapshot_seq` 和 `valid_until_ns`，并在 D4.5 时序里画出“RT 不阻塞”的路径。

### P0-2 启动默认 `SAFE_HOLD`，但 `SAFE_HOLD` 又要求“已验证支撑”

D2.4 状态机从 `[*] --> SAFE_HOLD`，但表里写 `SAFE_HOLD` **只在有验证过的支撑与反馈条件时使用**。机器人刚上电时恰恰不知道支撑/姿态，这两个说法矛盾。

**建议**：增加 `INIT/UNKNOWN` 状态：

```text
[*] → INIT（输出 disabled / 低能量 / 由 HAL 决定）
INIT → DAMPING：支撑未知或反馈不完整
INIT → SAFE_HOLD：支撑/姿态/反馈已确认
```

并把 D7.5 的启动顺序改成“HAL 安全态 → Safety INIT → 支撑确认 → 才允许 SAFE_HOLD/NORMAL”。否则实现者很可能在未知姿态直接输出“保持”，这是危险的。

### P0-3 HAL 合同缺失：只有字段，没有握手/确认/拒收状态机

文档反复说“HAL 看门狗”“HAL 可拒收”“唯一 writer”，但 D6 只给了 `JointTargetArray` 字段，没有：

- HAL 如何 ack？`seq` 如何前进？拒收时回什么？
- HAL watchdog 的握手/喂狗协议是什么？
- `mc_rt` 如何知道 HAL 已接管/已进入保护？
- 旧 writer 撤权、新 writer 接管的原子步骤是什么？
- 命令 `deadline` 由谁检查，超时后 HAL 进入哪个状态？

这是“单一出口”能否落地的关键。**建议新增一份 `HAL_CONTRACT.md`**：状态机 + 时序图 + `seq/ack/reject/watchdog` 字段 + 错误码 + 双写注入测试。没有它，D1/D6/D8 的很多承诺无法验收。

### P0-4 跨文档 schema/命名不一致（会直接导致代码生成和测试漂移）

已发现的具体点：

| 不一致 | 位置 A | 位置 B | 影响 |
|---|---|---|---|
| `action_graph` 根字段 | Part 2 用 `actions:` | Part 5 用 `nodes:` | 校验器/生成器二选一，必有一边解析失败 |
| 请求超时字段 | D6 `RequestHeader.timeout_ms` | D6 表 `deadline_ms` | 客户端/服务端对“超时”和“截止”理解不同 |
| `MotionStatus` 字段集 | D4 表含 `effective_velocity/safety_state/ages/release_hash` | D6 C++ struct 只有子集 | IDL 生成后字段缺失，HMI/任务侧拿不到 |
| `ActionSpec.sign` | D5 定义 `sign` | D5 `ActionCodec` 伪代码未使用 | 方向契约到底由 codec 还是 HAL 执行，存在双算/漏算风险 |
| 资产状态 | D4 `DISABLED/BROKEN/AVAILABLE/ACTIVE` | D9 `release.status=DISABLED/CANDIDATE/APPROVED` | “BROKEN” 与 “CANDIDATE” 不是同一维度，容易混用 |
| 黑匣子容量 | D8.4 `64 MiB` | D10.1 `128 MiB` | 容量预算/回放时长对不上 |

**建议**：指定**唯一 schema 源**（建议 `proto/` + JSON Schema），所有文档从它生成；在 CI 里加“文档示例必须通过 schema 校验”。这批问题不修，V1.1 不应该进入编码。

### P1-1 Runner 分类维度混了：实现机制 vs 行为角色

`RlLocomotionRunner`（RL 实现）、`WheelDriveRunner`（轮驱行为，可能经典也可能 ONNX）、`BalanceRunner`（平衡行为，通常 RL/WBC）三者不在一个维度上。文档一边说 `WheelDriveRunner` 可用经典或 ONNX，一边又保留 `RlLocomotionRunner`，实现者会问：“四轮 RL 策略到底注册成哪个类？”

**建议**：拆成两个维度：

- **执行机制**：`OnnxRunner` / `ClassicalRunner` / `PlaybackRunner` / `CompositeRunner`；
- **行为角色**：`Locomotion` / `Transition` / `Balance` / `Pose` / `Recovery` / `Overlay`。

或者明确规则：`WheelDriveRunner` 是行为角色，内部持有一个 `InferenceBackend` 或 `ClassicalController`；`RlLocomotionRunner` 只是它的一个实现变体，不再作为并列的八类之一。

### P1-2 `mc_safety` 的 FIFO 优先级低于 RT，可能被“安全饿死”

D8.1 表：HAL `FIFO 95`、RT `FIFO 90`、Safety `FIFO 88`。如果它们共享核或 RT 长时间占核，Safety 可能延迟续租，导致 RT 频繁失租停车——这是“fail-safe 但可用性差”；更糟的是安全监控本身被饿死。

**建议**：要么把 Safety 放到独立核并明确“优先级不参与比较”，要么把 Safety 提到不低于 RT；并在 D8 加一条“Safety 续租抖动/失租率”的验收指标。

### P1-3 控制模式切换（位置↔速度↔力矩）没有 bump-less 设计

`OutputGuard` 检查 mode/gain，但没有定义：

- 从 POSITION 切 VELOCITY/TORQUE 时，如何避免力矩跳变？
- 增益 `kp/kd` 如何 ramp？
- Q2B/B2Q 的相位切换是否改变控制模式？
- 如果 HAL 不支持某种模式，如何降级？

这是实机上最容易“架构看起来对、一上机就抖/打齿”的地方。建议新增 `ModeTransition` 小节：模式切换的 ramp 曲线、最大变化率、切换窗口、失败回退。

### P1-4 `ObsSpec/ActionSpec` 的字段还不够“可生成代码”

- `ObsSpec` 必填列没有 `transform` 类型（正文说“训练公式不同必须显式配置 transform 类型”）；
- 没有 `history_order` / `include_current` 的显式列；
- `ActionSpec` 有 `sign`，但 codec 伪代码未使用；
- `missing_policy` 只有枚举，没有“替代值/训练一致性证明”的引用。

这些不是“大问题”，但会让“一份 spec 生成校验器/回放器”的目标打折。建议把列补全，并给一份**完整 16 关节示例**（当前示例故意不完整，容易让实现者误以为可以只填部分）。

### P1-5 `Session/ControlLease` 只有概念，没有撤销状态机

文档区分了 `Session` 与 `SafetyLease`，也提到“来源失联释放控制”，但没有：

- ControlLease 的申请/续租/撤销/抢占状态机；
- 任务引擎与 MC 谁持有 lease；
- lease 过期后正在执行的 Action 如何降级；
- 多来源同时持 lease 的冲突规则。

D4 有来源优先级表，但缺少 lease 生命周期。建议补一张 `ControlLease` 状态机，并与 `VelocityArbiter` 的 TTL 对齐。

### P2 其他可改进项

- 没有真实 `.idl/.msg/.srv` 文件，只有 C++ struct + 映射表；建议生成一份 `collie_mc_interfaces` 包。
- 没有 `SetBehavior` 被拒绝/排队、`SetVelocity` 仲裁、Overlay 退出的时序图；可补 2–3 张。
- `mcctl` 只列了名字，没有命令清单/退出码/输出格式。
- 网络安全只到 mTLS/ACL/签名，密钥管理、证书轮换、HSM/TPM 未展开（文档已标待补）。
- 功能安全只到“建议做 ISO 12100/13849/61508 适用性判断”，没有安全目标分解表；这属于下一阶段，但应列入 P1。
- 文档没有给出“最小可用架构（MVP）”裁剪：4 进程 + 5 核 + 128 MiB 黑匣子 + 10–11 FTE 对首版偏重。建议明确 P0 影子模式可以砍到 2 进程/单核，再逐级加。

---

## 4. 逐部分评分

| 部分 | 内容 | 优点 | 主要问题 | 评分 |
|---|---|---|---|---|
| Part 1 | D0–D2 | 统一抽象、12 决策、5 上下文、3 状态机、12 条假设 | 启动安全态矛盾；`ActionGraph` 命名与 Part5 不一致 | 90 |
| Part 2 | D3–D4 | `IRunner` 签名完整、8 类接口卡、Q2B/B2Q 五阶段、原子 Epoch | `can_exit` 执行位置；Runner 分类维度混 | 88 |
| Part 3 | D5–D6 | 逐拍链路、时间/有效性、Obs/Action 规格、10ms 预算、字段级接口 | 请求超时字段不一致；`sign` 未落地；`MotionStatus` 字段集不一致 | 86 |
| Part 4 | D7–D8 | 10 危害、12 FMEA、8 故障走查、独立性论证、WCET 预算 | Safety 优先级、黑匣子 64 vs 128 MiB、启动态 | 87 |
| Part 5 | D9–D12 | 4 级配置、2 套 JSON Schema、Golden/黑匣子/Replay、STRIDE | 示例不完整易误用；`nodes/actions`；release 状态枚举 | 88 |
| Part 6 | D13–D16 | 16 ADR、14 问题总表、16 风险、路线图、20 checklist、自评 | 自评 95 偏乐观；工期/人力是粗估 | 88 |

---

## 5. 评分：87/100，自评 95 偏乐观

| 维度 | 满分 | 我的评分 | 说明 |
|---|---:|---:|---|
| 完整性 D0–D16 | 15 | 15 | 无漏项，31 张图、678 行表格 |
| 决策明确 | 15 | 13 | 14 项都有默认选择；但部分选择（进程/优先级/黑匣子）未完全收口 |
| 接口可实施 | 15 | 12 | 字段/单位/失败语义大体有；schema 不一致、HAL 合同缺失 |
| 安全 | 15 | 13 | 安全意识和独立性很好；启动态/优先级/模式切换是缺口 |
| 实时与并发 | 10 | 8 | 线程/预算/超期清楚；`can_exit` 与 Safety 优先级是硬伤 |
| 可测试 | 10 | 9 | Golden/Graph/Fault/HIL 门槛明确；缺具体测试数据与工具链 |
| 可运维 | 5 | 5 | 黑匣子/指标/Dashboard/回放完整 |
| 一致性 | 5 | 3 | 6 处以上跨文档不一致，需 schema 单一事实源 |
| 证据使用 | 5 | 4 | 标记体系好；不是每条数字都有 E/R/I 编号 |
| 可读性 | 5 | 5 | 决策者 5 分钟版、20 问、表格化，非软件背景也能读 |
| **总分** | **100** | **87** | **设计质量 87；离“可编码/可上机”还有约 10–15 分** |

> 95 分是“按 rubric 自评”，不是“按可实施性评审”。如果按“能否直接拆任务写代码”打分，我会给 **78–82**：不是设计差，而是 HAL 合同、schema 一致性、`can_exit` 三个口子必须先补。

---

## 6. 它和输入文档是什么关系

不是“把输入文档改写一遍”，而是**真的做了架构综合**：

- 把 T1 的 `RunnerBase/ActionManager`、简化交付的 `Behavior/Scope`、总稿的 `IRunner/ActionBundle` 合成了一条主线；
- 新增了输入里没有明确展开的：多进程隔离、`ActionEpoch` 原子提交、`SafetyLease`、`boot_id/tick_id` 回放身份、A/B release、STRIDE、20 项 checklist；
- 保留了输入里的关键判断：Q2B/B2Q 不能线性插值、安全不能依赖推理、T1 数字不能复制；
- 对不确定项没有编造数值，而是标 `【待定】`/`【假设】`，并给关闭办法。

这一点值得肯定：它没有把“T1 的 196 Hz/10 ms”直接写成 Collie 的实测值，而是用 100/200 Hz 作为建议并标注待验证。

---

## 7. 建议的下一步（按优先级）

| 优先级 | 动作 | 责任方 | 产出 | 验收 |
|---|---|---|---|---|
| P0 | 统一 `can_exit` 执行位置，补 `snapshot_seq/valid_until`，画“RT 不阻塞”时序 | 架构+RT | V1.1 修订 + 时序图 | RT 最坏等待 ≤ 0；故障注入不阻塞 |
| P0 | 增加 `INIT/UNKNOWN` 启动态，明确未知支撑下的输出 | 安全+运控 | 状态机修订 | 上电未知姿态不输出“保持” |
| P0 | 新增 `HAL_CONTRACT.md`：seq/ack/reject/watchdog/双写注入 | HAL+RT | HAL 合同 + 时序 | 杀 RT/断总线/双写测试通过 |
| P0 | 指定唯一 schema 源，修 6 处不一致，CI 校验文档示例 | 软件架构 | `proto/` + schema CI | 所有示例通过 schema；文档生成一致 |
| P1 | 拆分 Runner 的“执行机制/行为角色”两维，或明确工厂选择规则 | 架构+运控 | 类型图/注册表修订 | 8 类 Runner 映射无歧义 |
| P1 | 补 `ModeTransition`（POSITION/VELOCITY/TORQUE 的 ramp） | 运控+RT | 设计小节 + 测试 | 模式切换无 torque jump/打齿 |
| P1 | 补 `ControlLease` 状态机与撤销流程 | 平台+MC | 状态机 + 接口 | 失联/抢占/过期注入通过 |
| P1 | 校准 Safety 优先级或明确独立核；补失租率指标 | RT+安全 | D8 修订 | 满载/热节流下无安全饿死 |
| P2 | 生成真实 `collie_mc_interfaces` IDL；补 2–3 张时序 | 软件 | IDL 包 | 编译/对接通过 |
| P2 | 给 `mcctl` 命令清单、密钥管理、认证适用性 | 平台+安全 | 工具/安全文档 | 可运维/可审计 |

---

## 8. 评审会最该问的 10 个问题

1. `can_exit` 在 RT 里会不会等 Worker？如果会，5 ms 预算怎么证明？
2. 机器人上电时支撑未知，为什么状态机默认 `SAFE_HOLD`？那时输出什么？
3. HAL 的 ack/reject/watchdog 状态机在哪？`seq` 不前进时 RT 怎么知道？
4. `action_graph` 的根字段到底是 `actions` 还是 `nodes`？哪个是唯一 schema？
5. `RequestHeader.timeout_ms` 与 `deadline_ms` 是同一条时间语义吗？
6. `ActionSpec.sign` 由 codec 还是 HAL 执行？会不会重复做方向变换？
7. `mc_safety` 的 FIFO 88 低于 RT 90，满载时会不会饿死？
8. POSITION→VELOCITY→TORQUE 的模式切换，力矩/增益 ramp 在哪定义？
9. 黑匣子到底是 64 MiB 还是 128 MiB？30+10 秒在最大张量下够不够？
10. 如果首版只给 4–5 人、2 个核，P0/P1 的最小架构砍成什么样？

---

## 9. 结论

**可以进入下一轮设计评审，不建议直接进入编码/实机。**

- 作为“架构设计稿”：**A-/B+，87/100**。抽象、边界、安全、数据合同、测试验收都达到可评审水平。
- 作为“实现基线”：**B-/C+，78–82/100**。差在 HAL 合同、schema 单一事实源、`can_exit` 时序、启动安全态、模式切换。
- 作为“实机安全批准”：**不适用**。文档自己已经明确：Collie 拓扑、双足支撑、HAL 看门狗、硬件急停、Q2B/B2Q 资产、WCET 都未验证，不能拿这份文档当安全证据。

**建议动作**：让 GPT 基于本评审做一次 **V1.1 定点修订**（只修 P0 + P1-1/P1-3），不要重写全文；然后由运控/软件/HAL/安全四方按 D16 的 20 项逐条签“有证据/无证据”，再决定是否进入 P0 骨架开发。

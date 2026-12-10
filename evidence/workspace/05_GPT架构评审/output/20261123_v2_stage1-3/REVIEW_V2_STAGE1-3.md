# 审阅意见：Collie MC V2 Stage 1–3

**对象**：`Collie_MC_V2_Stage1-3_All_Deliverables.zip`（18 个 Markdown，2026-11-23）  
**基线**：`00_OUTLINE_AND_MAP_v2.md`、`01_OVERVIEW.md`、第7/11章样板、`03_INTERFACES.md`  
**结论**：**Stage 1/2 通过；Stage 3 内容可用，但 N.5/N.6 的接口方向有一批系统性错误，先做 Stage 3.1 定向修订，再进 Stage 4。**  
**评分**：Stage 1 **92**；Stage 2 **91**；Stage 3 **84**；Stage 1–3 综合 **87/100**。

---

## 1. 做得好的地方

1. **结构终于成立**：14 个模块章全部是 N.1–N.10；第7/11章样板质量高；`03_INTERFACES.md` 完整给出 E01–E14、I01–I30、crosswalk、McAction 映射、McCommonState 字段表。
2. **`03_INTERFACES.md` 是这包的核心资产**：它把产品 E 与内部 I 分开，字段只在接口篇定义一次；`SetMcAction/GetMcAction/SetMcInputSource/locomotion/velocity/McCommonState/set_preset_motion/set_motion/SystemState/E_STOP` 都有入口。
3. **P0 没有被掩盖**：每章都保留 pre-step READY 竞态，没有把 25 ms 当修复。
4. **50 Hz 口径正确**：Worker 50Hz/20ms、RT 200Hz/5ms、ZOH、15/20ms、25ms；T1 100Hz 只作对照。
5. **双租约讲清了**：InputSourceLease 1000ms 与 ControlLease 500/150ms 分开；`SetMcInputSource` 不等于内部资源权。
6. **E_STOP 权威正确**：全局 E_STOP 只在 `state_machine`；MC 只做本地保护。
7. **07/11 两个样板章**尤其好：Manifest 子树、I08≠I13、RT 唯一出口、Snapshot 不可变、ZOH 空窗都写到位。

---

## 2. P0 文档问题：N.5/N.6 接口方向错误

这是当前不能直接进 Stage 4 的主因。**`03_INTERFACES.md` 的方向是对的，但多个模块章的 N.5/N.6 把“输入/输出/参与”混着写**，导致读者按模块章拆任务时会接错线。

### 2.1 具体错误

| 文件 | 位置 | 当前写法 | 问题 | 应改为 |
|---|---|---|---|---|
| `04_gateway.md` | 4.5.1 ProductApiAdapter 上游 | 列了 E02、E06 | E02 是查询**响应**，E06 是 MC→外部的**状态输出**；不是上游输入 | E02/E06 移到第17章 ProductStatePublisher 的下游；本章不列 |
| `04_gateway.md` | 4.6.1 ProductApiAdapter 下游 | 列了 I22 | I22 是 RT/安全/HAL→Gateway 的**输入**，不是 Adapter 的输出 | I22 应作为 ProductStatePublisher 的上游；Adapter 下游只保留 I01 等 |
| `04_gateway.md` | 4.6.5 GatewayRpc 下游 | 列了 I07 | I07 的生产者是 PolicyManager/Registry，消费者是 Worker Loader；不是 GatewayRpc 的下游 | 移到 PolicyManager/Loader 章；GatewayRpc 只保留 E 入口/I01 |
| `05_policy_manager.md` | 5.5.1 PolicyManager 上游 | 只有 I01/I05/I24 | **漏了 I08**；5.4.2 明说“I08 返回可用” | N.5 加 I08（Worker Loader→Gateway/PM） |
| `05_policy_manager.md` | 5.6.3 ControlLeaseArbiter 下游 | 列了 I09 | I09 的生产者是 PolicyManager，不是 ControlLeaseArbiter | 只保留 I05；I09 归 PM 下游 |
| `08_worker_runner.md` | 8.5.1 WorkerScheduler 上游 | 列了 I07 | I07 的消费者是 Worker **Loader**，不是 WorkerScheduler | 把 I07 放第7章 RunnerLoader；8.5 只留 I10/I11 |
| `13_switch_coordinator_epoch.md` | 13.6.3 ActionEpochStore 下游 | 列了 I12 | I12 是 Worker→RT 的**输入**，ActionEpochStore 只验证/失效它 | I12 应放 N.5/相关输入，不应列“下游” |

### 2.2 这不是个别笔误

当前多模块章的 N.5/N.6 普遍使用“使用既有合同的输入/证据 / 借此合同发布或影响后继模块”的套话，但**没有按 `03_INTERFACES.md` 的“生产者→消费者”重新核对方向**。  
`03_INTERFACES.md` 23.4 只检查了 E/I 总表，没有反向检查 14 个模块章的 N.5/N.6，所以它不可能发现这些错。

### 2.3 建议的修法（Stage 3.1，不重写正文）

做一个 **“接口方向审计表”**，逐模块、逐 ID 只填三列：

```text
章 / N.5 或 N.6 / ID / 本模块是生产者还是消费者 / 03_INTERFACES 中的方向 / 动作（保留/移动/删除）
```

规则：

- 本模块是**消费者** → 只能放 N.5；
- 本模块是**生产者** → 只能放 N.6；
- 既不是生产者也不是消费者 → 从 N.5/N.6 删除，放到“相关合同/只读依赖”说明；
- 同一 ID 不能在同一个模块的 N.5 和 N.6 同时出现；
- 以 `03_INTERFACES.md` 的 19.1 表为唯一方向源，模块章不得自行改方向。

---

## 3. P1 格式问题：多模块章的小节编号跳号

以下章节的 N.5/N.6 子节编号是 **1,3,5,7...**，中间缺 2,4,6：

- 04：4.5.1/4.5.3/4.5.5/4.5.7/4.5.9/4.5.11；4.6.1/4.6.3/.../4.6.11
- 05：5.5.1/5.5.3；5.6.1/5.6.3
- 06：6.5.1/6.5.3；6.6.1/6.6.3
- 08：8.5.1/8.5.3；8.6.1/8.6.3
- 10：10.5.1/10.5.3；10.6.1/10.6.3
- 13：13.5.1/13.5.3；13.6.1/13.6.3
- 14：14.5.1/14.5.3/14.5.5；14.6.1/14.6.3/14.6.5
- 15：15.5.1/15.5.3；15.6.1/15.6.3
- 16：16.5.1/16.5.3；16.6.1/16.6.3
- 17：17.5.1/17.5.3/.../17.5.9；17.6.1/.../17.6.9

07/11 是正确的连续编号（7.5.1–7.5.3、11.5.1–11.5.2）。这看起来是生成时“每个模块预留两个子节”但只写了奇数，属于机械缺陷。  
**修法**：按实际模块数重排成 `N.5.1, N.5.2, ...`；不要保留跳号。这个不影响架构结论，但影响可引用性和“书”的完成度。

---

## 4. P1 章节范围/所有权问题

1. **04 Gateway 把 E02/E06 拉进来了**：E02 是 `ProductStatePublisher` 的查询响应，E06 是唯一对外状态；它们应主要归第17章，04 只保留“Gateway 内 ProductStatePublisher 存在”的说明，不应在 4.5 上游表里列 E02/E06。
2. **05 PolicyManager 漏 I08**：这是实质接口缺口；`5.4.2`/`5.7`/`5.9` 都提到 I08，N.5 却没有。
3. **08 WorkerScheduler 把 I07 当上游**：I07 是给 RunnerLoader 的，不是 Scheduler；第7章已写对，第8章混了。
4. **13 ActionEpochStore 的“下游”包含 I12**：I12 是输入；这会让读者以为 EpochStore 产生候选。
5. **04/05/08 的“参与方式”套话**：像“使用既有合同的输入/证据”“借此合同发布或影响后继模块”重复太多，读起来像模板；建议改成每个 ID 一句具体的“本模块做什么/不做什么”。

---

## 5. Stage 1/2 的归档说明

- zip 里的 `01_OVERVIEW.md` 是 GPT 原始版；我在桌面版修过两处，放在 `edits/01_OVERVIEW.fixed.md`：
  - 静态图补 `mc_gateway` 边界，区分 `C0→GW→PM` 与 `C0→GW→RT`；
  - 3.2 的 `GA` 注明是 Gateway 进程边界。
- `edits/11_rt_snapshot.fixed.md` 把 11.2 的 `GA` 同样改为 `Adapters + PolicyManager`，避免和 PM 混。
- `deliverables/` 保留 GPT 原始版，便于对照；**不要把 `edits/` 当成 GPT 已交付内容**。

---

## 6. 结论与下一步

**Stage 3 不需要重写，但需要一次 Stage 3.1 定向修订：**

1. 按 `03_INTERFACES.md` 的 19.1 表，逐章修 N.5/N.6 方向；
2. 修 04/05/08/13 的具体错误；
3. 把所有多模块章的 N.5/N.6 小节编号改成连续；
4. 04 把 E02/E06 的状态所有权还给第17章；
5. 05 补 I08；
6. 重新自检：**每个 ID 在模块章中要么是 N.5，要么是 N.6，不能两边都出现，也不能方向反。**

完成这 6 项后，Stage 3 可以通过，再进 Stage 4（横切/追溯/总装）。  
**当前不能把 Stage 3 当作已通过，也不能用 03.4 的“14/14 一致”作为证据——它只检查了总表，没有检查模块章的方向。**

**不能上机**：P0、50Hz WCET、HAL watchdog、双足/Q2B 资产仍未闭环；本审阅只评文档一致性，不是功能安全或 HIL 结论。

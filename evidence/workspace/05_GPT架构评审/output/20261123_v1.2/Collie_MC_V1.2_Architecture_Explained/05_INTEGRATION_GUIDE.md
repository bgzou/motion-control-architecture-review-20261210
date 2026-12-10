FILE: 05_INTEGRATION_GUIDE.md
# V1.2 → V1.1 报告融合指南（HTML 独立，不并入）

> 唯一正文目标：仓库 `v1.1/Full_D0-D16.md`；读者可以从 `v1.1/Part1_D0-D2.md` … `Part6_D13-D16.md` 对照同名章节，但**只向其中一套来源应用补丁，避免全文与分 Part 重复插入**。
>
> 本包只添加解释、图、审阅注记、自测，不以文字掩盖已知 `can_exit` P0 竞态；如需修改运行时合同，须另走 ADR/Proto/Schema/测试变更流程。

## 1. 文件级融合方法

- **前置 A0**：以 V1.1 合并全文做只读基线，记录 SHA 和 Git commit；复制为 `Full_D0-D16_explained_v1.2.md`。保留 V1.1 原文件可回滚。
- **前置 A1**：可把 `01_BIG_PICTURE.md` 放在合并版“阅读建议”之后，作为“导读/Running Example”；把 `02_CONCEPT_DEEP_DIVE.md` 放在原 Part6 之后作为“概念解释篇”。它们可独立成新一级章节，不替换 D0–D16。
- **正式 A2**：对以下 36 个 patch 按文件 Part1→Part6、每文件自上而下应用。补丁头 `TARGET`、`ANCHOR`、`MODE`、`BLOCK_ID` 四项必须全匹配。只取 patch 头后至 `<!-- END_BLOCK:... -->` 之前的 Markdown 正文；保留一个 `BEGIN/END BLOCK_ID` 的合并标记以便撤销。
- **顺序 A3**：同一锚点可能有一个 Part 总览 insert-after 和上一 Part 的自测 insert-before；优先先加 **insert-before 自测**，再加 insert-after 总览，保证 Part 级标题与上一节结尾的关系直观。任何操作必须保证原有 Anchor 在目标中只匹配一次。
- **后置 A4**：章节 D0–D16 的标题不改；附录 A/B/C 仍是合同权威，不从讲解例子反向改字段；校验全部 Mermaid、表格、引用与原文结论。

## 2. 逐块映射（全部 36 块）

| Block ID | 补丁文件 | 目标 | 精确 ANCHOR | MODE |
|---|---|---|---|---|
| `P1-OVERVIEW-01` | `03_PART_ENRICHMENT/Part1_D0-D2.md` | `Full_D0-D16.md`（Part 1） | `# Collie 运控服务软件架构 V1.1 — Part 1（D0–D2）` | `insert-after` |
| `P2-OVERVIEW-01` | `03_PART_ENRICHMENT/Part2_D3-D4.md` | `Full_D0-D16.md`（Part 2） | `# Collie 运控服务软件架构 V1.1 — Part 2（D3–D4）` | `insert-after` |
| `P3-OVERVIEW-01` | `03_PART_ENRICHMENT/Part3_D5-D6.md` | `Full_D0-D16.md`（Part 3） | `# Collie 运控服务软件架构 V1.1 — Part 3（D5–D6）` | `insert-after` |
| `P4-OVERVIEW-01` | `03_PART_ENRICHMENT/Part4_D7-D8.md` | `Full_D0-D16.md`（Part 4） | `# Collie 运控服务软件架构 V1.1 — Part 4（D7–D8）` | `insert-after` |
| `P5-OVERVIEW-01` | `03_PART_ENRICHMENT/Part5_D9-D12.md` | `Full_D0-D16.md`（Part 5） | `# Collie 运控服务软件架构 V1.1 — Part 5（D9–D12）` | `insert-after` |
| `P6-OVERVIEW-01` | `03_PART_ENRICHMENT/Part6_D13-D16.md` | `Full_D0-D16.md`（Part 6） | `# Collie 运控服务软件架构 V1.1 — Part 6（D13–D16）` | `insert-after` |
| `P1-D1.3-MODULE-MAP` | `03_PART_ENRICHMENT/Part1_D0-D2.md` | `Full_D0-D16.md`（Part 1） | `### D1.3 逻辑模块` | `insert-after` |
| `P1-D2.5-FOUR-KEYS` | `03_PART_ENRICHMENT/Part1_D0-D2.md` | `Full_D0-D16.md`（Part 1） | `### D2.5 ControlLease（V1.1 合并）` | `insert-after` |
| `P2-D3.3-EIGHT-MATRIX` | `03_PART_ENRICHMENT/Part2_D3-D4.md` | `Full_D0-D16.md`（Part 2） | `### D3.3 八类 Runner 与二维工厂（V1.1）` | `insert-after` |
| `P2-D3.7-ARROWS` | `03_PART_ENRICHMENT/Part2_D3-D4.md` | `Full_D0-D16.md`（Part 2） | `### D3.7 三条关键时序` | `insert-after` |
| `P2-D4.4-LEASE-BOUNDARY` | `03_PART_ENRICHMENT/Part2_D3-D4.md` | `Full_D0-D16.md`（Part 2） | `### D4.4 请求仲裁、来源与 ControlLease` | `insert-after` |
| `P3-D5.7-TIME-READ` | `03_PART_ENRICHMENT/Part3_D5-D6.md` | `Full_D0-D16.md`（Part 3） | `### D5.7 10 ms/200 Hz 预算` | `insert-after` |
| `P3-D6.1-HAL-BRIDGE` | `03_PART_ENRICHMENT/Part3_D5-D6.md` | `Full_D0-D16.md`（Part 3） | `### D6.1 对外收敛` | `insert-after` |
| `P4-D7.4-INIT-SAFETY` | `03_PART_ENRICHMENT/Part4_D7-D8.md` | `Full_D0-D16.md`（Part 4） | `### D7.4 安全状态机、锁存与恢复` | `insert-after` |
| `P4-D8.1-THREAD-REALITY` | `03_PART_ENRICHMENT/Part4_D7-D8.md` | `Full_D0-D16.md`（Part 4） | `### D8.1 线程与 CPU` | `insert-after` |
| `P5-D9.1-FULL-ACTION-PACK` | `03_PART_ENRICHMENT/Part5_D9-D12.md` | `Full_D0-D16.md`（Part 5） | `### D9.1 四级配置` | `insert-after` |
| `P5-D10.2-MEASURE` | `03_PART_ENRICHMENT/Part5_D9-D12.md` | `Full_D0-D16.md`（Part 5） | `### D10.2 黑匣子容量（唯一 128 MiB）` | `insert-after` |
| `P5-D11.1-SIL-HIL` | `03_PART_ENRICHMENT/Part5_D9-D12.md` | `Full_D0-D16.md`（Part 5） | `### D11.1 测试金字塔与门槛` | `insert-after` |
| `P6-D15-GATES` | `03_PART_ENRICHMENT/Part6_D13-D16.md` | `Full_D0-D16.md`（Part 6） | `## D15. 实施路线、人力、迁移与回滚` | `insert-after` |
| `P1-D0-QUIZ` | `03_PART_ENRICHMENT/Part1_D0-D2.md` | `Full_D0-D16.md`（Part 1） | `## D1. 架构总览` | `insert-before` |
| `P1-D1-QUIZ` | `03_PART_ENRICHMENT/Part1_D0-D2.md` | `Full_D0-D16.md`（Part 1） | `## D2. 领域模型` | `insert-before` |
| `P1-D2-QUIZ` | `03_PART_ENRICHMENT/Part1_D0-D2.md` | `Full_D0-D16.md`（Part 1） | `# Collie 运控服务软件架构 V1.1 — Part 2（D3–D4）` | `insert-before` |
| `P2-D3-QUIZ` | `03_PART_ENRICHMENT/Part2_D3-D4.md` | `Full_D0-D16.md`（Part 2） | `## D4. PolicyManager、ActionGraph、ActionBundle` | `insert-before` |
| `P2-D4-QUIZ` | `03_PART_ENRICHMENT/Part2_D3-D4.md` | `Full_D0-D16.md`（Part 2） | `# Collie 运控服务软件架构 V1.1 — Part 3（D5–D6）` | `insert-before` |
| `P3-D5-QUIZ` | `03_PART_ENRICHMENT/Part3_D5-D6.md` | `Full_D0-D16.md`（Part 3） | `## D6. 上下游字段级接口` | `insert-before` |
| `P3-D6-QUIZ` | `03_PART_ENRICHMENT/Part3_D5-D6.md` | `Full_D0-D16.md`（Part 3） | `# Collie 运控服务软件架构 V1.1 — Part 4（D7–D8）` | `insert-before` |
| `P4-D7-QUIZ` | `03_PART_ENRICHMENT/Part4_D7-D8.md` | `Full_D0-D16.md`（Part 4） | `## D8. 并发、实时性与内存` | `insert-before` |
| `P4-D8-QUIZ` | `03_PART_ENRICHMENT/Part4_D7-D8.md` | `Full_D0-D16.md`（Part 4） | `# Collie 运控服务软件架构 V1.1 — Part 5（D9–D12）` | `insert-before` |
| `P5-D9-QUIZ` | `03_PART_ENRICHMENT/Part5_D9-D12.md` | `Full_D0-D16.md`（Part 5） | `## D10. 可观测性、黑匣子与回放` | `insert-before` |
| `P5-D10-QUIZ` | `03_PART_ENRICHMENT/Part5_D9-D12.md` | `Full_D0-D16.md`（Part 5） | `## D11. 测试、故障注入与签收` | `insert-before` |
| `P5-D11-QUIZ` | `03_PART_ENRICHMENT/Part5_D9-D12.md` | `Full_D0-D16.md`（Part 5） | `## D12. 网络安全与供应链` | `insert-before` |
| `P5-D12-QUIZ` | `03_PART_ENRICHMENT/Part5_D9-D12.md` | `Full_D0-D16.md`（Part 5） | `# Collie 运控服务软件架构 V1.1 — Part 6（D13–D16）` | `insert-before` |
| `P6-D13-QUIZ` | `03_PART_ENRICHMENT/Part6_D13-D16.md` | `Full_D0-D16.md`（Part 6） | `## D14. 风险与未决` | `insert-before` |
| `P6-D14-QUIZ` | `03_PART_ENRICHMENT/Part6_D13-D16.md` | `Full_D0-D16.md`（Part 6） | `## D15. 实施路线、人力、迁移与回滚` | `insert-before` |
| `P6-D15-QUIZ` | `03_PART_ENRICHMENT/Part6_D13-D16.md` | `Full_D0-D16.md`（Part 6） | `## D16. 给非软件背景决策者的 20 项 Checklist` | `insert-before` |
| `P6-D16-QUIZ` | `03_PART_ENRICHMENT/Part6_D13-D16.md` | `Full_D0-D16.md`（Part 6） | `## V1.1 自评与残留` | `insert-before` |

**Part 文件等价位置**：`Part1_D0-D2.md` 与合并版 Part1、……、`Part6_D13-D16.md` 与合并版 Part6 各自对应；本次明确以 `v1.1/Full_D0-D16.md` 为唯一更新源。若后续要分发分 Part，应由更新后的合并版按六个 Part 标题自动切出，不对两套源手工重复应用。

## 3. Patch 解析、顺序与幂等规则

**建议的人工操作**：先搜索完整 `ANCHOR`（必须唯一），在该标题行前或后粘贴补丁正文；加入 `<!-- BEGIN_V12: BLOCK_ID -->` 与 `<!-- END_V12: BLOCK_ID -->`。如果已有同名标记则停止，以免插入两次。所有本轮 `MODE` 都是 `insert-before/insert-after`，**0 个 `replace-section`**，所以 V1.1 原文可完整保留。

**机器合并时必须做的检查**：①路径/版本/编码存在；②每个 `ANCHOR` 行精确匹配次数=1；③每个 `BLOCK_ID` 唯一、END_BLOCK 同名；④完成后合并版出现 36 个 BEGIN/END 成对标记；⑤第二次运行无文件 diff；⑥原 `## D0` 到 `## D16` 的章节标题数量不变；⑦差异仅在这些区间内，不可删除 V1.1 原段落。

## 4. 交叉引用与冲突裁决

| 可能冲突 | 本轮处理 | 唯一权威/行动 |
|---|---|---|
| `can_exit` 在 step 前发布 READY | **只加 [V1.2-审阅注记]**，解释三种竞态；**不标已修** | `REVIEW_V1.1.md` §2.1；编码前生产补丁+故障注入 |
| `ExitKind` 枚举 0/1/2 与 1/2/3 | 不新增 C++ 枚举；解释采用已合并版的 proto 值 | `proto/collie_mc_v11.proto` / 附录 B |
| `ActionGraph` 根 `nodes` / 原 `actions` | 只使用 `nodes`，安全态不入图 | 附录 B §3；`schemas/action_graph.schema.json` |
| `RequestHeader.timeout_ms` / 内部 `deadline_ns` | 分别解释相对 RPC 与内部绝对时限 | 附录 B §1–2 |
| `MotionStatus` 字段数量与省略示例 | 讲解不定义第二套 struct | Proto、附录 B §2 |
| ControlLease 与 SafetyLease | 四钥匙分开；ControlLease 抢占须停车 | D2.5、D4.4、D7.4、附录 A |
| HAL 15 ms、SafetyLease 30 ms | 均标【建议/待签发】，不可写成实测 | 附录 A §3、D7.4、D8.1 |
| 100/200/约1000 Hz、7.6/2.1ms | 全部解释为预算/部署目标 | D5.7、D8.3；平台 WCET 待签收 |
| `demo16` 16 关节 | 只作非物理教学/Schema 夹具 | 附录 B §5；真实 Collie 拓扑【待定】 |
| `quad_stop` 教学资产 | `release.status=CANDIDATE`；hash/model占位；不声称 schema PASS | D9、附录 B/C；正式资产需要真实签名 |
| ModeTransitionPlan/Factory/HAL capability | 作为已知 P1 未机器化，不假称存在 | `REVIEW_V1.1.md` §2.3–2.4 |
| SIL 36/36 与 HIL | 只写合同/模型测试，不写系统/真实设备已通过 | 附录 C §4；D11 HIL 仍待执行 |
| 黑匣子容量 | **唯一 128 MiB**，30+10 s 录入速率重算 | 附录 B §6、D10.2 |
| 安全/认证 | “软件措施 / 设备能力待验证 / 物理链未签收”三层陈述 | 附录 A §8、D7.6 |

## 5. 标记与回滚

- `[V1.2-解释]`：白话解释、例子与表格，不改变接口。
- `[V1.2-图]`：说明责任或状态关系的新增 Mermaid；不是 HIL 实测证据。
- `[V1.2-审阅注记]`：标出已知 P0/P1 缺口和建议闭环，不作生效更改。
- **单块回滚**：按 `BLOCK_ID` 删除对应 `BEGIN_V12/END_V12` 区间，其他原文保持不变；原有 V1.1 合并版始终保留独立 SHA。全部回滚 = 丢弃 `_explained_v1.2` 分支/副本即可。

## 6. 合并后的验收清单

- [ ] **36 个 BLOCK_ID 全部只出现一次**，ANCHOR 与原文标题完全一致、段落位置正确。
- [ ] D0–D16 章标题不新增/不删除；Part 1–6 边界仍能正确拆分。
- [ ] Mermaid 能渲染、表格列数一致，Markdown 代码块正确闭合。
- [ ] 所有 `Behavior/Action/Runner`、`MotionStatus`、四把钥匙、`INIT/UNKNOWN` 术语一致。
- [ ] `ActionGraph` 仍只采用 `nodes`；RPC 相对 `timeout_ms`、内部绝对 `deadline_ns` 不混用。
- [ ] 全文只有一种默认黑匣子预算 **128 MiB**，并保留 30+10s 的录入带宽条件。
- [ ] 动作频率/安全阈值均明确为建议/待验证；Collie 拓扑未被 demo16 替代。
- [ ] P0 pre-step READY 的警示仍醒目，未误写“已通过”。
- [ ] `REVIEW_V1.1.md` 的 ModePlan/Factory/HAL capability 机器化缺口仍保留。
- [ ] 36 SIL/合同测试未被叫作“36 项系统 HIL 通过”。
- [ ] 新增解释篇/导读只引用原 V1.1 章节；不得要求 HTML 才能读懂报告。
- [ ] Git diff 仅为预期解释块；合并后跑 Markdown、Schema 和例子一致性测试。

## 7. HTML 登记（不融合）

**独立演示文件**：`04_ARCHITECTURE_REVIEW.html`。可在报告首页写一句：**“另提供一份可离线打开的 29 页 Collie MC 架构评审演示，用于会议讲解；演示内容不构成软件合同或实机批准。”**

> 该 HTML **不进入**任何 Markdown 融合步骤；没有报告相对链接、图片或外部资源。

完成度：100%（36 块映射、精确锚点、依赖、冲突、标记、回滚、验收）。未完成/假设：用户合并后仍须在最终仓库运行 CI；未改动 V1.1 生产合同。

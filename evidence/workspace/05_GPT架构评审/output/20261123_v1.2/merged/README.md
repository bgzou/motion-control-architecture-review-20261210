# Collie MC V1.2 讲解合并版 · 说明

> **这是什么**：V1.1 架构不动，把 V1.2 的“大图景 + 概念解释 + 36 个 Part 补丁”合并进 V1.1 全文，形成一份可以直接通读、也可以用来讲的报告。
> **不是**：不是 V1.2 软件实现，不是实机安全批准；`can_exit` 的 pre-step READY 竞态仍是 P0。
> **独立演示**：`../04_ARCHITECTURE_REVIEW_v2.html` 是另一套会议 Deck，不并入本报告；报告里只登记一句。

---

## 1. 文件地图

| 文件 | 内容 | 怎么用 |
|---|---|---|
| [Collie_MC_V1.2_Full_D0-D16_Explained.md](Collie_MC_V1.2_Full_D0-D16_Explained.md) | 全文合并版（约 12.9 万字） | 从头读/搜索 |
| [00_导读.md](00_导读.md) | 五幕故事、五层/四流/三时钟、30 词速查 | 先读 |
| [Part1_D0-D2.md](Part1_D0-D2.md) … [Part6_D13-D16.md](Part6_D13-D16.md) | 六个分 Part（含 V1.2 补丁） | 按主题读 |
| [Appendix_A_HAL_Contract.md](Appendix_A_HAL_Contract.md) | HAL 合同 | 查 HAL 细节 |
| [Appendix_B_Schema_Canon.md](Appendix_B_Schema_Canon.md) | 字段/配置/容量 | 查字段 |
| [Appendix_C_Protocol_Examples_Tests.md](Appendix_C_Protocol_Examples_Tests.md) | proto/schema/example/test 索引 | 查协议/测试 |
| [Appendix_D_Concept_Deep_Dive.md](Appendix_D_Concept_Deep_Dive.md) | 24 个概念的九项解释 | 卡住时查 |
| [Appendix_E_Self_Check.md](Appendix_E_Self_Check.md) | V1.2 讲解/Deck 自检 | 评审附页 |
| [REVIEW_V1.2.md](../REVIEW_V1.2.md) | 我们的详细审阅、已知问题、合并说明 | 先看结论 |

V1.1 原稿、V1.2 GPT 原始交付包均未改动，分别在：

- `../../20261122_v1.1/merged/`
- `../Collie_MC_V1.2_Architecture_Explained/`

---

## 2. 推荐阅读顺序

### 2.1 只求“讲得清”（约 3 小时）

1. `00_导读` 全文；
2. `Part2` 的 D3.3/D3.7/D4.4 补丁；
3. `Part3` 的 D5.6/D6.1 补丁；
4. `Part4` 的 D7.4/D8.1 补丁；
5. `Part5` 的 D9.1 完整 Action 包；
6. `Appendix_D` 的 HAL、Manifest、8 Runner、三条时序、四级配置。

### 2.2 完整评审（约 1–2 天）

按 `Part1 → Part6` 顺序读；每读完一个 Part，回到 `Appendix_D` 对应概念，填 [REVIEW_SHEET](../../../REVIEW_SHEET.md) 的一行。最后看 `REVIEW_V1.2` 的 P0/P1 清单。

### 2.3 只想看“新加了什么”

全文里所有 V1.2 新增内容都有 HTML 注释 `BEGIN_V12: BLOCK_ID` / `END_V12: BLOCK_ID`；搜索 `V1.2-解释`、`V1.2-图`、`V1.2-审阅注记` 即可。

---

## 3. V1.2 合并做了什么

| 变化 | 说明 |
|---|---|
| 导读前置 | `01_BIG_PICTURE` 变成 `00_导读`，放在 D0 之前 |
| 36 个解释块 | 按 `TARGET/ANCHOR/MODE/BLOCK_ID` 插入 Part1–6；全部 `insert-before/after`，不替换原段落 |
| 概念解释篇 | `02_CONCEPT_DEEP_DIVE` 变成附录 D |
| 自检 | `06_SELF_CHECK` 变成附录 E |
| 修正一处教学错误 | 原 V1.2 把 `quad_stop` 写成 `ONNX/TRANSITION`，与 V1.1 “quad_stop 可用 BUILTIN” 和停止动作语义冲突；合并版改为 `CLASSICAL/POSE/ClassicalPoseRunner + BUILTIN`，原文保留在 GPT 原始包，详见 `REVIEW_V1.2` |

---

## 4. 你必须知道的残留

1. **P0**：`can_exit` 在 `step` 前发布 `READY` 的竞态未修；全文所有相关位置都保留警示，没有写成“已解决”。
2. **P1**：`ModeTransitionPlan`、Q2B/B2Q phase、Factory 矩阵、HAL 能力表仍未全部机器化。
3. **P1**：`ExitKind` 在 V1.1 原始 C++ 片段/proto 有值差异；V1.2 不新增第二套枚举，编码以 proto 为准。
4. **测试**：36/36 是 SIL/合同/Schema/文本检查，不是系统/HIL 测试。
5. **上机**：Collie 拓扑、双足支撑、Q2B/B2Q 资产、HAL 独立 watchdog、WCET、功能安全、密钥均未签收；不能上机。

---

## 5. HTML Deck

- 旧 GPT HTML：`../Collie_MC_V1.2_Architecture_Explained/04_ARCHITECTURE_REVIEW.html`（29 页，但以卡片/表格为主，0 个 SVG/图片，框图弱）。
- 新 Deck：`../04_ARCHITECTURE_REVIEW_v2.html`（由我们重做，含 inline SVG 主图、时序、状态机、配置树；独立演示，不并入报告）。
- 报告只写一句：“另提供一份可离线打开的 V1.2 架构评审演示，用于会议讲解；演示内容不构成软件合同或实机批准。”

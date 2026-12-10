# Collie MC V1.2 讲解合并版 + 独立 Deck

> V1.1 架构不变；本版把 V1.2 的导读、概念解释、36 个 Part 补丁合并进 V1.1 全文，并重做一套独立 HTML Deck。
>
> **频率决策（2026-11-23）**：训练侧是 **50 Hz**；本包正文的 100 Hz/10 ms 仍是 T1 基线，尚未全量替换。Collie 的新建议是 **50 Hz 策略 / 50 Hz Worker / 200 Hz RT / ZOH 发布 / 15/20 ms 预算 / 25 ms TTL**，详见 [ADR-25](../../../02_架构设计/02_Runner与策略/ADR-25_策略频率50Hz.md)。V1.3 已生成：`../20261123_v1.3/README.md`。

## 先看

1. [审阅意见（A 套 92 / HTML 60 / 综合 86）](REVIEW_V1.2.md)
2. [合并版入口](merged/00_READ_ME_FIRST.md)
3. [合并版说明](merged/README.md)

## 报告

- [全文：Collie_MC_V1.2_Full_D0-D16_Explained.md](merged/Collie_MC_V1.2_Full_D0-D16_Explained.md)
- [导读](merged/00_导读.md)
- [Part1](merged/Part1_D0-D2.md)｜[Part2](merged/Part2_D3-D4.md)｜[Part3](merged/Part3_D5-D6.md)｜[Part4](merged/Part4_D7-D8.md)｜[Part5](merged/Part5_D9-D12.md)｜[Part6](merged/Part6_D13-D16.md)
- 附录：[A HAL](merged/Appendix_A_HAL_Contract.md)｜[B Schema](merged/Appendix_B_Schema_Canon.md)｜[C 协议索引](merged/Appendix_C_Protocol_Examples_Tests.md)｜[D 概念解释](merged/Appendix_D_Concept_Deep_Dive.md)｜[E 自检](merged/Appendix_E_Self_Check.md)

## 独立 Deck

- **新版（推荐）**：[04_ARCHITECTURE_REVIEW_v2.html](04_ARCHITECTURE_REVIEW_v2.html) — 19 页，inline SVG 主图/进程/时间轴/Q2B/急停/四钥匙/HAL/状态机/配置树。
- [Deck 使用说明（5/15/30 分钟讲法 + 8 个追问）](DECK_GUIDE.md)
- 渲染截图：[五层主图](evidence/deck_02_layers.png)｜[安全状态机](evidence/deck_14_safety.png)
- 旧 GPT Deck：`Collie_MC_V1.2_Architecture_Explained/04_ARCHITECTURE_REVIEW.html`（29 页，卡片/表格为主，仅作对照）。

## 原始与对照

- GPT V1.2 原始交付：`Collie_MC_V1.2_Architecture_Explained/`（未改动）
- 原始 zip：`source/Collie_MC_V1.2_13_Deliverables.zip`，SHA256 `3dffddd3ae2f7dea99897c4aafd0709c40cdff561cd591487c0c75b9684d8f07`
- V1.1 原稿：`../20261122_v1.1/merged/`（未改动）

## 边界

- `can_exit` pre-step READY 竞态仍是 P0，报告与 Deck 都保留警示。
- 36/36 是 SIL/合同/Schema/文本检查，不是系统/HIL。
- Collie 拓扑、双足支撑、Q2B/B2Q 资产、HAL watchdog、WCET、功能安全、密钥未签收，**不能上机**。
- 原 V1.2 把 `quad_stop` 写成 ONNX/TRANSITION，合并版已修正为 `CLASSICAL/POSE/ClassicalPoseRunner + BUILTIN`，详见 `REVIEW_V1.2.md`。

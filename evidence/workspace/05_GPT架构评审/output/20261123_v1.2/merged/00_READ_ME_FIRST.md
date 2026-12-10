# V1.2 讲解合并版入口

> 先读这一页。V1.2 是 **V1.1 架构 + 讲解补丁**，不是新架构，也不是实机批准。

## 1. 三分钟路线

1. [REVIEW_V1.2.md](../REVIEW_V1.2.md) 的 §0–§2：这版改了什么、哪里还不行；
2. [00_导读.md](00_导读.md)：五幕故事 + 五层/四流/三时钟 + 30 词；
3. [Part2_D3-D4.md](Part2_D3-D4.md) 的 V1.2 补丁：八类 Runner、三条时序；
4. [Appendix_D_Concept_Deep_Dive.md](Appendix_D_Concept_Deep_Dive.md)：HAL、Manifest、四把钥匙、配置包。

## 2. 全文与分 Part

- 全文：[Collie_MC_V1.2_Full_D0-D16_Explained.md](Collie_MC_V1.2_Full_D0-D16_Explained.md)
- Part1：[D0–D2](Part1_D0-D2.md)
- Part2：[D3–D4](Part2_D3-D4.md)
- Part3：[D5–D6](Part3_D5-D6.md)
- Part4：[D7–D8](Part4_D7-D8.md)
- Part5：[D9–D12](Part5_D9-D12.md)
- Part6：[D13–D16](Part6_D13-D16.md)

## 3. 合同与索引

- [HAL 合同](Appendix_A_HAL_Contract.md)
- [Schema Canon](Appendix_B_Schema_Canon.md)
- [协议/示例/测试索引](Appendix_C_Protocol_Examples_Tests.md)
- [概念解释篇](Appendix_D_Concept_Deep_Dive.md)
- [自检](Appendix_E_Self_Check.md)

## 4. 独立 Deck

`../04_ARCHITECTURE_REVIEW_v2.html` 是另一套会议演示，不并入本报告；单独打开、单独讲。

## 5. 边界

- `can_exit` pre-step READY 竞态仍是 **P0**，全文有警示，未假装修复。
- 36/36 是 SIL/合同/Schema/文本检查，不是系统/HIL。
- Collie 拓扑、双足支撑、Q2B/B2Q 资产、HAL watchdog、WCET、功能安全、密钥未签收，**不能上机**。
- 原 V1.2 教学示例把 `quad_stop` 写成 ONNX/TRANSITION，合并版已修正为 `CLASSICAL/POSE/ClassicalPoseRunner + BUILTIN`；详见 `REVIEW_V1.2.md`。

# 05 GPT 架构评审

用网页版 GPT 完成 **Collie 运控 Runner 框架**的完整软件架构设计。本目录是“输入包 + 任务书 + 上传工具”。

## 1. 已上传的 GitHub 仓库

**https://github.com/bgzou/motion-runner-arch-review-20261122**

| 项 | 值 |
|---|---|
| 可见性 | Public（ChatGPT 网页版需公开访问） |
| 分支 | `main` |
| 文件数 | 66 个（含 `MANIFEST.csv`、`SHA256SUMS.txt`） |
| 体积 | 约 3.05 MB |
| 当前内容提交 | `f959fe5`（bootstrap 之后的全量快照；`.bootstrap` 已不在最新树中） |
| 上传方式 | Git Data API 单提交（`push_github.ps1`），不是逐文件 Contents API |

## 2. 仓库里有什么

| 路径 | 内容 |
|---|---|
| `00_READ_ME_FIRST.md` | 阅读顺序、证据规则、两套候选抽象的张力 |
| `01_PROMPT_FOR_GPT.md` | **正式任务书**：角色、边界、14 个必须裁决的问题、D0–D16 交付物、评分 rubric、分 6 段输出 |
| `02_CONTEXT_BRIEF.md` | 15 分钟项目背景（T1 事实、Collie 基线、未冻结假设） |
| `03_EVIDENCE_MAP.md` | 论断 → 证据 → 强度 |
| `04_OPEN_QUESTIONS.md` | 必须拍板的问题与默认建议 |
| `05_GLOSSARY.md` | 术语表 |
| `architecture/` | 第 3/5/6/12 章原文 + HTML 渲染版 |
| `runner/` | Runner 主文档、接口与数据链路、T1 MC 拆解、早期稿 |
| `system/` | 4+1、安全、三链路、对外接口、简化交付 |
| `requirements/` | 17 UC + 3 IR 需求原文 |
| `evidence/interfaces/` | 89 个 MC 相关 `.msg/.srv` 汇总目录 |
| `evidence/configs/` | 真机 action_setting/action_ruler/mc_T1/rl 配置 |
| `evidence/model-list/` | 58 动作/62 执行组/42 RL/34 权重/换乘图统计 |
| `evidence/diagrams/` | 策略切换/策略链路图 |
| `reference/` | T1 硬件/OS/SDK/参考实现；未上传内容的说明 |

**未上传**：`roboto_origin-main`（2.1 GB）、ONNX 权重（848 MB）、真机二进制（1.5 GB）、SDK 示例源码树、历史站点报告、旧快照。原因与替代查找方式见仓库 `reference/NOT_INCLUDED.md`。

## 3. 怎么用

1. 打开仓库，先读 `00_READ_ME_FIRST.md`。
2. 把 `01_PROMPT_FOR_GPT.md` **从“任务”一节开始**整段复制给网页版 GPT（需开启联网/浏览）。
3. GPT 会按 Part 1–6 输出；每部分结尾有完成度。逐段追问，不要一次要全文。
4. 如果 GPT 打不开某个链接：让它读 `00_READ_ME_FIRST.md` 的索引，或把对应 `.md` 原文粘贴给它。
5. 第一轮重点看：D0 决策表、D3 `IRunner` 接口、D4 切换状态机、D7 安全状态机、D16 checklist。

> GitHub 不直接渲染 `.html`，只显示源码。需要可视化时，在本地打开 `architecture-design.html`，或用 `https://htmlpreview.github.io/?https://github.com/bgzou/motion-runner-arch-review-20261122/blob/main/architecture/architecture-design.html`。GPT 应以 `.md` 为权威文本，HTML 只作对照。

## 4. 本地文件

| 文件 | 用途 |
|---|---|
| `PROMPT_FOR_GPT.md` | 任务书源文件 |
| `CONTEXT_BRIEF.md` / `EVIDENCE_MAP.md` / `OPEN_QUESTIONS.md` / `GLOSSARY.md` | 输入元文档源文件 |
| `00_READ_ME_FIRST.md` / `README_REPO.md` | 仓库入口与 landing page；**内链按 GitHub 仓库根目录编写**，本地直接预览会有少量路径不匹配，以 `README.md` + `PROMPT_FOR_GPT.md` 为准 |
| `build_bundle.py` | 生成 `input_bundle/`（ASCII 路径、链接重写、MANIFEST/SHA256） |
| `push_github.ps1` | 用 Git Data API 把 `input_bundle/` 一次性推到 GitHub |
| `input_bundle/` | 待上传副本；**不要直接改这里**，改源文件后重新生成 |

## 5. 更新流程

```powershell
# 1) 改源文档（本目录或 02_架构设计/ 等）
# 2) 重新生成输入包（会自动重写相对链接、生成 MANIFEST/SHA256）
python .\build_bundle.py

# 3) 推到 GitHub（需要 gh 登录 bgzou，repo scope）
& .\push_github.ps1
```

`build_bundle.py` 会：

- 按固定映射复制 40+ 份源文件到 ASCII 路径；
- 汇总 89 个 MC 接口为 `MC_INTERFACE_CATALOG.md`；
- 重写复制件中的相对链接，使它们在 GitHub 仓库内可点击；
- 为未上传的大文件生成 `reference/NOT_INCLUDED.md` 指向；
- 生成 `MANIFEST.csv` 与 `SHA256SUMS.txt`。

## 6. 校验结果（2026-11-22）

| 检查 | 结果 |
|---|---|
| 仓库 blob 数 | 66 |
| `MANIFEST.csv` 条目 | 64（不含 MANIFEST/SHA256 自身） |
| 输入包相对链接 | 216 条，0 断链 |
| Prompt 内 GitHub 链接 | 32 个唯一路径，0 缺失 |
| 默认分支 | `main` |
| `.bootstrap` | 最新树中不存在 |

## 7. GPT 生成物归档与评审（2026-11-22）

网页版 GPT 已按 Prompt 返回六部分（D0–D16）：

- [归档索引 + 文件校验和](output/20261122_6parts/README.md)
- [六部分输出目录](output/20261122_6parts/)
- [详细评审意见（87/100）](output/20261122_6parts/REVIEW.md)
- [V1.1 定点修订 Prompt（给 GPT）](PROMPT_FOR_GPT_V1.1_REVISION.md)

结论：可作为下一轮设计评审基线，**不能作为代码冻结或实机安全批准基线**。主要待修：`can_exit` 执行位置与 5 ms 截止、启动安全态、HAL 合同、6 处 schema/命名不一致；详见评审意见的 P0/P1 清单。

## 8. V1.1 定点修订结果（2026-11-22）

GPT 已按 `PROMPT_FOR_GPT_V1.1_REVISION.md` 返回增量修订：

- [V1.1 归档索引 + 校验和](output/20261122_v1.1/README.md)
- [V1.1 详细评审（91/100）](output/20261122_v1.1/REVIEW_V1.1.md)
- 核心增量：`PartA-E` 九项替换、`HAL_CONTRACT.md`、`SCHEMA_CANON.md`、`proto/`、`schemas/`、16 关节 examples、36 个 SIL/合同测试。

结论：**P0-2/P0-3/P0-4 基本闭环，P0-1 方向正确但仍有“`can_exit` 在 `step` 前发布 READY”的竞态**；可开始编码，不能上机。详见评审意见。

## 9. V1.1 合并阅读版（总文档 + 分 Part）

- [合并版说明与文件地图](output/20261122_v1.1/merged/README.md)
- [V1.1 全文合并版（D0–D16）](output/20261122_v1.1/merged/Collie_MC_V1.1_Full_D0-D16.md)
- 分 Part：[Part1](output/20261122_v1.1/merged/Part1_D0-D2_执行摘要_架构总览_领域模型.md)｜[Part2](output/20261122_v1.1/merged/Part2_D3-D4_Runner框架_PolicyManager.md)｜[Part3](output/20261122_v1.1/merged/Part3_D5-D6_每拍链路_上下游接口.md)｜[Part4](output/20261122_v1.1/merged/Part4_D7-D8_安全_并发实时.md)｜[Part5](output/20261122_v1.1/merged/Part5_D9-D12_配置资产_观测回放_测试_网络安全.md)｜[Part6](output/20261122_v1.1/merged/Part6_D13-D16_ADR_风险_路线图_评审清单.md)
- 附录：[A. HAL 合同](output/20261122_v1.1/merged/Appendix_A_HAL_Contract.md)｜[B. Schema Canon](output/20261122_v1.1/merged/Appendix_B_Schema_Canon.md)｜[C. 协议/示例/测试索引](output/20261122_v1.1/merged/Appendix_C_Protocol_Examples_Tests.md)

V1.0 原稿仍在 `output/20261122_6parts/`，未改动；V1.1 原始变更单在 `output/20261122_v1.1/Collie_MC_V1.1_20261122/`。

## 10. V1.2 讲解 + HTML Deck 任务书

- **GitHub 入口**：<https://github.com/bgzou/motion-runner-arch-review-20261122/blob/main/v1.1/00_READ_ME_FIRST.md>
- **启动指令（GitHub 在线版）**：[GPT_LAUNCH_PROMPT.md](GPT_LAUNCH_PROMPT.md) — 直接发链接，不需要先上传附件。
- **一次性全交付版（推荐）**：[PROMPT_FOR_GPT_V1.2_ALL_IN_ONE.md](PROMPT_FOR_GPT_V1.2_ALL_IN_ONE.md)
  - 让 GPT 一次做完：Big Picture + 概念深潜 + Part1–6 细化 patch + `04_ARCHITECTURE_REVIEW.html` + 融合指南 + 自检。
  - 输出 13 个文件，分两套：**A. 报告融合包**（Big Picture/概念深潜/Part patch/融合指南/自检）和 **B. 独立 HTML Deck**（`04_ARCHITECTURE_REVIEW.html`，单独演示，不并入报告）。
  - 每个文件带 `FILE:` 头，Part 细化带 `TARGET/ANCHOR/MODE` patch 头，便于后续融入 V1.1 报告。
  - 若长度不够，按 §8.2 续写，不删后面的交付物。
- 分阶段版：[PROMPT_FOR_GPT_V1.2_EXPLAIN_AND_DECK.md](PROMPT_FOR_GPT_V1.2_EXPLAIN_AND_DECK.md)（先 Stage 1，适合想先确认大图景时用）。

## 11. 自审阅指南

- [精读计划：8 个 session、2–3 天](DEEP_READ_PLAN.md)
- [审阅记录表（可复制填写）](REVIEW_SHEET.md)
- [快速定位指南（30 分钟/2 小时版）](REVIEW_GUIDE.md)

建议不要从全文第一页开始读：先读 [V1.1 详细评审](output/20261122_v1.1/REVIEW_V1.1.md) 的 §1–§2，再按精读计划的 Session 1–8 推进，每个 session 写 5–10 行笔记。

## 12. V1.2 讲解合并版与新版 Deck（2026-11-23）

GPT 的 V1.2 交付已审阅并合并：

- [V1.2 包入口](output/20261123_v1.2/README.md)
- [V1.2 审阅意见（A 套 92 / HTML 60 / 综合 86）](output/20261123_v1.2/REVIEW_V1.2.md)
- [V1.2 讲解合并全文](output/20261123_v1.2/merged/Collie_MC_V1.2_Full_D0-D16_Explained.md)
- [V1.2 合并版入口](output/20261123_v1.2/merged/00_READ_ME_FIRST.md)
- [新版 19 页图解 Deck](output/20261123_v1.2/04_ARCHITECTURE_REVIEW_v2.html) + [讲法说明](output/20261123_v1.2/DECK_GUIDE.md)
- [ADR-25：策略推理 50 Hz](../02_架构设计/02_Runner与策略/ADR-25_策略频率50Hz.md)：训练 `dt=0.02`；Worker 50 Hz、RT 200 Hz ZOH、15/20 ms 预算、25 ms TTL；V1.3 已替换正文。

结论：V1.2 的 Big Picture/概念解释/36 个 Part patch 已并入 V1.1，生成 V1.2 讲解合并版；旧 GPT HTML 保留对照，新版用 inline SVG 重做主图/进程/时间轴/Q2B/急停/四钥匙/HAL/状态机/配置树。

## 13. V1.3 50 Hz 频率修订（2026-11-23）

训练侧确认 `dt=0.02`，V1.2 的 100 Hz 基线已替换为 50 Hz：

- [V1.3 包入口](output/20261123_v1.3/README.md)
- [V1.3 评审意见](output/20261123_v1.3/REVIEW_V1.3.md)
- [V1.3 全文](output/20261123_v1.3/merged/Collie_MC_V1.3_Full_D0-D16_50Hz.md)
- [V1.3 合并版入口](output/20261123_v1.3/merged/00_READ_ME_FIRST.md)
- [V1.3 50 Hz 图解 Deck](output/20261123_v1.3/04_ARCHITECTURE_REVIEW_v3_50Hz.html) + [讲法说明](output/20261123_v1.3/DECK_GUIDE.md)

口径：50 Hz 策略 / 50 Hz Worker / 200 Hz RT / ZOH / 15/20 ms 预算 / 25 ms TTL；T1 的 100 Hz 证据保留对照；`can_exit` P0 仍未修。

## 14. V2 重写任务书（先全貌、再模块、再接口）

- [PROMPT_FOR_GPT_V2_RESTRUCTURE.md](PROMPT_FOR_GPT_V2_RESTRUCTURE.md)：不再让 GPT 做版本 merge，而是按“概念地图 → 核心模块 → 接口矩阵 → 横切”重写；正文禁止 `Part 1（D0–D2）`，旧编号只放附录映射。
- 关键修正：`RunnerManifest` 包含 `RunnerSpec/ObsSpec/ActionSpec/AssetRef/GoldenRef/Ownership/Lifecycle`；`RobotDescription/Release` 是外部引用；`Runner` 是运行时实例；`ActionBundle` 是 Action 的组合，不是执行阶段。
- 要求 GPT 先只交 `00_OUTLINE_AND_MAP.md`（Stage 1），确认概念层级和目录后再写模块正文。

## 15. V2 Stage 1–3 归档与审阅（2026-11-23）

GPT 的 Stage 1–3 交付已归档到：

- [归档入口](output/20261123_v2_stage1-3/README.md)
- [审阅意见：Stage 3 需先修 N.5/N.6 接口方向](output/20261123_v2_stage1-3/REVIEW_V2_STAGE1-3.md)
- [自审指南（90 分钟/半天路线）](output/20261123_v2_stage1-3/REVIEW_GUIDE.md) + [可填审阅表 CSV](output/20261123_v2_stage1-3/REVIEW_SHEET_V2_STAGE1-3.csv)
- [怎么讲：5 个故事、12 页、30/60/90 分钟](output/20261123_v2_stage1-3/PRESENTATION_GUIDE.md)
- [原始 zip](output/20261123_v2_stage1-3/source/Collie_MC_V2_Stage1-3_All_Deliverables.zip)
- [14 个模块章 + 03_INTERFACES.md](output/20261123_v2_stage1-3/deliverables/)
- [桌面小修版 01_OVERVIEW / 11_rt_snapshot](output/20261123_v2_stage1-3/edits/)

结论：Stage 1/2 通过；Stage 3 内容可用，但 04/05/08/13 等章的 N.5/N.6 有接口方向错误，多模块章的小节编号跳号；先做 Stage 3.1 定向修订，再进 Stage 4。

## 16. 接口设计任务书（MC ↔ 大脑/小脑导航/跟随）

- [PROMPT_FOR_GPT_INTERFACE_DESIGN.md](PROMPT_FOR_GPT_INTERFACE_DESIGN.md)：把外部系统接口与内部算法 API 分两层；`跟随&导航系统接口文档_v1.0.md` 只作内部算法参考；外部仍用 `set_input_source + locomotion/velocity`。
- [Stage 1 归档与审阅](output/20261129_interface_design/README.md)：v1/v2/v3、MC 边界（94）、补课讲义（93）、审阅与学习路线、内部 API 附录、MC 所有权矩阵。
- [MC 接口边界](output/20261129_interface_design/00_MC_INTERFACE_BOUNDARY.md) + [补课讲义](output/20261129_interface_design/00_PRIMER_FOR_NON_SOFTWARE.md) + [你的学习路线](output/20261129_interface_design/READING_GUIDE_FOR_MC_OWNER.md)。
- [MC 接口负责人版任务书](PROMPT_FOR_GPT_MC_INTERFACE.md)：从“整个系统接口”收敛为 MC 自有合同 + 对端义务 + 待谈项；并已上传到 GitHub `interface-design/`。
- [非软件背景补课讲义任务书](PROMPT_FOR_GPT_PRIMER.md)：让 GPT 生成 `00_PRIMER_FOR_NON_SOFTWARE.md`，用类比讲清接口/API/状态/租约/两个指令面。
- [下一步 MC 边界任务书](PROMPT_FOR_GPT_MC_INTERFACE_STAGE1.md)：只写 `00_MC_INTERFACE_BOUNDARY.md`，不写字段、不替对端拍板。

## 17. 注意

- 仓库是 **Public**，包含 T1 真机配置、内网 IP、逆向分析。不要往里放账号、密钥、真实凭据；当前包已检查，未发现密码/私钥。
- 如果之后要放敏感数据，改用私有仓库 + 本地/企业版 GPT；网页版 GPT 无法访问私有仓库。
- T1 数值只用于对标，不是 Collie 的标定值；GPT 若把 T1 数字当 Collie 事实，直接纠正它。

## 18. T1 牵手跟随机制输入包（2026-11-27）

面向"判定 / 切换 / 速度解算"三问的专项输入包，复用 2026-11-25 的公开仓库，放在 `handheld/` 子目录：

- 仓库：<https://github.com/bgzou/t1-mc-config-switch-design-20261125/tree/main/handheld>
- 本地：[20261127_handheld/](20261127_handheld/)，任务书 [01_PROMPT_FOR_GPT.md](20261127_handheld/bundle_src/01_PROMPT_FOR_GPT.md)，可直接粘贴的 [PROMPT_TO_COPY.txt](20261127_handheld/input_bundle/PROMPT_TO_COPY.txt)
- 证据：`arm_drag` 全字段（WBC/GIMBAL，t2d0/t1d5）、`animation_player` 五档、`action_ruler` 的 102→10/11→300、`held_state` 5 态、14 条任务规则、ONNX IO、**UC3 真机日志摘录**（`c2_events.log`：held 在 300 内多次 on/off，动作不变）
- 规模：120 文件 / 约 1.8 MB；`raw/INDEX.md` 逐文件说明，`raw/NOT_INCLUDED.md` 列出未打包内容
- 结论基线：[T1 牵手跟随机制深度分析](../02_架构设计/01_总体架构/T1牵手跟随机制深度分析.md)（假设稿，**不是**证据；包内 `raw/analysis/` 同文）

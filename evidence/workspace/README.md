# T1 运控架构分析 · 项目总览

> 目标：以启元 T1 Pro 的真机证据为参照，完成 **Collie 轮足机器人运控（MC）软件架构**设计，核心交付是 **Runner 框架**——它向下唯一写关节，向上承接任务/导航/安全，向内管理策略资产与切换。

本仓库不是代码仓库，而是**架构设计与证据库**：文档、真机配置、接口 IDL、模型清单与逆向分析集中在这里；代码实现落在 `roboto_origin-main` 对应的工程中。

---

## 1. 先读什么

| 顺序 | 文档 | 为什么读 |
|---|---|---|
| 1 | [运控软件架构设计说明书](02_架构设计/01_总体架构/运控软件架构设计说明书.md) | 最短的 4+1 视图交付版，先建立“两种行为 + 一页纸接口”的整体印象 |
| 2 | [Collie 运控策略 / Runner 架构对接总稿](02_架构设计/02_Runner与策略/Collie运控策略Runner架构对接总稿.md) | **当前 Runner 方向的主文档**：边界、接口、逐拍链路、切换、配置、验收 |
| 3 | [第 3 章 系统总体架构（HTML）](03_参考库/qiliang_T1Pro报告库/docs/design/ppt/architecture-design.html) | 三大子系统职责划分的完整论证，适合通读与评审 |
| 4 | [T1 运控架构详解](02_架构设计/01_总体架构/T1运控架构详解.md) | T1 真机架构的深度逆向：双板、三机、频率金字塔、三台状态机 |
| 5 | [T1 运控安全设计详解](02_架构设计/03_安全与切换/T1运控安全设计详解.md) 与 [三链路设计分析](02_架构设计/03_安全与切换/运控三链路设计分析-安全切换整形.md) | 安全、切换、整形三条链路的失效模型与工程做法 |
| 6 | [运控 Runner 接口与数据链路设计](02_架构设计/02_Runner与策略/运控Runner接口与数据链路设计.md) | 需要落到字段、tensor、golden fixture 时看这份 |
| 7 | [GPT 架构评审任务](05_GPT架构评审/README.md) | 用网页版 GPT 做完整 Runner 框架设计时的输入包与 prompt |

> 只想快速判断“Runner 该怎么分层”：读第 1、2 份即可；要做接口评审：加读第 6 份与 `04_真机与模型数据/` 下的 IDL。

---

## 2. 目录地图

```text
T1运控架构分析/
├─ README.md                     ← 当前文件：总览与导航
├─ 00_项目治理/                  ← 目录规范、迁移记录、文档清单
├─ 01_需求与场景/                ← 需求原文、对外接口与场景交互
├─ 02_架构设计/                  ← 我们自己的架构设计文档（按主题分）
│  ├─ 01_总体架构/
│  ├─ 02_Runner与策略/
│  ├─ 03_安全与切换/
│  └─ 04_图表/
├─ 03_参考库/                    ← 参考与证据，不是我们的设计结论
│  ├─ qiliang_T1Pro报告库/           ← 独立 git 仓库：特性设计说明书 + T1 逆向 + SDK
│  ├─ 历史分析报告/              ← 早期 HTML 报告及文本化版本（raw / text）
│  └─ roboto_origin-main/        ← 开源参考实现（2.1 GB，仅本地）
├─ 04_真机与模型数据/            ← 真机 YAML / IDL / ONNX / 模型清单
│  ├─ 真机资料/
│  └─ 运控模型库/
├─ 05_GPT架构评审/               ← 给 GPT 的输入包、prompt、上传脚本与清单
├─ 06_工具脚本/                  ← 生成/修订文档与图表的历史脚本
├─ 07_SO逆向分析/                ← 共享库逆向：清单、符号、YAML 模式、日志归属、综合报告（交接入口）
└─ 99_归档/                      ← 旧版本与重复文件，不作为当前结论
```

**放置规则**：新写的设计文档进 `02_架构设计/<主题>/`；引用外部资料进 `03_参考库/`；真机配置/模型进 `04_真机与模型数据/`；一次性生成脚本进 `06_工具脚本/`；过期版本进 `99_归档/`。详细规范见 [目录规范](00_项目治理/目录规范.md)。

---

## 3. 文档权威级别

| 级别 | 含义 | 代表文档 |
|---|---|---|
| **A. 当前主文档** | 评审基线，结论以此为准；冲突时优先 | [Collie Runner 对接总稿](02_架构设计/02_Runner与策略/Collie运控策略Runner架构对接总稿.md)、[运控软件架构设计说明书](02_架构设计/01_总体架构/运控软件架构设计说明书.md)、[第 3 章架构](03_参考库/qiliang_T1Pro报告库/docs/design/quadruped-feature-spec/architecture-design.md) |
| **B. 专题设计** | 对某一领域的深入设计，需与 A 对齐 | [Runner 接口与数据链路](02_架构设计/02_Runner与策略/运控Runner接口与数据链路设计.md)、[T1 安全设计](02_架构设计/03_安全与切换/T1运控安全设计详解.md)、[三链路](02_架构设计/03_安全与切换/运控三链路设计分析-安全切换整形.md)、[T1 策略切换前后处理](07_SO逆向分析/12_深挖/10_策略切换前后处理详解.md)、[T1 命令链与 MC 补偿偏置](07_SO逆向分析/12_深挖/09_命令链与MC补偿偏置详解.md) |
| **C. 参考/逆向证据** | 用于对标与取证，不代表 Collie 最终决策 | [T1 架构详解](02_架构设计/01_总体架构/T1运控架构详解.md)、[T1 牵手跟随机制深度分析](02_架构设计/01_总体架构/T1牵手跟随机制深度分析.md)、[T1 被抱起检测与阻尼接管机制分析](02_架构设计/01_总体架构/T1被抱起检测与阻尼接管机制分析.md)、`03_参考库/qiliang_T1Pro报告库/docs/primebot/`、真机 YAML/IDL |
| **D. 历史/归档** | 已被取代，仅供追溯 | [早期 Runner 对接说明](02_架构设计/02_Runner与策略/运控策略Runner架构对接说明.md)、`99_归档/` |

证据标注沿用现有约定：

- **[实证]**：本地 YAML、IDL、ONNX、源码或二进制符号可直接核对；
- **[建议]**：Collie 待评审的实现契约；
- **[待定]**：需要本体、训练、产品或安全验收后才能冻结的数值/边界。

> T1 的 Action 数字、关节映射、模型尺度、阈值**不可直接复制**到 Collie；只能复用其架构关系与工程约束。

---

## 4. 当前架构结论（一页版）

1. **一个运控域，一个关节出口**：任务/导航/安全只表达意图，Runner 产出经 `JointMux → OutputGuard` 后，只有一个模块能写 `/aima/hal/joint/command`。
2. **三类上游接口**：离散 `ActionRequest`、连续 `BodyVelocityRef`、局部 `OverlayRequest`；安全事件是异步抢占，不走普通动作队列。
3. **Runner 不是 ONNX**：一个 Action 的完整资产 = 模型/算法 + `RunnerManifest` + 本体映射 + 观测/动作规格 + 进入/退出守卫 + 验收向量。
4. **三个静态包 + 一个每拍包**：`RobotDescription`、`RunnerManifest`、`ActionBundle`；每拍 `StepInput`。
5. **切换是状态机，不是模型插值**：`REQUESTED → PREPARING → WAIT_EXIT → ENTERING → TRANSITIONING → STABILIZING → RUNNING`，任一步失败进 `FAULT/SAFE`。
6. **安全独立于推理**：急停、反馈过期、NaN/Inf、越界、推理超时都必须能在不依赖 ONNX 返回的情况下进入安全输出。
7. **配置分三层**：系统级（速度源/动作图/安全限值）、Action 级（bundle/manifest）、策略级（obs/action spec），不得复制进每个 Runner。

更完整的论证、接口字段与验收契约见主文档。

---

## 5. 数据与证据

| 数据 | 位置 | 说明 |
|---|---|---|
| 真机接口 IDL | `04_真机与模型数据/真机资料/interface/aimdk_msgs/` | `.msg/.srv/.action`，MC 对外语义的直接证据 |
| 真机配置 | `04_真机与模型数据/真机资料/task_engine/cfg/`、`sm/cfg/`、`device_manager/cfg/` | Action 图、执行组、状态机、设备参数 |
| 模型库 | `04_真机与模型数据/运控模型库/` | 926 MB，含 ONNX 与配置；**不进 GitHub**，只上传清单与代表性配置 |
| T1 逆向 | `03_参考库/qiliang_T1Pro报告库/docs/primebot/` | 硬件/OS/SDK/启动链/线程模型 |
| 特性设计 | `03_参考库/qiliang_T1Pro报告库/docs/design/quadruped-feature-spec/` | 第 3/5/6/12 章：总体架构、任务引擎、感知、安全 |
| 早期报告 | `03_参考库/历史分析报告/` | site35 / site200 的 HTML 与文本化版本 |

`真机资料` 与 `运控模型库` 是**只读证据**：可以引用、比对，不要在整理过程中改内容。新增实测数据请另建日期目录。

---

## 6. 维护约定

- 新文档必须写：**目的 / 读者 / 范围 / 证据级别 / 与现有文档关系**，放在文件头部。
- 结论性数字必须能追到证据文件；推测写 `[建议]` 或 `[待定]`，不要写成既成事实。
- 文档改名或移动后，必须更新本 README 与 [迁移记录](00_项目治理/迁移记录.md)，并跑一次链接检查。
- `03_参考库/qiliang_T1Pro报告库` 是**独立 git 仓库**（`liqiliang9090/myrobot`），不要在里面直接改文件；需要改时在它自己的仓库提交。
- `03_参考库/roboto_origin-main` 是外部开源参考，2.1 GB，保留本地即可，不纳入本项目版本管理。

---

## 7. 给 GPT 的完整架构设计

**已上传的公开仓库**：<https://github.com/bgzou/motion-runner-arch-review-20261122>（66 个文件 / 约 3 MB / 单提交）

`05_GPT架构评审/` 下是可直接投喂网页版 GPT 的输入包：

- [评审说明与使用步骤](05_GPT架构评审/README.md)
- [Prompt（中文，含阅读顺序、交付物清单、评审 rubric）](05_GPT架构评审/PROMPT_FOR_GPT.md)
- [上下文综合](05_GPT架构评审/CONTEXT_BRIEF.md)
- [证据地图](05_GPT架构评审/EVIDENCE_MAP.md)
- [必须裁决的问题](05_GPT架构评审/OPEN_QUESTIONS.md)
- `05_GPT架构评审/input_bundle/`：按主题整理的 ASCII 路径副本，已推送 GitHub；
- `05_GPT架构评审/build_bundle.py` / `push_github.ps1`：生成与上传脚本。
- [GPT 六部分输出与详细评审](05_GPT架构评审/output/20261122_6parts/README.md)：V1.0 设计稿 87/100，已归档并逐项列出 P0/P1 待修点。
- [GPT V1.1 定点修订与评审](05_GPT架构评审/output/20261122_v1.1/README.md)：V1.1 修订稿 91/100，新增 HAL 合同、proto/schema、16 关节示例与 36 个 SIL 测试；仍有 1 个 `can_exit` 竞态待修。
- [精读计划（8 个 session / 2–3 天）](05_GPT架构评审/DEEP_READ_PLAN.md) 与 [审阅记录表](05_GPT架构评审/REVIEW_SHEET.md)：自己审架构时按这个节奏走，不要从全文第一页开始。
- [V1.1 合并阅读版（总文档 + 6 个 Part + 附录）](05_GPT架构评审/output/20261122_v1.1/merged/README.md)：V1.0 原稿保留，另有一套可直接通读的 V1.1。
- [V1.2 讲解 + HTML Deck 任务书（一次性全交付版）](05_GPT架构评审/PROMPT_FOR_GPT_V1.2_ALL_IN_ONE.md)：GPT 一次做完“大图景 + 概念深潜 + Part patch + 独立 HTML Deck”；报告融合包与独立演示分开。
- [V1.2 讲解合并版（总文档 + 6 Part + 附录）](05_GPT架构评审/output/20261123_v1.2/merged/00_READ_ME_FIRST.md)：V1.1 架构 + V1.2 导读/概念/36 patch，已合并。
- [V1.2 审阅意见（A 套 92 / HTML 60 / 综合 86）](05_GPT架构评审/output/20261123_v1.2/REVIEW_V1.2.md)：含 `quad_stop` 类型错误与 HTML 框图不足的详细分析。
- [新版 19 页图解 Deck](05_GPT架构评审/output/20261123_v1.2/04_ARCHITECTURE_REVIEW_v2.html)：inline SVG 主图/进程/时间轴/Q2B/急停/四钥匙/HAL/状态机/配置树。
- [ADR-25：Collie 策略推理采用 50 Hz](02_架构设计/02_Runner与策略/ADR-25_策略频率50Hz.md)：训练 `dt=0.02`；Worker 50 Hz、RT 200 Hz、ZOH 发布、15/20 ms 预算、25 ms TTL；V1.3 已按此替换。
- [V1.3 50 Hz 频率修订版（总文档 + 6 Part + 附录）](05_GPT架构评审/output/20261123_v1.3/merged/00_READ_ME_FIRST.md)：V1.2 讲解 + 50 Hz 频率合同，已合并。
- [V1.3 评审意见](05_GPT架构评审/output/20261123_v1.3/REVIEW_V1.3.md)：改点、TTL/预算、P0 与 HIL 风险。
- [V1.3 50 Hz 图解 Deck](05_GPT架构评审/output/20261123_v1.3/04_ARCHITECTURE_REVIEW_v3_50Hz.html)：19 页，第 2/3/4/9/10 页已按 50 Hz/20 ms/15 ms 重画。
- [V2 重写任务书（先全貌、再模块、再接口）](05_GPT架构评审/PROMPT_FOR_GPT_V2_RESTRUCTURE.md)：修正 `RunnerManifest`/`ObsSpec`/`ActionSpec` 层级；正文禁止旧 Part/D 编号，先只交 `00_OUTLINE_AND_MAP.md`。
- [V2 Stage 1–3 归档与审阅](05_GPT架构评审/output/20261123_v2_stage1-3/README.md)：18 份 GPT 文档已归档；Stage 1/2 通过，Stage 3 的 N.5/N.6 接口方向与多模块章编号需先做 Stage 3.1 修订。
- [接口设计任务书（MC ↔ 大脑/小脑导航/跟随）](05_GPT架构评审/PROMPT_FOR_GPT_INTERFACE_DESIGN.md)：复用现有 GitHub 仓库；外部接口与内部跟随/导航算法 API 分两层，避免把 `execute_speed_cmd` 当 MC 合同。
- [接口设计 Stage 1 归档与审阅](05_GPT架构评审/output/20261129_interface_design/README.md)：v1/v2/v3 矩阵 + 参考文档原文 + 内部 API 附录 + MC 所有权矩阵。
- [MC 接口负责人版任务书](05_GPT架构评审/PROMPT_FOR_GPT_MC_INTERFACE.md)：只定义 MC 自有合同、对端义务和待谈项，不替大脑/小脑内部领域拍板。
- [非软件背景补课讲义任务书](05_GPT架构评审/PROMPT_FOR_GPT_PRIMER.md)：让 GPT 生成 `00_PRIMER_FOR_NON_SOFTWARE.md`，用类比讲清接口/API/状态/租约/两个指令面。
- [下一步 MC 边界任务书](05_GPT架构评审/PROMPT_FOR_GPT_MC_INTERFACE_STAGE1.md)：只写 `00_MC_INTERFACE_BOUNDARY.md`。
- [MC 接口边界（GPT 交付）](05_GPT架构评审/output/20261129_interface_design/00_MC_INTERFACE_BOUNDARY.md) + [补课讲义](05_GPT架构评审/output/20261129_interface_design/00_PRIMER_FOR_NON_SOFTWARE.md) + [你的学习路线](05_GPT架构评审/output/20261129_interface_design/READING_GUIDE_FOR_MC_OWNER.md)。
- [V1.2 分阶段版任务书](05_GPT架构评审/PROMPT_FOR_GPT_V1.2_EXPLAIN_AND_DECK.md)：想先只确认大图景时用。
- [T1 MC YAML + 模型切换设计评审（2026-11-25）](05_GPT架构评审/20261125_yaml_switch/input_bundle/README.md)：公开仓库 <https://github.com/bgzou/t1-mc-config-switch-design-20261125>（205 文件 / 约 5.6 MB；仓库名不含 Collie）；输入包含 T1 全量策略/动作/切换配置、6 份变身重力包络、roboparty_deploy 基线、当前 Collie 基线；可直接复制的 prompt 见 `PROMPT_TO_COPY.txt`。
- [运控模型一页 PPT 输入包（2026-12-08）](05_GPT架构评审/20261208_model_onepager/README.md)：讲"需要哪些模型 / 每个模型什么方案 / 固定参数 / 开发进展 / 三个竞争力方向"；4 族 9 个模型位置、4+1 现役策略、九道闸门、DreamWaQ/RoboGauge/SSR 三个锚点；GPT 交付单文件 HTML（重点是这一页的文案）。公开仓库 <https://github.com/bgzou/motion-model-onepager-20261208>（40 文件 / 约 0.3 MB），本地同构快照见 `repo/`，打包 `Collie_模型一页PPT_输入包_20261208.zip`。
- [T1 牵手跟随机制分析输入包（2026-11-27）](05_GPT架构评审/20261127_handheld/bundle_src/README.md)：复用同一公开仓库的 `handheld/` 子目录（<https://github.com/bgzou/t1-mc-config-switch-design-20261125/tree/main/handheld>，120 文件 / 约 1.8 MB）；证据含 `arm_drag` 全字段、`animation_player` 五档、`action_ruler` 准入路径、`held_state` 接口、ONNX IO、**UC3 真机日志摘录**（held 在 300 内多次 on/off、动作不变）；任务书与可粘贴 prompt 见 `20261127_handheld/bundle_src/01_PROMPT_FOR_GPT.md` 与 `input_bundle/PROMPT_TO_COPY.txt`。

GPT 的任务不是“润色现有文档”，而是**基于 T1 证据与 Collie 约束，从零产出一份可评审、可落地的 Runner 框架软件架构设计**，并对未决问题做显式裁决。核心要求：一个关节出口、一套策略契约、一条可回放的每拍链路、一条不依赖推理的安全路径。

> 仓库为 Public，包含真机配置与内网 IP；已检查未发现密码/私钥。若要放敏感数据，应改用私有仓库或企业版 GPT。

---

*最近整理：2026-12-01。目录与链接变更见 [迁移记录](00_项目治理/迁移记录.md)。*

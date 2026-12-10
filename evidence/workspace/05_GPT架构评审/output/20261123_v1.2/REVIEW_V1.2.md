# 评审意见：GPT V1.2《架构讲透 + 独立 Deck》交付包

**评审对象**：`Collie_MC_V1.2_13_Deliverables.zip`（2026-11-23）
**评审基线**：V1.1 合并版 + V1.2 任务书 + `REVIEW_V1.1.md`
**评审结论**：**A 套（Big Picture/概念解释/Part 补丁/融合指南）质量高，可以并入报告；B 套 HTML 不合格，需要重做，不建议直接拿去讲。**

> **频率补充（2026-11-23）**：训练侧确认 **50 Hz**（`dt=0.02`）。V1.2 正文里的 100 Hz/10 ms 是 T1 基线，不是 Collie 的最终频率；新基线（50 Hz 策略、50 Hz Worker、200 Hz RT、ZOH、15/20 ms、25 ms TTL）见 [ADR-25](../../../02_架构设计/02_Runner与策略/ADR-25_策略频率50Hz.md)。本文其余评审意见仍成立；V1.3 已按 ADR-25 生成，见 `../20261123_v1.3/REVIEW_V1.3.md`。

**评分**：

| 部分 | 分数 | 判断 |
|---|---:|---|
| A. 报告融合包 | **92/100** | 讲得清楚、补丁可合并、边界诚实 |
| B. 独立 HTML Deck | **60/100** | 能翻页、能备注，但没有真正的架构图，视觉/信息层次弱 |
| 综合 | **86/100** | A 套可用；B 套重做 |

---

## 1. 先说结论

### 做得好的

1. **根因诊断准确**：不是“再解释一遍术语”，而是指出“先术语后故事、概念不知道住哪、多维混层、图没有读法、配置没有包”。这正是我作为非软件背景读者的卡点。
2. **Running Example 统一**：上电 UNKNOWN → 站立 → 跟随 → Q2B → 双足手势 → B2Q → 急停 → 复位，一条线贯穿 Big Picture、概念篇、补丁和 Deck。
3. **概念篇真的讲透了**：HAL、D1.3 逻辑模块、五个责任区、ControlLease/四把钥匙、RunnerManifest、8 类 Runner、三条时序、五主体、四级配置，均有“是什么/为什么/不是什么/例子/位置/失败/自测”。
4. **8 类 Runner 的二维矩阵讲清楚了**：4×6 是坐标，不是 24 个实现；`WheelDriveRunner` 与 `RlLocomotionRunner` 的区别、同格复用 `TransitionRunner` 都讲明白了。
5. **36 个 patch 的锚点质量高**：我逐块核对，36 个 `BLOCK_ID` 唯一，36 个 `ANCHOR` 在 V1.1 合并版中**全部精确匹配 1 次**，没有锚点漂移；全部是 insert-before/after，没有 replace-section，合并风险低。
6. **融合指南专业**：文件级映射、依赖顺序、冲突裁决、BEGIN/END 回滚标记、合并后验收清单都有。
7. **自检诚实**：明确 P0 未修、36/36 是 SIL/合同不是系统测试、不能上机。

### 不能接受的

1. **HTML 没有真正的“架构图”**。29 页里 **0 个 `<svg>`、0 个 `<img>`**；主图是纵向卡片列表（第 2 页）、数据链是 7 个盒子横排（第 11 页）、安全是 5 个卡片（第 17 页）、配置是 4 行列表（第 18 页）。没有箭头、分层边界、时序 lifeline、状态迁移边、配置引用树。作为“架构评审 Deck”，这是不合格的。
2. **`quad_stop` 的教学示例自相矛盾**：概念篇把 `quad_stop` 写成 `execution_kind=ONNX, behavior_role=TRANSITION, class_id=TransitionRunner, asset.kind=MODEL`，Part5 文件树也放 `models/quad_stop.onnx.placeholder`；但 V1.1 明确说 `quad_stop` 可演示“无 ONNX 的 BUILTIN 契约”，而且“停止”不应是 TRANSITION。这个错误会直接误导读者理解 Manifest 和 8 Runner 分类。
3. **`06_SELF_CHECK` 对 HTML 的“浏览器验证”只验证了导航**（01→02→10、N/O/A），没有验证“图是否真的表达架构”；它把“能翻页”当成了“Deck 可讲”。这是过度自评。

---

## 2. 我实际做了什么验证

### 2.1 36 个 patch

- 解析 6 个 `03_PART_ENRICHMENT` 文件；
- 统计 **36 个唯一 BLOCK_ID**；
- 对 V1.1 合并版逐行匹配 36 个 `ANCHOR`：**36/36 精确匹配 1 次，0 个漂移**；
- `MODE` 只有 `insert-before` / `insert-after`，没有 `replace-section`；
- 已按块插入 V1.2 合并版，生成 `BEGIN_V12/END_V12` 标记 39 对（36 patch + 导读 + 附录 D + 附录 E）。

### 2.2 HTML

- Chrome headless 实际渲染了第 1、2、10、11、17、18 页；
- 页面能正常显示、无外链、无报错；
- 但第 2 页是“5 行卡片 + 4 个 flow pill”，不是五层图；第 11 页是 7 个盒子横排，没有 Actor/时间轴；第 17 页是 5 个卡片，没有状态迁移箭头；第 18 页是 4 层列表，没有文件树/引用关系。
- 结论：**视觉上像“文字 PPT”，不像“架构评审图”**。

### 2.3 合并结果

已生成：

- `Collie_MC_V1.2_Full_D0-D16_Explained.md`（约 12.9 万字，202 KB）
- `Part1_D0-D2.md` … `Part6_D13-D16.md`
- `00_导读.md`、`Appendix_A/B/C`、`Appendix_D_Concept_Deep_Dive.md`、`Appendix_E_Self_Check.md`
- V1.1 原稿未改动。

---

## 3. 具体问题清单

### P1：`quad_stop` 类型错误（已在合并版修正）

**原文**（`02_CONCEPT_DEEP_DIVE.md` 第 120 行等）：

> `quad_stop` 的 Manifest 写 `execution_kind=ONNX,behavior_role=TRANSITION,class_id=TransitionRunner`，`asset.kind=MODEL`。

**问题**：

- V1.1 明确说 `quad_stop` 可用于演示“无 ONNX 的 BUILTIN 契约”；
- “停止”不是形态过渡（TRANSITION），不应占用 `TransitionRunner`；
- 这会和 8 Runner 矩阵中的 `(CLASSICAL,POSE)→ClassicalPoseRunner` 冲突。

**修正**（合并版已做）：

- `execution_kind=CLASSICAL`
- `behavior_role=POSE`
- `class_id=ClassicalPoseRunner`
- `asset.kind=BUILTIN`，不加载 ONNX
- `models/quad_stop.onnx.placeholder` → `builtin/quad_stop.yaml`
- 概念篇、Part5 文件树、Manifest 示例、Mermaid 图同步修正

> 原 GPT 交付包保留不改，便于对照；合并版在文件头和 `REVIEW_V1.2` 中注明“审阅修正”。

### P1：HTML 缺少真正的架构图（需重做）

当前 29 页的主要视觉元素：

| 页 | 当前 | 应该 |
|---|---|---|
| 2 五层主图 | 5 行卡片 + 4 个流 pill | 5 层带箭头/边界；四流用不同颜色/线型；三时钟标在右侧 |
| 5 四进程 | 卡片 | 进程/线程时间轴 + 唯一 writer 突出 |
| 10 八 Runner | 表格 | 4×6 矩阵 + 8 个场景标注；同一 class 复用关系 |
| 11 数据链 | 7 个盒子横排 | Actor/时间轴/数据对象；Worker 100Hz 与 RT 200Hz 分道 |
| 12–14 时序 | 步骤列表 | 真正的 sequenceDiagram（lifeline/箭头/alt 分支） |
| 15 四钥匙 | 卡片 | 一条请求路径上四个检查点 |
| 16 HAL | 卡片 | 软件边界/设备边界/保护边界三层图 |
| 17 安全 | 5 个卡片 | 状态机（节点+迁移边+条件） |
| 18 配置 | 4 行列表 | 文件树 + 引用箭头 + 加载顺序 |
| 21 路线 | 列表 | 时间轴/阶段门 |

**没有专门的 HTML Deck skill**：当前可用 skill 是 Office/Word/Excel/PPTX 等，不覆盖“HTML 演示设计”。所以这块要么由我重做，要么用 `office-pptx` 做 PPTX；但你要的是 HTML，我建议直接重做一套 inline SVG 的 HTML。

### P2：`06_SELF_CHECK` 的 HTML 验证表述过强

- 原文：“Chromium 中确认 01→02→10 页按键切换；N 显示 notes、O 总览/关闭、A 跳附录；无需网络资源。”
- 这是**交互验证**，不是**视觉/信息验证**。
- 建议改成：“已验证导航/备注/打印；未验证每页图是否准确表达架构；第 2/11/17/18 页需重做图。”

### P2：部分示例仍是“教学占位”，但容易被当成真实契约

- `demo16` 16 关节明确非 Collie，OK；
- `quad_stop` 的 `hash: PLACEHOLDER`、`release=CANDIDATE`，OK；
- 但 `models/quad_stop.onnx.placeholder` 与 `quad_stop` 的 ONNX 类型错误叠加，会让人误以为“停止也需要 ONNX”。合并版已修正。

### P2：Big Picture/概念篇偏长

- `01_BIG_PICTURE` 350 行、`02_CONCEPT` 719 行；对“2 分钟讲清楚”的目标偏重。
- 建议保留一份“1 页版/5 分钟版”，把细节留在附录；Deck 里只放五幕 + 五层 + 四钥匙 + 8 Runner 场景表。

---

## 4. 评分细表

| 维度 | 满分 | 得分 | 说明 |
|---|---:|---:|---|
| 根因诊断 | 10 | 9 | 准确，能让我点头 |
| 大图景/故事 | 15 | 13 | 五幕/五层/四流/三时钟，但篇幅偏长 |
| 概念解释 | 20 | 19 | 24 项九宫格，HAL/Manifest/8 Runner/时序/配置都讲到 |
| 8 Runner 场景 | 10 | 9 | 二维矩阵 + 场景表；`quad_stop` 示例扣分 |
| 三条时序 | 10 | 8 | 逐箭头解释好；但无真实图/竞态图仍弱 |
| 四级配置 | 10 | 8 | 文件树/引用/加载顺序有；`quad_stop` 类型错 |
| Part patch | 10 | 10 | 36/36 锚点唯一，insert-only |
| 融合指南 | 5 | 5 | 映射/顺序/回滚/验收完整 |
| HTML Deck | 15 | 6 | 能翻页、能备注，但没有架构图；视觉弱 |
| 边界/诚实 | 5 | 5 | P0/36 测试/不能上机都写明 |
| **合计** | **100** | **86** | A 套 92，B 套 60 |

---

## 5. 合并决定

**A 套：合并。** 已生成 V1.2 讲解合并版，保留 V1.1 原稿；36 个 patch 全插入，导读前置，概念篇/自检作为附录 D/E；`quad_stop` 教学错误已修正并标注。

**B 套：不合并，重做。** 旧 HTML 只保留为“GPT 原始交付”对照；新 Deck 用 inline SVG 重画主图、进程/线程、Runner 矩阵、10ms/5ms 时序、Q2B/急停时序、四钥匙、HAL 边界、安全状态机、配置树、路线图。新 Deck 仍是独立演示，不并入报告。

**重做结果（已生成）**：`04_ARCHITECTURE_REVIEW_v2.html`，19 页，17 个 inline SVG，含 5/15/30 分钟讲法与 8 个追问（`DECK_GUIDE.md`）。初评 **82/100**：图和层次已经成立；仍需要在真实投影/会议室确认字号、颜色和翻页，不能替代正式视觉设计。

---

## 6. 下一步

1. 用重做的 `04_ARCHITECTURE_REVIEW_v2.html` 替换旧 Deck；
2. 你按 `00_READ_ME_FIRST` 读 V1.2 合并版，先看 `00_导读`、`Part2` 的 8 Runner/时序、`Part5` 的配置包；
3. 如果 V1.2 报告方向 OK，再决定是否把 P0 `can_exit` 修成 V1.3 运行时合同（那是代码/合同变更，不是讲解变更）。

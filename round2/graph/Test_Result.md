# V1.4 工具验收记录

> 本文件按时间顺序记录每一轮实际执行过的测试。各章节里的数量是该轮当时的数据，不是当前值；**当前状态以最后一节“2026-12-10 运镜接口确认”为准**（37 Action / 93 显式边 / 100 展开边）。

## 数据与构建

- Excel 原始数据读取并重新生成 HTML、JSON、YAML、Mermaid、CSV：通过。
- 36 个 Action、102 条显式边、98 条规则展开边，合计 200 条候选边：通过。
- 当前结构检查：0 个错误，5 个提醒。
- 无效目标 Action 引用、重复 Edge ID：测试中被检查器识别。
- 内存数据新增 Action、正常入边/出边、新分组：通过结构检查；缺少公共异常规则时产生提醒。测试数据未写入正式交付。

## 浏览器功能

使用系统 Chromium headless、1600×1000 窗口，直接将生成的 HTML 内容载入页面（测试环境的 file:// 导航受管理员策略阻止）。

- 分组全局图：通过。
- Action ID 搜索、点击 Q2B_TRANSITION、开启异常路由筛选：通过。
- 点击边显示详情：通过。
- 36×36 路由矩阵、点击矩阵单元格：通过。
- 拓扑路径查询：通过。
- 路由表搜索 E001：通过。
- 公共规则页、点击 REC-01 查看展开边：通过。
- 结构检查页：通过。
- 上述交互过程未发现 JavaScript 页面异常。

未做 Windows 实机双击/企业浏览器兼容性测试；未做机器人控制、动力学验证、真实动作执行或硬件安全验收。图中边均为候选设计。

## 2026-12-06 双足示教范围修订复测（历史）

### 数据与构建

- `python build.py` 退出码 0；当前数据：36 个 Action、102 条显式边（其中 6 条禁用）、98 条公共规则展开边，合计 200 条候选边；7 个 Profile、5 条公共规则、8 个 Scenario。
- 结构检查：0 个错误、5 个提醒；6 条禁用边均未进入有效场景。
- `TEACH_DRAG` 有效入边 2 条（E083、E084），有效出边 5 条显式边（E085、E086、E087、E091、E092）+ REC-04/REC-05 两条规则展开异常边。
- 四足示教入边 E080-E082 与四足末态回边 E088-E090 均为禁用，ID 保留。
- 本次构建同时把 Excel 中已有的 `类别` 文本同步到派生文件；该项不属于本轮路由修改。
- 构建脚本统一以 UTF-8/LF 写出文本派生文件，避免 Windows 下 CRLF 造成全文件差异；JSON/YAML/HTML/MD/CSV 内容不变。

### 浏览器

- 使用 Chrome 158（headless）通过 CDP 驱动，本地 `python -m http.server 8765 --bind 127.0.0.1` 载入 `Action_Graph.html`。
- 33 项断言全部通过：页面加载、36 个 Action 导航、统计 102/98、`TEACH_DRAG` 搜索与详情、2 条入边/5 条显式出边/2 条规则展开出边、禁用筛选 6 条、矩阵默认隐藏禁用边、禁用筛选显示四足边、REC-04/05 展开、E084/E086 路径、四足经 Q2B 到双足后再示教的候选路径、分组图渲染、无外部网络请求、无 JavaScript 异常或控制台错误。
- 换行符规范化后对最终 HTML 复测 15 项冒烟检查（加载、统计、`TEACH_DRAG` 边数、禁用筛选、矩阵、E086 路径、无外部请求/脚本错误），全部通过。
- 截图人工检查：详情页显示“双足控制”、入边 2、出边 7（含 2 条规则展开）、异常出边 3；局部图包含 6 条当前筛选边。
- 未做 Windows 实机双击/企业浏览器策略兼容性复测；未做机器人控制、动力学、物理可达性、真实示教或硬件安全验收。任务路径搜索仅为图论候选。

## 2026-12-06 形态边界清理复测（历史）

### 数据与构建

- `python build.py` 退出码 0；当前数据：36 个 Action、90 条显式边（无禁用边）、98 条公共规则展开边，合计 188 条候选边；7 个 Profile、5 条公共规则、8 个 Scenario、7 条 Dependency。
- 结构检查：0 个错误、5 个提醒；删除的边均未出现在任何 Scenario 中，无悬空引用。
- 删除 12 条跨形态/无效边：E032（动作库→四足坐下）、E034/E035（四足动作库→UPPER_BODY_RETURN_HOME_PD）、E064-E066（UPPER_BODY_RETURN_HOME_PD→四足姿态）、E080-E082/E088-E090（四足示教）。
- `UPPER_BODY_RETURN_HOME_PD` 改为仅双轮足上肢回位；四足入口/出口已删除，依赖条件改为“仅双足上下文；四足不适用”，I02 同步更新。
- `QUAD_ACTION_PLAYBACK` 仅保留四足内部交接：E028-E030 入边、E031/E033 出边；不再有双足或共享上肢回位边。
- `DAMPING_SAFE` 的授权复位边 E099-E102 增加形态上下文（`form=QUAD/BIPED`、`return_anchor`），guard 增加“当前形态与目标一致”。

### 浏览器

- 使用 Chrome 158（headless）通过 CDP 驱动，本地 `python -m http.server 8765 --bind 127.0.0.1` 载入 `Action_Graph.html`。
- 24 项断言全部通过：页面加载、36 个 Action 导航、统计 90/98、`QUAD_ACTION_PLAYBACK` 3 入/6 出、`UPPER_BODY_RETURN_HOME_PD` 6 入/4 出、`TEACH_DRAG` 2 入/7 出、四足/双足直连矩阵为空、无残留禁用边、E099/E102 复位上下文、E086 路径、无外部网络请求、无 JavaScript 异常或控制台错误。
- 未做 Windows 实机双击/企业浏览器策略兼容性复测；未做机器人控制、动力学、物理可达性或硬件安全验收。任务路径搜索仅为图论候选。

## 2026-12-06 恢复出口展示与设计文档（历史）

### 展示与文档

- 新增人工维护文档：[docs/README.md](docs/README.md)、[docs/Collie_Action_Graph_Design.md](docs/Collie_Action_Graph_Design.md)、[docs/Collie_Action_Switching_Design.md](docs/Collie_Action_Switching_Design.md)，参考 V1.3 交付文档的组织方式，但按当前 V1.4 数据重写。
- Action 详情新增“出边类型：正常/中断/异常/恢复/复位”统计，并在存在恢复/复位边时提示：这类边不是普通任务“正常”边。
- 局部邻接图新增“双向邻居（同时有入边和出边）”区域，避免同时是入边邻居和出边邻居的节点被只放在入边列；Action 详情同时给出双向邻居摘要，例如 `QUAD_STAND（入 REC-01::QUAD_STAND；出 E093）`。
- 恢复/复位筛选增加 tooltip；设计检查表新增“复位出”列；任务路径说明明确不包含恢复/复位边。
- 本轮未修改 `Action_Design.xlsx` 或任何 Route；`QUAD_STAND_RECOVERY_PD → QUAD_STAND` 的 E093 原本就是 `恢复` 边，数据没有缺失。

### 浏览器

- 使用 Chrome 158（headless）通过 CDP 驱动，本地 `python -m http.server 8765 --bind 127.0.0.1` 载入 `Action_Graph.html`。
- 恢复出口专项 9 项断言通过：E093 存在；详情显示“恢复 1”；出现“双向邻居”区域；E093 在图中可见；恢复/复位筛选 tooltip 正确；无脚本错误。
- 双向邻居摘要 5 项断言通过：`QUAD_STAND（入 REC-01::QUAD_STAND；出 E093）`、恢复计数、E093 图标签、双向区域和无脚本错误。
- 综合 UI 19 项断言通过：统计 90/98、36 个 Action、无“通用动作”组、`QUAD_STAND_RECOVERY_PD`/`TEACH_DRAG`/`UPPER_BODY_RETURN_HOME_PD`/`QUAD_ACTION_PLAYBACK` 出入边、四足/双足直连矩阵为空、检查表“复位出”、`DAMPING_SAFE` 4 条复位出边、任务路径说明、无外部请求、无 JavaScript 异常/控制台错误。
- 未做 Windows 实机双击/企业浏览器策略兼容性复测；未做机器人控制、动力学、物理可达性或硬件安全验收。恢复出口存在不代表恢复轨迹或阈值已经验证。任务路径搜索仅为图论候选。

## 2026-12-06 动作库/变身恢复/全身退出语义修订（历史）

### 数据与构建

- `python build.py` 退出码 0；当前数据：36 个 Action、89 条显式边（无禁用边）、98 条公共规则展开边，合计 187 条候选边；7 个 Profile、5 条公共规则、8 个 Scenario、7 条 Dependency；0 错误、5 提醒。
- 恢复 `E032`：`QUAD_ACTION_PLAYBACK → QUAD_SIT`，资源末态按动作声明可为站立/坐下/趴下。
- 删除 `E045`/`E046`：取消 ABORT 失败后再切目标侧 COMPLETE 的二次兜底；ABORT 失败直接进入 `DAMPING_SAFE`/`PASSIVE_OUTPUT`。
- 明确 `Q2B_ABORT`/`B2Q_ABORT` 为源侧回退，`Q2B_COMPLETE`/`B2Q_COMPLETE` 为初始失败决策的目标侧受控完成；E041-E044 的事件和 context 标注 SOURCE_ABORT / TARGET_COMPLETE，E047-E050 事件改为源侧/目标侧完成。
- `BIPED_FULLBODY_TO_BALANCE` 改为全身平衡 RL 退出策略语义，优先级 P1→P2；ID 的 `_PD` 作为历史命名保留。`BIPED_FULL_BODY_RL` 正常退出文本和 E074/E075 guard 同步；`BIPED_FULLBODY_PREPARE_PD` 明确仅做初态姿态准备。
- `QUAD_POSE_ABORT_TO_SUPPORT_PD` 明确不是回退上一姿态：按 `source_action + phase`、当前支撑/接触和可逆性选择源/目标/第三锚点，从实测状态重新规划；E095-E097 的 guard/context 同步，新增 I11；新增 I12 记录全身 RL 退出策略训练需求。
- 文档 [docs/README.md](docs/README.md)、[docs/Collie_Action_Graph_Design.md](docs/Collie_Action_Graph_Design.md)、[docs/Collie_Action_Switching_Design.md](docs/Collie_Action_Switching_Design.md) 已同步。

### 浏览器

- 使用 Chrome 158（headless）通过 CDP 驱动，本地 `python -m http.server 8765 --bind 127.0.0.1` 载入 `Action_Graph.html`。
- 15 项断言全部通过：统计 89/98、`QUAD_ACTION_PLAYBACK` 3 入/7 出且含 E032、Q2B/B2Q ABORT 无 E045/E046、COMPLETE 目标侧命名、`BIPED_FULLBODY_TO_BALANCE` P2/RL 语义、`QUAD_POSE_ABORT` 非简单回退与 E095-E097、矩阵中 ABORT→COMPLETE 为空、动作库→坐姿为 1、无外部请求、无 JavaScript 异常/控制台错误。
- 未做 Windows 实机双击/企业浏览器策略兼容性复测；未做机器人控制、动力学、物理可达性或硬件安全验收。全身 RL 退出策略、POSE_ABORT 锚点选择和阈值仍待验证。

## 2026-12-07 全身退出 ID 与姿态回退兜底（历史）

### 数据与构建

- `python build.py` 退出码 0；当前数据仍为 36 个 Action、89 条显式边、98 条规则展开边、合计 187 条候选边；0 错误、5 提醒。
- `BIPED_FULLBODY_TO_BALANCE_PD` 重命名为 `BIPED_FULLBODY_TO_BALANCE`，同步更新 E074/E075/E077、REC-04/05 的源列表、OpenIssue I12、文档和所有生成文件；V1.3 历史追溯表保留旧 ID。
- 新 Action 明确实现方式：按 `skill_id` 训练专用全身平衡 RL 退出策略，观测/动作覆盖全身 q/dq、机身状态、轮速、接触/支撑和 phase；输出限幅与安全检查；从实测状态初始化并进入平衡基座接管域；优先级 P2，未验证前不开放。
- `QUAD_POSE_ABORT_TO_SUPPORT_PD` 明确两种处理：源 transition 检测轻微异常时自行重规划继续；重规划不可行/异常升级时由本 Action 兜底，**默认回退该过渡的源锚点**，不规划目标侧或第三锚点。
- E095-E097 的 event/guard/context 改为按源锚点映射：ST→SI 回 ST、SI→ST 回 SI、ST→LI 回 ST、LI→ST 回 LI、SI→LI 回 SI、LI→SI 回 LI；REC-03 guard/context 同步，I11 更新。
- E042/E044 保留；ABORT→COMPLETE 二次兜底仍删除。

### 浏览器

- 使用 Chrome 158（headless）通过 CDP 驱动，本地 `python -m http.server 8765 --bind 127.0.0.1` 载入 `Action_Graph.html`。
- 12 项断言全部通过：统计 89/98、新 ID 存在且为 P2、旧 ID 搜索无结果、E074/E075/E077 已切换、姿态回退文本与 E095-E097、E042/E044 矩阵连接存在、ABORT→COMPLETE 仍为空、无外部请求、无 JavaScript 异常/控制台错误。
- 未做 Windows 实机双击/企业浏览器策略兼容性复测；未做机器人控制、动力学、物理可达性或硬件安全验收。RL 退出策略、姿态回退 profile 和阈值仍待验证。

## 2026-12-07 CSV 仅从平衡基座进入（历史）

### 数据与构建

- `python build.py` 退出码 0；当前数据：36 个 Action、88 条显式边、98 条规则展开边、合计 186 条候选边；0 错误、5 提醒。
- 删除 E055（`BIPED_HAND_GUIDED → BIPED_BALANCE_CSV_OVERLAY`）；CSV 只保留 E056（`BIPED_RL_BALANCE_BASE → BIPED_BALANCE_CSV_OVERLAY`）。
- `BIPED_BALANCE_CSV_OVERLAY` 启动要求改为优先从 BASE 直接进入；若当前在 HAND_GUIDED，先经 E052 退出交互至 BASE，再进入 CSV，不在 HAND 上直接叠加。
- E056 guard/context 改为“从 BASE 直接进入；HAND 交互已退出/外力映射未激活；零速平衡；上肢首帧兼容”，context 为 `form=BIPED；source_mode=BASE；entry=CSV`。
- S01 改为 `E003;E005;E036;E037;E056`，不再经过 E051/E055；说明改为“从平衡基座直接进入 CSV；不经 BIPED_HAND_GUIDED”。
- 文档 [docs/Collie_Action_Graph_Design.md](docs/Collie_Action_Graph_Design.md)、[docs/Collie_Action_Switching_Design.md](docs/Collie_Action_Switching_Design.md)、[docs/README.md](docs/README.md)、[AGENTS.md](AGENTS.md)、[README.md](README.md) 同步。

### 浏览器

- 使用 Chrome 158（headless）通过 CDP 驱动，本地 `python -m http.server 8765 --bind 127.0.0.1` 载入 `Action_Graph.html`。
- 12 项断言全部通过：统计 88/98、CSV 仅有 E056 入边、CSV 1 入/6 出/3 异常、HAND 无 E055、矩阵中 HAND→CSV 为空、BASE→CSV 为 1、S01 路径为 E003;E005;E036;E037;E056、HAND→CSV 自动路径为 E052;E056、无外部请求、无 JavaScript 异常/控制台错误。
- 未做 Windows 实机双击/企业浏览器策略兼容性复测；未做机器人控制、动力学、物理可达性或硬件安全验收。CSV 首帧兼容、牵手映射关闭和零速平衡仍需实机验证。

## 2026-12-07 需求清单参数回填（当前）

### 数据与构建

- `python build.py` 退出码 0；当前数据仍为 36 个 Action、88 条显式边、98 条规则展开边、合计 186 条候选边；0 错误、5 提醒。
- Actions 新增 `关键参数（需求清单 V0.83）` 列（第 U 列，追加在既有列之后，未改变原表头顺序），36/36 个 Action 已回填。
- 数值按 `关联需求` 从 `Collie需求清单_D0-D19_V0.83.csv` 提取；保留需求编号与“暂按/待冻结/待标定”标记；无量化阈值的 Action 明确写“无量化阈值”。
- 示例：`QUAD_ROLLING` 含极速 3m/s、室内≤1.5m/s、台阶≤17cm、坡≤30°、负载 5kg、静音≤45dB@1m、停障≥0.35m/0.45m；`QUAD_LEASH_FOLLOW` 含 5~15N、>40N、<150ms；`BIPED_HAND_GUIDED` 含 3~5N、>25N、0.2~1.0m/s。
- 新增 I13，记录参数回填与冻结状态；暂定数值不得视为已验证或冻结阈值。
- 文档 [AGENTS.md](AGENTS.md)、[README.md](README.md)、[docs/README.md](docs/README.md)、[docs/Collie_Action_Graph_Design.md](docs/Collie_Action_Graph_Design.md)、[docs/Collie_Action_Switching_Design.md](docs/Collie_Action_Switching_Design.md) 同步。

### 浏览器

- 使用 Chrome 158（headless）通过 CDP 驱动，本地 `python -m http.server 8765 --bind 127.0.0.1` 载入 `Action_Graph.html`。
- 10 项断言全部通过：统计 88/98、36 个 Action、36/36 有参数、`QUAD_ROLLING` 参数字段可见、`QUAD_LEASH_FOLLOW` 力/响应参数、`BIPED_HAND_GUIDED` 力/速度参数、无量化阈值标记、I13 可见、无外部请求、无 JavaScript 异常/控制台错误。
- 参数细节补充后复测 6 项通过：36/36 回填、`QUAD_ROLLING` 含≥95%/h 与“双足严禁载物”、`QUAD_FALL_RECOVERY` 含“严禁儿童骑乘”、I13、无脚本错误。
- 未做 Windows 实机双击/企业浏览器策略兼容性复测；未做机器人控制、动力学、物理可达性或硬件安全验收。需求清单数值是产品基线，不是控制参数冻结值。

## 2026-12-08 Action Switch 全量边（当前）

### 数据与构建

- `python build.py` 退出码 0；设计合同不变：36 个 Action、88 条显式边、98 条规则展开边、合计 186 条候选边；0 错误、5 提醒。
- `Action_Design.xlsx` 末尾新增 4 个 Sheet：`Signals` 16 行、`Guards` 209 行、`ProfileParams` 32 行、`Scopes` 11 行；未改现有 Sheet 名/表头/列顺序，现有 8 个 Sheet 逐项比对一致。
- `python build.py --emit-switch-config` 退出码 0；生成 `action_switch/`：36 ActionSpec、89 Transition（88 显式 + 1 硬件合同）、7 Profile、209 GuardSet、5 RecoveryRule、11 Scope、36 OwnershipSpec。
- GuardSet 中 201 个 `expression` 为空（pending），8 个有 AST：E005、E036、E056、E060、E099、HW 旁路、`G_QUAD_STAND_ENTRY`、`G_QUAD_STAND_STABLE`。
- 所有 Action/Transition/Profile/RecoveryRule 为 `under_review` / `runtime_enabled: false`；`DAMPING_SAFE terminal=false, latched=true`；`PASSIVE_OUTPUT terminal=true`；复位边 `initiator=brain` + `reset_bypass` + `SafetyManager` 授权 + `reset_policy`。
- `action_switch/` 下 11 个 YAML 文件全部通过 PyYAML 解析；`switch_config.py` 通过 `py_compile`。
- 投影语义检查通过：89 条 Transition、Action/Profile/Guard/Scope 引用存在；PASSIVE 无软件普通后继；复位边带 `form`/`return_anchor`；AST 引用的 signal 均存在。
- 未做 JSON Schema 全量校验（包内 schema 仅作参考）；未做 SIL/HIL/真机。

### 浏览器

- `Action_Graph.html` 边详情新增“结构化准入/准出”链接，指向 `Action_Switch_Review.html#edge/<id>`；`Action_Switch_Review.html` 边详情新增“在设计图中查看”，指向 `Action_Graph.html#edge/<id>`。两边均支持 `#edge/E056` 直达。
- 使用 Chrome 158（headless）+ CDP，`file:///.../Action_Switch_Review.html` 载入；页面 5 个 tab、89 条边列表、E056 详情（准入三段 / Guard / Profile / 超时 / 失败 / 原文）、`#edge/E056` hash 直达均正常。
- 交互测试通过：点“边”tab、点 E056、打开 `G_EDGE_E056`（Guard 详情显示 AST 与 `edge:E056` 引用）；勾“标记已看”+写备注后 `localStorage` 记录为 `{reviewed:true,note:"CDP 测试备注"}`，进度变为“已看 1/89”，详情滚动位置保持；搜索 `E056` 命中 1 条；Action tab 可打开 `TEACH_DRAG` 并显示双足/上肢/四足边界；Guard tab 显示 209 行；问题页 9 条；无 JavaScript 异常/控制台错误。
- `Action_Graph.html#edge/E056` 验证通过：详情显示“路由 E056”，并出现“结构化准入/准出”链接。
- 导出测试通过：分别点击“导出 JSON / 导出 CSV”，下载 `action-switch-review-0.3.0-all-edges.json` 与 `.csv`；JSON 含 `config_version`/`exported_at`/`items`，CSV 带 UTF-8 BOM 和表头。
- 未做 Firefox/Safari、企业浏览器策略、移动端布局、真实机器人和 SIL/HIL 测试；评审记录只存本机浏览器，不代表设计数据已修改。

## 2026-12-10 新增 D6-06 运镜 Action（历史；已被下节替代）

### 数据与构建

- 新增 `BIPED_CAMERA_MOVE_WBC`（双轮足 WBC 上半身运镜，P0，双足控制组，调用方=大脑/运控内部，非终端、非锁存）：下半身复用 `BIPED_RL_BALANCE_BASE`，上半身由 WBC 按运镜模板做末端位姿控制；与 CSV 逐帧回放、示教零力矩拖动区分。
- 新增 5 条显式边：E103（BASE→运镜，正常，OVERLAY）、E104（运镜完成且末态兼容→BASE，正常，OVERLAY）、E105（运镜完成需回位→`UPPER_BODY_RETURN_HOME_PD`，正常，OVERLAY）、E106（用户取消→HOME，中断，OVERLAY）、E107（持续外力阻挡→`BIPED_UPPER_BODY_COMPLIANT_HOLD`，异常，RECOVERY）。
- `REC-04`/`REC-05` 的 `sources` 追加 `BIPED_CAMERA_MOVE_WBC`（展开边 +2）。
- 新增 Dependency（→BASE，持续基座）、Scenario S09（E103;E104）与 S10（E107;E061;E063）、OpenIssue I14（运镜 WBC 末端位姿与云台协同）。
- 新增 6 个 Signal（WBC 任务/末端位姿/跟踪误差/云台载荷标定/云台链路/运镜模板）与 8 个 Guard（新 Action 的 entry/exit/stable + 5 条边），共 217 个 GuardSet；E103 写入 AST（form/active_action/hand_guidance/payload_calibrated/template_valid/零速），AST 共 9 个、pending 208 个。
- `python build.py` 退出码 0：37 个 Action、93 条显式边、100 条展开边、合计 193 条候选边；7 Profile、8 Dependency、10 Scenario、14 OpenIssue；结构检查 0 错误、5 提醒（未新增提醒）。
- `python build.py --emit-switch-config` 退出码 0：37 ActionSpec、94 Transition（93 显式 + 1 硬件合同）、7 Profile、217 GuardSet、5 RecoveryRule、11 Scope、37 OwnershipSpec；全部 `under_review` / `runtime_enabled: false`。
- `switch_config.py`：新增 Action 归入 OVERLAY 与双足 base+upper scope；OVERLAY 的 `release_policy` 改为按目标判定（回 BASE=`release_overlay_keep_base`，其余 `return_to_anchor`）；`validate()` 期望条数改为“显式边数 + 1”，不再写死。

### 浏览器

- `Action_Switch_Review.html`：94 条边、37 个 Action、217 个 Guard；`#edge/E103` 直达正常，边条件显示 AST（`camera.payload_calibrated`、`resource.camera_template_valid` 等），目标入口 Guard 指向 `G_BIPED_CAMERA_MOVE_WBC_ENTRY`；搜索 `E105` 命中 1 条；Action 页可打开 `BIPED_CAMERA_MOVE_WBC` 并显示 WBC/scope；问题页 10 条，含运镜待验证提示；0 控制台错误。
- `Action_Graph.html`：统计 37/93/100/5/7/0；`#edge/E103` 直达详情，出现“结构化准入/准出”，链接为 `Action_Switch_Review.html#edge/E103`；搜索 `CAMERA` 可定位新 Action；0 控制台错误。
- 未做 Firefox/Safari、企业浏览器策略、移动端布局测试；未做真机、SIL/HIL、WBC 末端跟踪或云台联动验证。运镜全部为 `待评审`，不开放。

## 2026-12-10 运镜接口确认（当前）

### 变更

- 口径修正：运镜解算在上游模块完成，运控不做运镜规划，只做准入准出与跟踪。原 `BIPED_CAMERA_MOVE_WBC`（WBC 语义）更名为 **`BIPED_CAMERA_MOVE`**，并在 Actions `来源` 记录旧 ID 映射。
- 接口：上肢 12 维绝对关节位置/速度 PD 目标（`q1..q6` rad、`dq1..dq6` rad/s，顺序 FL/FR 横滚/俯仰/肘，FL 为持云台侧），底盘 2 维 `forward` m/s / `yaw` rad/s（隔行发）；第 0 行 = HAL 保持目标；位置/速度均为绝对值；每轴前馈/刚度/阻尼来自 `gains`（样例 30/1.0）。
- 控制：下肢 `BIPED_RL_BALANCE_BASE` 跟踪速度指令，上肢 PD 跟踪关节目标。目标流周期不冻结（样例约 100/50 Hz 来自另一台机器人，以框架统一为准）；运控侧不自行假设频率。
- 边：E103–E107 全部保留，guard 文本改为目标流/PD 跟踪语义；退出时底盘速度指令必须归零并交回速度源仲裁。
- Signals：移除 4 个 WBC 语义信号（`upper.wbc_task_active`、`upper.end_effector_pose_valid`、`upper.wbc_tracking_error`、`resource.camera_template_valid`），新增 6 个（`camera.target_stream_valid`、`camera.target_age_ms`、`camera.target_rate_hz`、`camera.gains_loaded`、`upper.pd_tracking_error`、`upper.pd_saturated`）；共 24 个。
- `G_EDGE_E103` 的 AST 改为：form=biped、active_action=BASE、hand_guidance=false、payload_calibrated=true、target_stream_valid=true、gains_loaded=true、base 速度 norm≤阈值(pending)；其余 Guard 仍 pending。
- I14 改写为接口确认后的未验证项（跟踪误差/饱和阈值、断流超时、目标流周期对齐后的保持方式、gains 与速度上限、FL/FR 映射与真机方向）。
- 口径澄清：样例日志来自另一台机器人，仅作接口形状示例；Collie 的频率、方向、增益不据此冻结。

### 数据与构建

- `python build.py` 退出码 0：37 Action / 93 显式边 / 100 展开边 / 193 候选边；0 错误 5 提醒。
- `python build.py --emit-switch-config` 退出码 0：94 Transition / 217 GuardSet（9 AST、208 pending）/ 24 Signal / 37 Ownership；全部 `under_review` / `runtime_enabled=false`。
- 全库搜索确认无 `BIPED_CAMERA_MOVE_WBC` 残留（Actions/Routes/Dependencies/Guards/Signals/OpenIssues/生成物/文档）。
- 因更名同时修正了 `source_exit`/`target_entry` 的 `<id>.exit`/`.entry` 引用与 REC-04/REC-05 的 sources；首次构建报了 4 条“条件引用不一致”和 2 条“无效 Action 引用”，修正后 0 错误。

### 浏览器

- `Action_Switch_Review.html`：94 条边 / 37 Action / 217 Guard；`#edge/E103` 显示新 AST（含 `camera.target_stream_valid`、`camera.gains_loaded`）；Action 页显示 `BIPED_CAMERA_MOVE` 与“上肢 PD 跟踪 + 底盘速度跟踪”；问题页含运镜待验证提示；0 控制台错误。
- `Action_Graph.html`：37/93/100 统计；`#edge/E103` 详情正常，互跳链接指向评审页 E103。
- 未做真机、SIL/HIL、PD 跟踪或云台联动验证；运镜仍为 `待评审`、不开放。

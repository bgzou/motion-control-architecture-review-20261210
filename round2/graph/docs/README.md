# Collie Action Graph Manager · 设计文档索引

> 版本：V1.4 Review（2026-12-10 运镜接口确认后）
> 唯一设计数据源：[Action_Design.xlsx](../Action_Design.xlsx)  
> 本目录是人工维护的设计说明，不是运行时配置，也不替代 Excel 或自动生成的 [Action_Graph.md](../Action_Graph.md)。

## 1. 文档清单

| 文档 | 用途 |
|---|---|
| [Collie_Action_Graph_Design.md](Collie_Action_Graph_Design.md) | 全局 Action 组织、四足/双足正常路由、形态变换、异常恢复出口与当前数据快照 |
| [Collie_Action_Switching_Design.md](Collie_Action_Switching_Design.md) | 控制权、Profile、准入准出、Q2B/B2Q 恢复、CSV/运镜（含接口）/示教、测试与验收边界 |
| [Action_Switch_Config.md](Action_Switch_Config.md) | 全部显式边 + 1 硬件合同的运行时投影、文件/字段、复位语义、英文 token 映射与下一步 |
| [../Action_Switch_Review.html](../Action_Switch_Review.html) | 全部显式边 + 1 硬件合同的离线逐条评审页（边/Action/Guard、AST/pending、已看/有问题备注、JSON/CSV 导出） |
| [../AGENTS.md](../AGENTS.md) | 项目规则、Sheet 编辑合同、设计约束，以及 5.6 新增 Action/边端到端清单 |
| [../README.md](../README.md) | 构建、维护与文件说明 |
| [../Action_Graph.html](../Action_Graph.html) | 离线交互网页（全局图、邻接图、矩阵、路径、边表、规则页） |
| [../Action_Graph.md](../Action_Graph.md) | 按组自动生成的普通边 Mermaid，不作为唯一设计依据 |
| [../Action_Design.xlsx](../Action_Design.xlsx) | Action、Routes、Profiles、RecoveryRules、Dependencies、Scenarios、OpenIssues 的唯一来源；另有 Signals、Guards、ProfileParams、Scopes 四个 SwitchConfig 结构 Sheet |

## 2. 建议阅读顺序

1. 先读本索引和 [../README.md](../README.md)，了解构建方式与设计边界。
2. 读 [Collie_Action_Graph_Design.md](Collie_Action_Graph_Design.md)，建立四足/双足分组、正常路由和异常恢复出口的整体视图。
3. 读 [Collie_Action_Switching_Design.md](Collie_Action_Switching_Design.md)，核对控制权、Profile、准入准出和异常分流。
4. 用 [Action_Graph.html](../Action_Graph.html) 搜索具体 Action/Edge，逐条检查 guard、context、failure 和状态。
5. 评审运行时投影时，运行 `python build.py --emit-switch-config`，再用 [Action_Switch_Review.html](../Action_Switch_Review.html) 逐条看全部显式边 + 1 硬件合同，并导出评审记录；设计图与评审页可用 `#edge/E003` 互相跳转。
6. 修改设计时只改 Excel，然后运行 `python build.py`；本目录文档按需要同步，不手工修改生成文件。

## 3. 当前版本快照

- 37 个 Action；93 条显式边；100 条公共规则展开边；合计 193 条候选边。
- Actions 的 `关键参数（需求清单 V0.83）` 已回填 37/37；标注“暂按/待冻结/待标定”的数值不是已验证或冻结阈值（见 I13）。
- 7 个 Profile；5 条公共恢复规则；10 个 Scenario；8 条 Dependency；14 个 OpenIssue。
- 当前无 `禁用` 边；所有保留边为 `待评审`，没有 `已验证` 路由。
- 结构检查：0 错误、5 提醒。
- `action_switch/`：全部显式边 + 1 条硬件合同的运行时投影（37 ActionSpec、7 Profile、217 GuardSet、24 Signal、5 RecoveryRule），全部 `under_review` / `runtime_enabled: false`；由 `python build.py --emit-switch-config` 生成，详见 [Action_Switch_Config.md](Action_Switch_Config.md)。

## 4. 恢复/复位边的读法

恢复类动作**不是没有出口**，而是出口被归类为 `恢复` 或 `复位`，不是普通任务 `正常`：

- `正常`：正常任务完成或正常模式切换；任务路径搜索只使用这类显式边。
- `恢复`：恢复动作完成并通过稳定窗口后交回稳定状态，例如 `QUAD_STAND_RECOVERY_PD → QUAD_STAND`（E093）。
- `复位`：安全模式经故障清除、人工授权和当前形态确认后重新建立控制，例如 `DAMPING_SAFE → QUAD_STAND`（E099）。
- `异常`：异常分流或安全接管，例如进入 `QUAD_FALL_RECOVERY`、`DAMPING_SAFE`、`PASSIVE_OUTPUT`。

因此，网页中查看恢复动作时，需要保持“恢复/复位”筛选开启；只勾选“正常”会看不到这些完成边。`PASSIVE_OUTPUT` 是终端硬件安全状态，按设计没有普通后继。Action 详情还会显示“双向邻居”摘要，例如 `QUAD_STAND（入 REC-01::QUAD_STAND；出 E093）`，用于区分方向。

## 5. 维护约定

- 本目录文档是设计说明，不是自动生成物；设计数据变化后，涉及的原则、路由表或恢复出口应同步更新。
- 不要在文档中冻结未验证的阈值、超时、关节映射或物理域；未确认内容写“待冻结”或“待确认”。
- `Action_Graph.md` 由 `build.py` 按组生成，只用于快速浏览普通边；完整异常、恢复、复位边和上下文以 Excel 与 HTML 为准。
- 文档中的 Mermaid 只表达拓扑关系，不代表物理可行性或控制权已经交接。

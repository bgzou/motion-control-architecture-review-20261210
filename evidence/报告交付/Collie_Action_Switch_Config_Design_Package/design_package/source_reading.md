# Source reading record

## 源版本
GitHub `main` commit：`607338313fee874b6a39899b97d613a72dd78124`。

## 已打开并核对的仓库文件

### 8 份元文档
- `00_READ_ME_FIRST.md`
- `02_CONTEXT_BRIEF.md`
- `03_CONFIG_DESIGN_REQUIREMENTS.md`
- `04_ADMISSION_EXIT_REQUIREMENTS.md`
- `05_EVIDENCE_MAP.md`
- `06_OPEN_QUESTIONS.md`
- `07_GLOSSARY.md`
- `08_DELIVERABLE_SPEC.md`

### 数据与生成产物
- `data/Actions.csv`（36 行，21 列）
- `data/Routes.csv`（88 行，16 列）
- `data/Profiles.csv`（7 行）
- `data/RecoveryRules.csv`（5 行）
- `data/Dependencies.csv`（7 行）
- `data/Scenarios.csv`（8 行）
- `data/OpenIssues.csv`（13 行）
- `data/action_graph.yaml`、`data/action_graph.json`
- `data/sheet_summary.json`
- `data/Validation_Report.md`

### 设计说明与工具链
- `docs/Collie_Action_Graph_Design.md`
- `docs/Collie_Action_Switching_Design.md`
- `docs/AGENTS.md`
- `docs/PROJECT_README.md`
- 根目录 `build.py`

### T1 参考
- `reference/03_YAML_DESIGN_REQUIREMENTS.md`
- `reference/04_SWITCHING_DESIGN_REQUIREMENTS.md`
- `reference/T1_CONFIG_MAP.md`
- `reference/t1_configs/action_manager.yaml`
- `reference/t1_configs/action_ruler.yaml`
- `reference/t1_configs/action_setting.yaml`
- `reference/t1_configs/action_state.yaml`
- `reference/t1_configs/actions_transfer.yaml`
- `reference/t1_configs/rule_move.yaml`
- `reference/t1_configs/rule_posture.yaml`
- `reference/t1_configs/security_guard.yaml`
- `reference/t1_configs/t1_cfg.yaml`

## 未直接读取的内容与影响
- `source/Action_Design.xlsx` 仓库二进制原件未直接读取；当前使用仓库导出的 CSV、action_graph JSON/YAML、sheet_summary 与 build.py。真实工作簿格式、公式、隐藏列和单元格格式仍需实施 Agent 对照。
- 会话中挂载的本地旧工作簿不是仓库当前数据快照：其 Routes=102、OpenIssues=10，且保留旧 Action ID `BIPED_FULLBODY_TO_BALANCE_PD`。它只用于核对 36 个 Action 节点的主体字段；不用于 Routes/RecoveryRules/Dependencies/Scenarios/OpenIssues 生成。
- 本包只选取 Deliverable Spec 指定的 12 条显式 Route + 1 条 REC-05 硬件旁路作为 TransitionSpec 示例；不是 88 条完整运行时边导出。其余边按 mapping/build 规则生成。
- 所有源 Action/Route/RecoveryRule 仍待评审，0 条已验证；本包不声称物理可行或可部署。

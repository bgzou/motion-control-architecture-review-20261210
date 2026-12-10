# Collie Action Switch Config Design Package

**版本：** `0.1.0-design`  
**源仓库 commit：** `607338313fee874b6a39899b97d613a72dd78124`  
**状态：** `design_only_blocked_not_runtime_loadable`  
**适用对象：** Collie MC 配置契约 / Roboparty `roboparty_deploy` 框架输入  
**重要：** 本包不是机器人可直接加载的运行时配置；所有 Action/Transition/Recovery 仍为 `under_review`，运行时启用数为 0。

## 1. 内容

- `schema/action_switch.schema.json`：JSON Schema Draft 2020-12，定义 ActionSpec、TransitionSpec、ProfileSpec、GuardSet/Predicate、SignalSpec、RecoveryRule、Scope/Ownership 和各配置文档。
- `config/`：按对象拆分的 YAML 配置草案，使用普通 YAML；物理阈值、超时、频率、关节 Scope、phase map 均显式 `pending`。
- `examples/full_example.yaml`：单文件完整设计样例，含 36 Actions、13 个代表性 Transition（12 条显式边 + REC-05 硬件旁路）、7 Profiles、54 Signals、133 GuardSets、5 RecoveryRules、98 审计展开边。
- `examples/expanded_recovery_rules.yaml`：98 条审计展开边；不能作为无条件运行时边。
- `examples/bad_configs/`：12 个坏配置片段和预期错误码。
- `mapping/`：Actions/Routes/Profiles/RecoveryRules 每个源字段的映射、枚举映射、T1 迁移矩阵、88 条源 Route ID 清单、版本差异记录。
- `validation/`：可执行 schema + 语义校验器、46 个错误码、测试矩阵。
- `implementation/`：Excel Sheet/列改造、build.py 改造、运行时 Hook 合同和 Agent 实施清单。
- `open_questions.md`：Q1–Q16 设计裁决和 I01–I13 源待决问题。
- `source_reading.md`：实际阅读清单、未读取项和影响。

## 2. 源数据与版本边界

本包以 GitHub 仓库 `bgzou/action-switch-config-design-20261208` 的 `data/*.csv`、`data/action_graph.json/yaml`、`data/sheet_summary.json`、`data/Validation_Report.md` 和根目录 `build.py` 为依据。

仓库源快照：36 Actions、88 Routes、5 RecoveryRules、98 Recovery audit expansion、186 candidate edges、7 Profiles、7 Dependencies、8 Scenarios、13 OpenIssues、0 verified edges。

会话挂载的旧本地工作簿有 102 Routes、10 OpenIssues，且使用历史 ID `BIPED_FULLBODY_TO_BALANCE_PD`；它不是仓库当前快照。本包不使用它的 Routes/OpenIssues。Action 节点主体字段从该工作簿读取，36 个 Action ID 与仓库 CSV 对齐；末尾历史 ID 已显式映射为仓库当前 ID，见 `mapping/action_id_migration.csv`。仓库 `source/Action_Design.xlsx` 二进制原件未直接读取，实施时必须对照真实工作簿。

E003 的 `source_mode=R` 未在源材料定义，配置保留 raw 值并标记 UNKNOWN，不擅自映射为 ROLLING。

## 3. 本包不是全量运行时配置

`config/transitions.yaml` 和 `examples/full_example.yaml` 按交付要求提供 12 条显式边的代表性 TransitionSpec，加上 1 条 REC-05 硬件旁路合同；剩余 76 条显式 Route 的生成方式由 `mapping/excel_to_config.csv` 和 `implementation/build_py_change_list.md` 定义。完整 88 条源 Route ID 见 `mapping/source_route_inventory.csv`。

所有 Action/Transition/RecoveryRule 保持 `under_review` 且 `runtime_enabled=false`。pending 阈值不得按 0 或默认值执行。

## 4. 本地校验

Python 3.10+：

```bash
python -m pip install -r requirements.txt
python validation/validate_package.py
```

预期输出：`PASS`，列出对象数量，最后显示 Runtime-enabled Actions/Transitions/RecoveryRules: 0。

## 5. 使用顺序

1. 先读 `source_reading.md`、`open_questions.md` 和本 README。
2. 读 `schema/action_switch.schema.json` 与 `config/index.yaml`。
3. 对照真实 `Action_Design.xlsx`，确认本地文件版本、Sheet、表头、公式、隐藏列和 ID。
4. 先实现 Excel→结构化对象的生成映射，再实现 schema/语义校验；不要先把 YAML 接入机器人运行时。
5. 和 Roboparty 框架团队确认 `implementation/runtime_contract.md` 中 Hook 是否可提供。
6. 逐项冻结 Signals、Guards、Scope、Profile 参数和 timeout；补证据后再按状态机开放。
7. 完成 SIL/HIL/真机验证前，保持 runtime blocked。

## 6. 关键设计边界

- Action 是可调用行为；Route 是有向调度边；Profile 是小脑交接机制；Dependency 是控制组合；Scenario 是测试路径。
- 请求受理、准入、控制权交接、目标稳定是四个不同阶段。
- 普通等待/拒绝时保持必要源控制；硬件保护不等待普通准入。
- 每个 scope 单写者；handoff 原子更新 writer map + epoch；旧 epoch 写入拒绝。
- RecoveryRule 运行时按优先级/具体性选择；98 展开边仅用于审计。
- `PASSIVE_OUTPUT` 无软件普通后继；`DAMPING_SAFE` 复位必须带 `form` 和 `return_anchor`。
- T1 仅作结构参考；不复制 T1 阈值、拓扑、delay_ms 或任务仲裁语义。

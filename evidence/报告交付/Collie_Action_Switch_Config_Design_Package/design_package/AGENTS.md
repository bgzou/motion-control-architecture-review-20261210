# AGENTS.md — Action Switch Config Package

## 目标
按本包把 `Action_Design.xlsx` 的设计数据转换成可校验的 Action/Transition/Profile/Guard/Signal/Ownership/Recovery 配置。只设计配置契约，不改 Roboparty 框架内部架构，不设计 Runner/PolicyManager、线程或进程。

## 必读顺序
1. `README.md`
2. `source_reading.md`
3. `open_questions.md`
4. `schema/action_switch.schema.json`
5. `config/index.yaml`
6. `mapping/excel_to_config.csv`、`mapping/enum_mapping.csv`
7. `implementation/excel_change_list.md`
8. `implementation/build_py_change_list.md`
9. `implementation/runtime_contract.md`
10. `validation/test_cases.md`

## 绝对规则
- 先确认真实工作簿版本；不要把挂载的 102 Routes/10 OpenIssues 旧工作簿当作仓库当前 88/13 快照。
- 任何源数据修改都以用户明确要求为准；保留未涉及 ID、行、Sheet 和格式。
- 不得把自然语言条件自动编译为可执行 Predicate；必须由运控责任人确认 signal/unit/frame/阈值/持续时间。
- `pending` 不得转成 0、空字符串、默认阈值或 enabled。
- 所有当前 Action/Transition/RecoveryRule 保持 `under_review` 和 blocked；不得自动提升状态。
- `PASSIVE_OUTPUT` 不得有软件普通后继；`DAMPING_SAFE` reset 必须带 `form` + `return_anchor`。
- Q2B/B2Q 是跨形态正常切换唯一桥；ABORT/COMPLETE 必须互斥、按 phase/支撑状态选取。
- 98 Recovery expansion 是审计展开，不是 98 条无条件运行时边。
- `Dependency` 不能作为 Route；`Scenario` 不能授权运行。
- T1 配置只做 one-way mapping 参考；不复制 T1 数值、拓扑或 delay_ms 完成语义。
- 不自动提交/推送 Git，不上传企业数据，不连接机器人或部署。

## 修改流程
1. `git status --short`，备份用户未提交内容。
2. 按稳定 ID 定位 Action/Edge/Rule；检查入边、出边、公共恢复规则、Dependency、Scenario 和 OpenIssue。
3. 先改 Excel 结构化数据；必要时才改 build.py/schema。
4. 生成配置到 staging 目录；运行 JSON Schema + 语义校验 + diff + round-trip。
5. 失败不得覆盖旧包；报告 JSON Pointer、expected/actual、reason_code。
6. 验证源 writer hold、原子 epoch、单写者、目标 first tick、stable guard、recovery branch lock。
7. 输出变更前后差异、涉及 ID、未决项、测试结果和未执行项。

## 运行验证
```bash
python -m pip install -r requirements.txt
python validation/validate_package.py
```
校验 PASS 只代表本设计包结构和当前语义规则一致，不代表机器人物理安全或真机验证。

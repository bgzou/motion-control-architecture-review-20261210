# 语义校验规则与错误码使用

## 校验层次
1. JSON Schema：字段、类型、必填、枚举、递归 Predicate 结构。
2. 引用校验：Action/Profile/Guard/Signal/Scope/RecoveryRule/Sequence 引用。
3. 图校验：形态桥、PASSIVE terminal、kind 语义、平行边匹配。
4. 条件校验：Signal 类型/单位/frame、freshness、unknown policy、Guard 引用环。
5. Profile 校验：参数完整、单位匹配、precondition/complete/failure 合同。
6. Ownership 校验：scope 成员、base/overlay overlap、单 writer、epoch。
7. Recovery 校验：优先级、specificity、互斥、decision lock、ABORT/COMPLETE 互斥。
8. Lifecycle/release gate：review_status、evidence_ref、pending_count、runtime_availability。
9. Generation：source hash、config hash、diff、round-trip、atomic publish。

## 错误码
完整机器可读错误码见 `error_codes.csv`。每条错误记录至少包含：
`code`、`category`、`file_path`、`json_pointer`、`object_id`、`expected`、`actual`、`reason`。
安全关键字段 pending、对象 under_review、Hook 不兼容、RobotCapability 不匹配时，运行时默认拒绝。


## Predicate AST 允许操作符
`all`、`any`、`not`、`compare`、`between`、`in`、`within`、`rate`、`dwell`、`debounce`、`confidence`、`fresh`、`ref`。
- 禁止 eval、脚本、任意函数名、动态 import 和外部表达式。
- `between/rate/dwell/debounce/confidence/fresh` 的物理阈值、窗口、持续时间、置信度门限必须带单位并使用 PendingValue；pending 时不能放行。
- `within` 必须声明 frame 与 region_ref；不能只给无坐标系的位置数值。
- `ref` 只引用 GuardSet ID，构建期必须检查引用环。
- GuardSet 的 debounce/dwell/hysteresis/confidence_min 也是独立配置字段，当前全部 pending。

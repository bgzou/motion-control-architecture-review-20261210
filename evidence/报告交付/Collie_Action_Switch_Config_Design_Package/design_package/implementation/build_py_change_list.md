# build.py 改造清单（不设计框架内部代码）

## 当前 build.py 已有能力
- 标准库读取 XLSX；
- 检查 ID 唯一、Action/Profile/Route/Scenario 引用；
- 展开 RecoveryRules；
- 检查 PASSIVE_OUTPUT 后继、场景端点连续；
- 生成 action_graph JSON/YAML、HTML、Mermaid、Route_Test_Matrix、Validation_Report。
- 当前 YAML 是设计合同 JSON 子集，不是运行时配置。

## 建议的构建流水线
`read_xlsx → normalize_source → stable_id_registry → compile_design_objects → compile_guard_ast → compile_profile_params → compile_transitions → compile_recovery_rules → JSONSchema → semantic_validation → diff/hash → staging → atomic_publish`

## 函数/职责改动
1. `read_xlsx()`：保留原 Sheet/表头；新增 Sheet 读取；检查重复表头、空行、公式/合并单元格。
2. `normalize_source()`：中文枚举映射成英文 token；保留 raw source；未知值报错；处理旧 ID rename map（如 `BIPED_FULLBODY_TO_BALANCE_PD` → `BIPED_FULLBODY_TO_BALANCE`，须经人工确认）。
3. `compile_actions()`：ActionSpec 节点、caller_policy、terminal/latch、entry/exit/stable Guard 引用、OwnershipSpec 引用。
4. `compile_guards()`：从 Signals/Guards Sheet 读取 AST；校验 operator、signal 类型、unit/frame、freshness、unknown policy；不从自然语言自动生成可执行条件。
5. `compile_profiles()`：从 Profiles/ProfileParams 生成七种 Profile schema 和参数值；缺必填/单位错误拒绝。
6. `compile_transitions()`：从 Routes 生成 88 条 TransitionSpec；N/A 根据结构化 `source_exit_mode` 转 safety/reset/hardware bypass，禁止字符串前缀判断。
7. `compile_recovery_rules()`：保持 5 条运行时规则；额外生成 98 条 audit expansion；不能把展开边当无条件运行时路由。
8. `compile_ownership()`：ScopeCatalog/Ownership Sheet 生成 scope、base dependency、overlay non-overlap 和 epoch 合同。
9. `validate_schema()`：JSON Schema Draft 2020-12。
10. `validate_semantics()`：跨文件引用、形态桥、PASSIVE terminal、DAMPING reset context、单写者、Profile 参数、Recovery overlap、Scenario 连续性、pending release gate。
11. `emit_runtime_config()`：生成 `config/*.yaml`；运行时配置只由 Excel 生成，不手工维护。
12. `emit_validation_report()`：按 JSON Pointer 报错，输出 pending_count/blocked_edge_count/源字段 provenance。
13. `publish_staging()`：先写临时目录，全部检查通过才原子替换；失败保留上一次产物。
14. `emit_diff()` / `emit_roundtrip_report()`：输入 hash、配置 hash、字段映射差异、旧 ID 映射、未知字段。

## CLI 建议
- `--emit-runtime-config`
- `--validate-schema`
- `--validate-semantics`
- `--diff`
- `--roundtrip-report`
- `--strict-release`（任何安全关键 pending/未验证对象阻止 release）
- `--dry-run`

## 错误行为
Schema/语义/引用/安全关键缺项 → 构建失败，不覆盖旧配置；可选非安全资源缺失可输出 DEGRADED，但不能削弱安全链。禁止自动提升 `review_status`。

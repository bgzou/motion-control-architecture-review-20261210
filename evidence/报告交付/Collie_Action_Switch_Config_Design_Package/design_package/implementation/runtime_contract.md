# Runtime Contract：框架必须提供的最小行为与 Hook

## 请求接口
`request_transition` 输入至少包含：`request_id`、`edge_id`、`expected_source_action_id`、`expected_epoch`、`initiator`、`context`、`config_version`、`content_hash`、单调时钟时间戳。
- 相同 `request_id + payload_hash` 幂等返回同一 transition instance；同 ID 不同 payload 拒绝。
- expected source/action/epoch 与当前快照不一致，拒绝 stale request。
- 同一 scope 的普通并发请求默认拒绝；不隐式排队。安全/硬件链可以抢占。

## G0–G7
- G0：配置版本、Action/Edge/Profile/Guard/Signal 引用、review/runtime 状态。
- G1：initiator 权限与 Action caller_policy。
- G2：Context 精确匹配；未登记枚举 fail-closed。
- G3：源 Action exit Guard 与 source_exit mode。
- G4：目标 Action entry Guard、资源准备和 target first tick。
- G5：edge_guard。
- G6：Profile 前提与参数 schema。
- G7：独立 Safety veto / hardware protection；持续并行监控，不等待 G0–G6。

普通门聚合：G0–G2 hard reject；G3–G6 返回 pass/wait/reject/unknown。任一 reject → reject；无 reject 且存在允许等待的 wait → waiting；unknown 默认 fail-closed，只有显式 transient 且源输出可信才可 wait；全部 pass → admitted。G7 可随时抢占。

## 四个独立阶段
- accepted：边、调用方、context、版本合法；不代表物理准入。
- admitted：G0–G6 通过；资源/Profile 已准备。
- handoff_committed：同一提交边界原子更新 writer map + epoch。
- stabilized：目标 stable_guard 在窗口内通过。
`switch_ready` 独立计算：目标稳定、ownership 一致、无未完成 Transition、无安全锁存、无 pending 安全关键字段。

## 时间与失败
`wait_timeout`、`asset_timeout`、`target_first_tick_timeout`、`handoff_timeout`、`stabilize_timeout`、`total_timeout` 分开计时，统一 ms，使用 monotonic clock。pending 不得按 0 或默认值执行。
- handoff 前失败：源可信则保持源 writer；否则安全接管。
- handoff 后失败：不假设源可恢复，按当前状态选择 RecoveryRule。
- RecoveryRule 无唯一匹配：重新分类并升级；不得按文件顺序或最后一条覆盖。
- ABORT/COMPLETE 一旦选定锁定；失败后不切另一分支。

## 单写者/无空窗
handoff 前 source writer 持续有效，target 只 prepare 不写；handoff 在控制周期边界原子更新 writer map + epoch；目标首拍经 OutputGuard；旧 epoch 写入拒绝。Overlay 只改变 overlay scope，base scope 保持。scope 成员 pending 时禁止开放。

## Hook（只规定合同，不设计内部类/线程）
1. Snapshot：value/unit/frame/timestamp/seq/validity/confidence。
2. Guard evaluation：pass/wait/reject/unknown + reason_code + signal version。
3. Target prepare/first tick：资源准备、目标初始化、首拍有效性。
4. Source exit：ready/wait/refuse；等待期间源输出保持。
5. Atomic ownership commit：scope writer map + epoch；旧 epoch 写入拒绝。
6. OutputGuard：输出携带 action_id/scope/epoch，执行有限值/限幅/有效性检查。
7. Safety bypass：独立硬件/安全链旁路普通准入。
8. Event/status publish：阶段、原因码、耗时、writer/epoch、selected_recovery_rule、switch_ready。
9. Config load：schema/semantic/compatibility 检查；失败不半加载。

## 日志与回放字段
`config_version`、`content_hash`、`source_workbook_hash`、`edge_id`、`transition_instance_id`、阶段、gate、result、reason_code、signal snapshot ref、writer map ref、epoch、selected recovery rule、stage/total elapsed、switch_ready。

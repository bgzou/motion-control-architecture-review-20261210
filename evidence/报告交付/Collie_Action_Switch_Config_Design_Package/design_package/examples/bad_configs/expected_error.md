# Bad configuration cases

| Case | Mutation | Expected error | Expected behavior |
|---|---|---|---|
| BAD-01 | ActionSpec 缺 action_id | `ASW-S001` | reject/block; source output remains valid where applicable |
| BAD-02 | Transition.kind=teleport | `ASW-S003` | reject/block; source output remains valid where applicable |
| BAD-03 | to_action_id=NOT_DEFINED | `ASW-R001` | reject/block; source output remains valid where applicable |
| BAD-04 | QUAD_STAND → BIPED_RL_BALANCE_BASE normal | `ASW-G001` | reject/block; source output remains valid where applicable |
| BAD-05 | PASSIVE_OUTPUT → QUAD_STAND normal | `ASW-G002` | reject/block; source output remains valid where applicable |
| BAD-06 | 恢复动作完成边 kind=normal | `ASW-G003` | reject/block; source output remains valid where applicable |
| BAD-07 | overlay_scope 与 base_scope 包含同一 joint | `ASW-O001` | reject/block; source output remains valid where applicable |
| BAD-08 | base.angular_velocity 缺 unit/frame | `ASW-U001` | reject/block; source output remains valid where applicable |
| BAD-09 | timeout.pending.value 被写为 0 并启用 | `ASW-V002` | reject/block; source output remains valid where applicable |
| BAD-10 | REC-01 与 REC-02 同级同时命中，无优先级 | `ASW-RC001` | reject/block; source output remains valid where applicable |
| BAD-11 | 场景上一边 to != 下一边 from | `ASW-G004` | reject/block; source output remains valid where applicable |
| BAD-12 | wait_timeout=-1 ms | `ASW-V003` | reject/block; source output remains valid where applicable |

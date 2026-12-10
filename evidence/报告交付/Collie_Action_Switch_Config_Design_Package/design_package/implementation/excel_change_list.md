# Action_Design.xlsx 改造清单

## 保留现有 Sheet
`Actions`、`Routes`、`Profiles`、`RecoveryRules`、`Dependencies`、`Scenarios`、`OpenIssues`、`V1.3原路由`。不重命名现有列，不删除历史追溯 Sheet。

## 建议新增 Sheet
1. `Signals`：`signal_id,value_type,unit,frame,source,nominal_rate_hz,freshness_ms,missing_policy,confidence_signal_id,status,owner,evidence_ref`
2. `Guards`：`guard_set_id,description,expression_json,unknown_policy,status,owner,validation_method,evidence_ref`
3. `ProfileParams`：`profile_id,param_name,value_json,unit,required,status,owner,validation_method`
4. `Scopes`：`scope_ref,form_scope,display_name,source_of_truth,status`
5. `ScopeMembers`：`scope_ref,member_ref,member_type,order_ref,status`（只引用 RobotProfile/HardwareIO 的稳定 ID，不复制关节定义）
6. `Ownership`：`action_id,ownership_spec_id,scope_ref,ownership_mode,base_action_id,overlay_scope_ref,epoch_required,status`
7. `Sequences`：`sequence_id,step_id,action_ref,operation,completion_guard_set_id,timeout_ref,status`
8. `ContextKeys`：`context_key,value_type,allowed_values,required_for,wildcard_allowed,status`
9. `IDRegistry`：`object_type,object_id,lifecycle,introduced_in,retired_in,replacement_id,status`
10. `Evidence`：`evidence_ref,artifact,commit_or_hash,scenario,reviewer,result,date`

## 现有 Sheet 新增列
- `Actions`：`entry_guard_set_id,exit_guard_set_id,stable_guard_set_id,ownership_spec_id,caller_policy_ref,parameter_refs,interrupt_handler_ref,runtime_availability,evidence_refs`
- `Routes`：`event_id,source_exit_mode,source_exit_guard_id,target_entry_guard_id,edge_guard_set_id,profile_param_ref,context_json,wait_timeout_ref,asset_timeout_ref,first_tick_timeout_ref,handoff_timeout_ref,stabilize_timeout_ref,total_timeout_ref,recovery_rule_refs,ownership_transfer_ref,runtime_enabled`
- `Profiles`：`parameter_schema_ref,precondition_guard_set_id,completion_contract_ref,failure_contract_ref,version`
- `RecoveryRules`：`precedence_class,specificity_class,exclusive_group,guard_set_id,authorization_guard_id,decision_lock,context_schema_ref,runtime_enabled`

## ID 与状态
- ID 永不复用；改名必须在 IDRegistry 记录 replacement_id 和迁移映射。
- `待评审→已评审→已实现→已验证` 必须有签收/证据；禁用为终态或需新 ID 重新开放。
- `Validation_Report` 可回写检查结果，但不得自动提升源数据 review_status。
- `V1.3原路由` 保留原样，只读，不进入运行时生成。

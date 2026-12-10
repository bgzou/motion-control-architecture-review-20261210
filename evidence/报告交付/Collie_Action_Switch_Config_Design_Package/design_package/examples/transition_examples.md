# 13 条 TransitionSpec 示例说明

这些示例只展示配置字段与行为合同，不代表边已批准或物理验证。所有 `runtime_enabled=false`。

| Edge | From → To | Kind / Profile | 关键入口/退出 | 失败处理 |
|---|---|---|---|---|
| E001 | QUAD_STAND → QUAD_ROLLING | normal / RAMP_CMD | 站姿/速度/轮速进入域；Ramp 只处理命令参考 | 源保持；handoff 后重新分类 |
| E003 | QUAD_ROLLING → Q_MOVING_TO_STAND_PD | normal / SEQUENCE | 源仍可控；先减速/收尾再统一站定 | 源控制保持；E003 的 `source_mode=R` UNKNOWN，当前阻塞 |
| E005 | Q_MOVING_TO_STAND_PD → QUAD_STAND | normal / DIRECT | 站立允许包络和稳定窗口通过 | 目标首拍/稳定失败按 RecoveryRule |
| E036 | QUAD_STAND → Q2B_TRANSITION | normal / GATED | 四足源构型、支撑和速度域通过 | 未交接时保持四足站立 |
| E037 | Q2B_TRANSITION → BIPED_RL_BALANCE_BASE | normal / GATED | 双轮支撑、目标平衡入口、完整输出首拍就绪 | 不盲目回源；按当前 phase/支撑分类 |
| E041 | Q2B_TRANSITION → Q2B_ABORT_TO_QUAD_STAND | exception / RECOVERY | SOURCE_ABORT；源侧支撑重建可行 | 分支锁定；失败安全升级，不切 COMPLETE |
| E042 | Q2B_TRANSITION → Q2B_COMPLETE_TO_BIPED_BALANCE | exception / RECOVERY | TARGET_COMPLETE；目标侧受控完成可行 | 分支锁定；失败安全升级，不切 ABORT |
| E056 | BIPED_RL_BALANCE_BASE → BIPED_BALANCE_CSV_OVERLAY | normal / OVERLAY | 仅 BASE 直接进入；牵引关闭、零速、首帧兼容 | 不满足首帧则拒绝或调用已验证准备资源 |
| E060 | BIPED_BALANCE_CSV_OVERLAY → BIPED_UPPER_BODY_COMPLIANT_HOLD | exception / RECOVERY | 外力阻挡/残差持续异常；底座仍可控 | base 继续平衡；外力未释放不强制回位 |
| E059 | BIPED_BALANCE_CSV_OVERLAY → UPPER_BODY_RETURN_HOME_PD | interrupt / OVERLAY | 用户取消、无阻挡、从实测姿态捕获 | 回位失败按局部安全分支；不停止 base |
| E052 | BIPED_HAND_GUIDED → BIPED_RL_BALANCE_BASE | normal / OVERLAY | 牵引映射关闭、速度归零、base 完整输出 | 保持平衡基座，不隐式触发 B2Q |
| E099 | DAMPING_SAFE → QUAD_STAND | reset / GATED | 故障清除、授权、form=QUAD、return_anchor=ST | 失败继续锁存，不自动恢复 |
| HW_ANY_ACTIVE_TO_PASSIVE | REC-05 source selector → PASSIVE_OUTPUT | exception / HARDWARE | 独立硬件保护旁路；不走普通 G0-G6 | 硬件升级；无软件普通后继 |

## 注意
- E041/E042 只是 Q2B 代表样例；B2Q 的 ABORT/COMPLETE 对应 Action 与恢复边仍在 88 条 Route 源数据中，生成器需按同一 schema 编译。
- E003 的 `source_mode=R` 不能猜测。此示例保留原值并将归一值设为 null/UNKNOWN。
- `DAMPING_SAFE` reset 是复位，不是普通任务切换；必须带形态和返回锚点。

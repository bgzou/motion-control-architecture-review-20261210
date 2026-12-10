# Action Switch · 93 显式边 + 1 硬件合同

Generated from `Action_Design.xlsx` by `build.py --emit-switch-config`.

- Actions: 37
- Transitions: 94 (93 explicit + 1 REC-05 hardware contract)
- Profiles: 7
- Signals: 24
- GuardSets: 217 (AST: 9; pending expressions: 208)
- Scopes / OwnershipSpecs: 11 / 37
- RecoveryRules: 5; recovery audit expansion: 100
- Runtime enabled: 0

This is a **design review artifact**, not a runtime config. Every Action,
Transition, Profile and RecoveryRule is `under_review` / `runtime_enabled: false`.
Pending thresholds must not be replaced by 0/defaults.

Open `Action_Switch_Review.html` (offline) to review edge-by-edge: filters,
guard/AST detail, local "已看/有问题" marks and notes, JSON/CSV export.

Scope: `docs/Action_Switch_Config.md`.

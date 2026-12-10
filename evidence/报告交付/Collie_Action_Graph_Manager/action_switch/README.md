# Action Switch · 88 + HW

Generated from `Action_Design.xlsx` by `build.py --emit-switch-config`.

- Actions: 36
- Transitions: 89 (88 explicit + 1 REC-05 hardware contract)
- Profiles: 7
- Signals: 16
- GuardSets: 209 (pending expressions: 201)
- RecoveryRules: 5; audit expansion remains 98
- Runtime enabled: 0

This is a **design review artifact**, not a runtime config. Every Action,
Transition, Profile and RecoveryRule is `under_review` / `runtime_enabled: false`.
Pending thresholds must not be replaced by 0/defaults.

Open `Action_Switch_Review.html` (offline) to review edge-by-edge: filters,
guard/AST detail, local "已看/有问题" marks and notes, JSON export.

Scope: `docs/Action_Switch_Config.md`.

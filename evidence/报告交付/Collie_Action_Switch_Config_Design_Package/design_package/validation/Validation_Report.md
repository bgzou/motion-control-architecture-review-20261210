# Validation Report

**Result:** PASS  
**Validator:** `validation/validate_package.py`  
**Schema:** JSON Schema Draft 2020-12  
**Source repository commit:** `607338313fee874b6a39899b97d613a72dd78124`  
**Run environment:** Python 3.13, PyYAML 6.0.3, jsonschema 4.26.0

| Check | Result |
|---|---:|
| Action nodes | 36 |
| Transition examples | 13 |
| Profiles | 7 |
| Signals | 54 |
| GuardSets | 133 |
| Scopes | 11 |
| OwnershipSpecs | 36 |
| RecoveryRules | 5 |
| Recovery audit expansion | 98 |
| Negative config snippets | 12 |
| Error codes | 46 |
| Runtime-enabled Actions / Transitions / RecoveryRules | 0 |

Passed: YAML parsing; JSON Schema validation of all split configs and the full example; Action/Transition/Profile/Guard/Signal/Scope/Recovery references; Profile parameter completeness for the 13 examples; Predicate operator whitelist; Signal unit/frame/freshness/confidence metadata; source_mode=R preservation; PASSIVE terminal; DAMPING reset context; Recovery expansion count and precedence; IDRegistry coverage; bad-config/error-code references.

**Not tested:** repository `source/Action_Design.xlsx` binary round-trip; full 88-Route compilation from that workbook; Roboparty Hook implementation; SIL/HIL; physical safety; real robot. PASS means design-package consistency only, not physical or deployment validation.

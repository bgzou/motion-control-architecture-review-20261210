# 测试用例与验收矩阵

## 正向结构测试
1. 36 个 Action ID 唯一且均为 `under_review/runtime_availability=blocked`。
2. 13 条示例 Transition 引用合法 Action/Profile/Guard。
3. 七种 Profile 参数 schema 完整；所有示例参数均带单位或固定 enum。
4. 所有 Signal 定义 unit/frame/source/missing_policy；rate/freshness pending。
5. 98 条 Recovery 审计展开与 5 条规则的 sources 数量一致。
6. `PASSIVE_OUTPUT` terminal，且无软件普通后继。
7. `DAMPING_SAFE` 复位必须带 form/return_anchor。
8. E003 `source_mode=R` 保留 UNKNOWN，不得归一成 rolling。
9. Overlay base/overlay scope 不交叠；scope 成员 pending 时阻塞。
10. 完整示例与所有 split config 内容一致。

## 负向测试
| ID | 注入 | 预期 |
|---|---|---|
| N01 | 缺 Action 必填字段 | ASW-S001 |
| N02 | 非法 kind/status/profile enum | ASW-S003 |
| N03 | dangling Action/Profile/Guard/Signal/Scope ref | ASW-R001..R005 |
| N04 | QUAD→BIPED 普通边不经 Q2B/B2Q | ASW-G001 |
| N05 | PASSIVE_OUTPUT 普通后继 | ASW-G002 |
| N06 | recovery completion 标 normal | ASW-G003 |
| N07 | overlay/base scope overlap | ASW-O001 |
| N08 | 同一 scope 两个 writer | ASW-O002 |
| N09 | 缺 unit/frame | ASW-U001 |
| N10 | pending 作为 0/default | ASW-V002 |
| N11 | 负 timeout/rate | ASW-V003 |
| N12 | Recovery overlap 无优先级 | ASW-RC001 |
| N13 | ABORT 与 COMPLETE 同时选中 | ASW-RC003 |
| N14 | DAMPING reset 缺形态上下文 | ASW-C003 |
| N15 | Safety bypass 等待普通 G0-G6 | ASW-H001 |
| N16 | under_review edge 请求受理 | ASW-L001 |
| N17 | verified 无 evidence_ref | ASW-L002 |
| N18 | E003 source_mode raw R 被擅自映射 | ASW-C002 |
| N19 | 等待期间 source writer 被撤销 | ASW-O004 |
| N20 | 目标首拍失败后盲目回源 | ASW-RC004 |

## 回放 / SIL / HIL / 真机验收
- Golden trace 至少记录 request、accepted、G0-G7、source exit、target prepare、handoff commit、first tick、stabilize、recovery selection。
- 每拍记录 scope writer、epoch、输出有限性、源/目标输出有效性；验证无空窗、无双写、无旧 epoch 写入。
- 对 Q2B/B2Q 按 phase 故障注入，分别验证 ABORT 与 COMPLETE 分支互斥；失败后不尝试另一分支。
- CSV 受阻时冻结轨迹时间、停止上肢强制输出、进入 compliant hold；外力未释放不得回位。
- 硬件保护测试不依赖普通 TransitionController/Admission 成功。
- 只有完成对应 SIL/HIL/真机证据、责任人签收、参数冻结后，才允许把状态从 under_review 提升。

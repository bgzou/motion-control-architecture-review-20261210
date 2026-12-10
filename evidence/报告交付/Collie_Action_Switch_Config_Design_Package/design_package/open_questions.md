# 设计裁决与待决清单

本文件给出 Q1–Q16 的推荐裁决。所有方案仍是设计输入，需框架/运控/安全责任人签收；没有把待评审数据升级为已验证。

| ID / 问题 | 裁决 | 理由 | 替代方案 | 代价 | 生效条件 | 验证方法 |
|---|---|---|---|---|---|---|
| Q1 文件拆分 | 按对象拆分 + index.yaml；首版不按形态/站点复制主配置。 | 对象生命周期和 owner 不同，稳定 ID 引用，diff 可审。 | 单文件；按形态拆；站点 overlay。 | 跨文件引用解析增加；需要统一生成器。 | 对象有独立消费者/更新节奏；未来站点差异经显式 overlay 评审后再加。 | 依赖 DAG 无环；所有引用可解析；固定加载顺序可复现。 |
| Q2 条件放哪里 | Excel 增加结构化 Signals/Guards/ProfileParams/Ownership/Sequences Sheet；Routes 只引用 Guard ID。 | Excel 是唯一事实源，避免手工 sidecar 第二源。 | JSON 单元格；sidecar YAML；自然语言半自动生成。 | 新增 Sheet 维护成本；复杂 AST 单元格可读性有限。 | 高复杂条件用 Excel 管理的 JSON AST 单元格；不能让 YAML 手工维护。 | Excel→配置→source mapping round-trip；无静默丢字段。 |
| Q3 条件表达 | 命名 GuardSet + typed Predicate AST；禁止脚本/任意表达式。 | 可校验类型/单位/信号/unknown，能复用。 | 表达式字符串；JSON Logic；代码注册。 | 框架需提供固定 AST evaluator。 | 仅开放 schema 枚举的 op；新增 op 需 schema+框架版本升级。 | 未知 op、signal、guard 引用全部拒绝。 |
| Q4 节点/边/Profile 条件 | Action 定义自身物理入口/退出/稳定域；Edge 加路径限制；Profile 声明机制前提；三者 AND。 | 不重复写同一物理条件，路径特例不污染节点。 | 全部放边；全部放 Action；全部放 Profile。 | 构建器需检查重复引用/冲突。 | 节点 guard 不可被 edge guard 放宽；edge 只能收紧；Profile guard 不替代物理 guard。 | 相反比较、重复条件和引用环检测。 |
| Q5 枚举 | 运行时使用固定英文 token；保留中文源值并提供一对一 enum_mapping。 | 日志、代码和 schema 使用稳定值。 | 运行时直接中文；自动模糊匹配。 | 需维护映射表和迁移。 | 未知枚举 fail-closed；旧 token 迁移必须有 rename map。 | 非法 token 负向测试。 |
| Q6 pending | PendingValue 包含 value=null、unit、status、owner、validation_method、evidence_ref。 | 不把未冻结数值伪装成 0/默认值。 | TODO 注释；默认数值；跳过检查。 | 首版很多边会被 blocked。 | 任何安全关键 pending 均阻塞相关 Action/Edge/Profile；不允许 runtime 默认。 | pending_count/blocked_edges 统计；尝试受理时返回 CONFIG_PENDING。 |
| Q7 平行边 | event_id + exact context + from/to + initiator 唯一匹配；V1 禁止 wildcard。 | 避免按文件顺序选择和意外覆盖。 | 第一条匹配；优先级数字；通配上下文。 | 请求必须携带完整 context。 | 未来 wildcard 必须显式声明且精确边优先。 | 平行边双匹配测试必须拒绝。 |
| Q8 七种 Profile | 保留 DIRECT/GATED/RAMP_CMD/OVERLAY/SEQUENCE/RECOVERY/HARDWARE；各自参数 schema、完成和失败合同。 | 统一机制，不为每条边写专用代码。 | 万能 Profile；每条边独立策略。 | 框架需实现 7 组 schema/evaluator。 | 新增参数改数据+schema；不改 Router 主流程。 | 每种 Profile 缺参/错误单位/错误 scope 负向测试。 |
| Q9 Scope/owns_mask | 命名 ScopeCatalog；OwnershipSpec 引用 scope；关节列表只在正式 RobotProfile/HardwareIO 定义一次。 | 避免多处复制关节列表；可做单写者检查。 | 每条边手写 joint list；位图。 | 真实 joint_order 和成员表未冻结，当前全 pending。 | Scope membership pending 时相关 overlay/全身动作保持 blocked。 | scope overlap、旧 epoch、双 writer 故障注入。 |
| Q10 Recovery 重叠 | 硬件 > 安全接管 > 恢复；恢复内按 transition_specific > state_specific > general_upright；同级显式边优先公共规则。 | 解决 QUAD_STAND 同时命中多规则；不随机。 | 文件顺序；只按 source Action 名称；最低优先级 fallback。 | 需候选列表、优先级、互斥组、决策锁。 | 高优先级 guard unknown 阻止降级；tie 重新分类/硬件升级。 | 重叠、tie、unknown、ABORT/COMPLETE 双命中测试。 |
| Q11 状态机 | 区分 requested/accepted/planned/waiting/admitted/source_exit_ready/handoff_committed/entered/stabilizing/running/completed/failed/aborted/rejected/degraded；switch_ready 独立。 | 受理、准入、交接、稳定不能合并。 | 单 active 布尔；仅 accepted/running。 | 状态事件和单调时钟需要框架 Hook。 | 状态变化事件必发；周期频率 pending；switch_ready 只由稳定/ownership/安全锁存/pending 汇总。 | 重复请求、并发、取消、超时、稳定窗口测试。 |
| Q12 框架 Hook | 只要求 Snapshot/Guard/TargetPrepare+FirstTick/SourceExit/AtomicOwnership+Epoch/OutputGuard/SafetyBypass/Event/ConfigLoad。 | 不越界设计 Roboparty 内部类/线程。 | 在配置设计里规定 C++ 类结构。 | 框架团队需评估最小改动。 | Hook 输出 pass/wait/reject/unknown + reason_code；Safety bypass 独立。 | 接口差距表 + HIL 单写者/无空窗/旁路测试。 |
| Q13 不变量证明 | 配置声明 scope/epoch/transition owner；构建校验 + 运行期断言 + golden trace + SIL/HIL。 | 图本身不能证明物理安全。 | 只靠架构图/文档。 | 需要框架埋点和故障注入。 | 每条开放边必须能回放 source/target writer、epoch 和 first tick。 | 旧 epoch 写入拒绝、双 writer、目标首拍失败、序列缺步测试。 |
| Q14 Excel/build.py | build.py 增加 normalize→compile→schema→semantic→diff/hash→staging→atomic publish；Excel 新增结构化 Sheet。 | 生成可重复、失败不覆盖旧包。 | 手工维护 YAML；自然语言自动解析。 | 工作簿和构建器改造成本。 | 只改数据新增边；字段 schema 改动才改生成器。 | 相同输入 hash 一致；失败保留旧产物；round-trip 报告。 |
| Q15 T1 兼容 | 首版 one-way mapping + migration report；不要求 Roboparty 运行时直接加载 T1 YAML。 | T1 配置混有任务引擎/执行组/安全配置，语义不等同 Collie Action。 | 运行时双格式支持；照搬四份 YAML。 | 迁移表需人工签收。 | 仅迁移切换图/安全字段结构；不复制 T1 阈值/拓扑/周期。 | 迁移 diff 与人工映射对照。 |
| Q16 首版开放 | 所有 Action/Transition/Recovery 保留 under_review，runtime blocked；逐条满足评审/实现/验证/参数冻结/Hook 兼容才开放。 | 当前 0 条已验证；结构通过不等于物理可行。 | 按 P0/P1 自动开放；加载时忽略 pending。 | 首版没有普通可执行边，需先完成冻结和验收。 | 运行时拒绝任何 blocked edge 并返回原因；硬件旁路由独立链路授权。 | 对 blocked edge 发请求返回 CONFIG_NOT_ENABLED/CONFIG_PENDING。 |

## I01–I13：源仓库 OpenIssues

| ID | 优先级 | 主题 | 源问题/配置影响 | 责任方与需要的证据 |
|---|---|---|---|---|
| I01 | P0 | 变身阶段与物理回退域 | 真实机构、接触顺序、锁止与动态稳定；ABORT/COMPLETE 未验证 | 本体/机构+运控：phase map、支撑重建顺序、逐 phase 故障注入 |
| I02 | P0 | 双足上肢回位边界 | UPPER_BODY_RETURN_HOME_PD 仅双足；return_anchor HAND/BASE；四足前腿承载不能按上肢 | 运控：双足回位轨迹、资源 scope、四足承载验证 |
| I03 | P0 | 双足平衡输出完整性 | BASE 只负责部分关节时其余关节必须有默认控制源；动态交接不能冻结旧输出 | 运控+框架：完整关节 writer map、JointMux epoch trace |
| I04 | P0 | CSV 准备路径 | HOME 不等于任意 CSV 首帧；首帧不匹配应拒绝或使用经验证的资源准备序列 | 运控：CSV 首帧误差域、资源加载/首拍时序 |
| I05 | P0 | 控制权与准入准出 | 16 电机映射、关节 mask、谓词/阈值、超时尚未冻结 | 本体/驱动/运控/框架：拓扑、信号、Guard、Scope、Hook |
| I06 | P0 | 异常与安全硬件语义 | 阻尼/Passive 不等于安全保证；需要硬件分级与危险分析 | 驱动/安全：逐驱动器 disable/zero/brake 语义、硬件响应时间 |
| I07 | P1 | 楼梯暂停/牵绳返回 | 停驻子状态和底层模式上下文需验证 | 运控：楼梯可停驻相位、牵绳 source_mode 与返回路径 |
| I08 | P1 | 双足示教/动作库资源 | TEACH_DRAG 限双足非承载上肢；末态兼容、外力释放、资源专用退出仍待确认 | 运控：资源 manifest、末态、可中断范围和回位轨迹 |
| I09 | P0 | 原表遗留不一致 | V1.3 文本保留；规范边为候选，源字段可能有旧名称/口径 | 运控负责人：对照原始工作簿、V1.3 文本与当前 CSV，签收差异 |
| I10 | P0 | 开发发布 | 全部路由/规则待评审；结构检查通过不等于物理或实机验证 | 框架+测试+运控：状态升级审批、evidence_ref、release gate |
| I11 | P1 | 四足姿态中止锚点选择 | QUAD_POSE_ABORT_TO_SUPPORT_PD 默认回源锚点；source_action+phase 映射待验证 | 运控：六条姿态过渡的中止点回放、源锚点可达性和稳定窗口 |
| I12 | P2 | 全身 RL 正常退出策略 | BIPED_FULLBODY_TO_BALANCE 是 skill_id 专用全身平衡 RL 退出策略，不是 PD；未验证前不开放 | 策略团队：训练域、观测/动作、终态与失败判据 |
| I13 | P1 | 需求参数回填与冻结 | Actions 关键参数来自需求清单 V0.83；暂按/待冻结/待标定不等于验证参数 | 运控/本体/测试：逐项确认来源、适用形态、验证证据 |

## 额外 UNKNOWN / 版本差异
- `Routes.csv` 的 E003 context 原值 `source_mode=R` 未在源仓库定义。配置保留 raw=`R`，normalized value=null，状态 UNKNOWN；不得自行映射为 ROLLING。
- GitHub 仓库 `data/` 快照为 88 Routes、13 OpenIssues；会话挂载的旧本地工作簿为 102 Routes、10 OpenIssues，且末尾 Action ID 为历史 `BIPED_FULLBODY_TO_BALANCE_PD`。本包以仓库当前 CSV ID `BIPED_FULLBODY_TO_BALANCE` 为准，并记录旧 ID 映射；不使用本地 Routes/OpenIssues。
- 仓库 `source/Action_Design.xlsx` 二进制文件未直接读取；以仓库 CSV 导出、action_graph.json/yaml、sheet_summary 和 build.py 为依据。实施前仍需对照真实工作簿 Sheet/表头/格式。
- 关节顺序、owns_mask、Scope 成员、变身 phase、所有阈值/增益/timeout、Signal freshness/rate、硬件 Passive 语义、框架 Hook 版本均 pending。

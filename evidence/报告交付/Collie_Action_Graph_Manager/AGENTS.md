# AGENTS.md — Collie Action Graph Manager

## 1. 项目目标与工作边界

本项目是 Collie 四轮足/双轮足运动控制的 Action 路由设计、评审和可视化工具。目标是让运控团队维护一份设计数据，自动生成全局路由图、局部出入边、路由矩阵、软件开发输入和测试清单。它不是机器人运行时控制软件。

默认用中文沟通，Action ID、字段名及代码标识保持英文。以用户本轮明确提出的设计修改为最高业务依据，其次是当前工作簿及已确认的设计记录。不要把历史方案、T1 的设计或 Agent 自己的推断当成已冻结需求。发现冲突时列出差异、说明建议，不能静默修改无关设计。

本项目的基本原则：

- Action 是可调用的动作、控制模式、动作组合或实际过渡/恢复序列；正常任务动作由大脑调用，异常恢复及安全接管由小脑安全链路授权。列入 Action 总表不等于允许大脑直接调用安全动作。
- Route 是两个 Action 之间的一条有向调度关系；Profile 是小脑内部交接机制；Dependency 是控制组合关系。三者不能混用。
- 大脑负责已批准的任务动作组合，小脑负责实际控制交接的准入准出、控制权仲裁及异常安全处理。任何时刻每个受控关节只能有一个有效输出源，必要的支撑/平衡控制不能因调度切换出现空窗。
- 默认直接交接仅适用于已经满足接管范围且输出连续性经过验证的情况；不要为了减少配置而取消必要的过渡动作或检查。
- 优先复用现有 Action、Profile 和轨迹资源。不要仅因每个 CSV 或 RL 技能资源的名字不同就增加一个 Action。只有实际动作语义、控制组织或准入准出等确实不同时才考虑新增节点。
- 所有新增或实质修改的设计默认为 `待评审`，没有验收证据不得设为 `已验证`。P0/P1/P2 是开发优先级，不是安全抢占优先级。

## 2. 文件地图与唯一数据源

| 文件 | 用途 | 修改规则 |
| --- | --- | --- |
| `Action_Design.xlsx` | 唯一设计数据源 | 修改动作、边、配置、规则、依赖或场景时编辑此文件 |
| `build.py` | 读取 Excel、展开规则、检查引用、生成输出 | 仅在生成逻辑、字段规范或检查功能需要改变时编辑 |
| `viewer_template.html` | 离线 SVG/JS 可视化模板 | 仅在界面或交互需要改变时编辑 |
| `build.bat` | Windows 构建入口 | 非必要不改 |
| `README.md` | 使用说明、维护说明和设计边界 | 功能、字段或操作方式改变时同步 |
| `Action_Graph.html` | 可交互全局路由网页 | 自动生成，不手工修改 |
| `Action_Graph.md` | 按组生成的普通路由 Mermaid 图 | 自动生成，不手工修改 |
| `docs/` | 人工维护的设计说明与阅读入口（图设计、切换/恢复、索引） | 设计原则、路由说明或恢复出口变化时同步；不替代 Excel 或自动生成文件 |
| `action_graph.json` / `action_graph.yaml` | 结构化设计合同（YAML 1.2 的 JSON 子集） | 自动生成，不是运行时配置 |
| `switch_config.py` | 从 Excel + Signals/Guards/ProfileParams/Scopes 生成 `action_switch/` | 标准库；仅 `build.py --emit-switch-config` 调用，默认构建不依赖 |
| `action_switch/` | 88 条显式边 + 1 条硬件合同的运行时投影 | 自动生成，不手工修改；全部 `under_review` / `runtime_enabled: false` |
| `Action_Switch_Review.html` | 89 条 Transition 的离线逐条评审页 | 自动生成，不手工修改；数据来自 `action_switch/` 同源 |
| `switch_review_template.html` | 评审页模板 | 仅在界面/交互需要改变时编辑；`__SWITCH_DATA__` 必须恰好出现一次 |
| `Route_Test_Matrix.csv` | 每条显式边/展开边的测试模板 | 自动生成，真实测试记录应另存 |
| `Validation_Report.md` | 本次构建的结构检查结果 | 自动生成 |
| `Test_Result.md` | 工具测试记录 | 只记录实际运行过的测试、结果及未测项 |
| `AGENTS.md` | 本文件，供后续 Agent 使用 | 规则或项目结构改变时同步 |

禁止只修改 HTML 中内嵌的图数据、生成的 YAML/JSON 或 Mermaid 来修正路由。这样下次构建会覆盖修改，并造成 Excel 与软件开发输入不一致。

V1.4 交付基线（历史对照，不是未来必须维持的数量）：36 个 Action、102 条显式边、5 条公共规则展开 98 条异常边，合计 200 条候选边；7 个 Profile、7 条 Dependency、8 个 Scenario；结构检查 0 错误、5 提醒。2026-12-06 形态边界清理后：90 条显式边（删除 12 条跨形态/无效边，无禁用边）、98 条公共规则展开边，合计 188 条候选边；7 个 Profile、7 条 Dependency、8 个 Scenario；结构检查 0 错误、5 提醒。2026-12-06 动作库/变身恢复修订后：89 条显式边（恢复 E032，删除 E045/E046）、98 条展开边，合计 187 条；7 个 Profile、7 条 Dependency、8 个 Scenario；结构检查 0 错误、5 提醒。2026-12-07 CSV 入口修订后：88 条显式边（删除 E055，CSV 仅从 BASE 进入）、98 条展开边，合计 186 条；7 个 Profile、7 条 Dependency、8 个 Scenario；结构检查 0 错误、5 提醒。以本地当前文件实际读取结果为准。

## 3. 工作簿各 Sheet 的编辑合同

不要更改现有 Sheet 名或表头，除非任务明确要求修改数据规范，且同步更新读取器、检查器、模板、导出和文档。数据区使用纯文本，不使用公式、合并单元格或隐藏逻辑。保留原有格式、筛选、冻结窗格、未涉及的内容。可用 Excel 或本地 `openpyxl` 修改；构建脚本本身只需 Python 标准库。编辑前确认 Excel 文件没有被其他进程占用，避免覆盖用户尚未保存的修改。

### 3.1 Actions：节点定义

原有字段：

```text
Action ID | Action/动作 | 类别 | 优先级 | 适用形态 | 控制方式 | 控制范围
启动要求（仅动作相关） | 退出要求（仅动作相关） | 用户可中断
中断处理（仅可中断项填写） | 失败/异常去向 | 推荐切换方式 | 关联需求 | 关键参数（需求清单 V0.83） | 备注
分组 | 状态 | 调用方 | 终端/锁存 | 来源
```

- `Action ID` 全局唯一，尽量保持稳定，新增建议使用大写字母、数字和下划线。中文名称变化不要求更改 ID。
- 启动/退出要求描述动作相关物理状态：机身速度、姿态、关节状态、步态相位、支撑、动作完成等。反馈有效性、通信和驱动故障由独立安全链路处理，不把所有系统条件重复写成普通动作准入条件。
- `退出要求` 与目标 `启动要求` 可以有多个分支，具体分支由 Routes 的事件、附加条件和上下文说明。
- `用户可中断` 只表示普通用户取消能力，不代表安全管理器能否抢占。明确不可中断时，中断处理列留空。连续移动的正常停止请求不是瞬时取消控制输出。
- `失败/异常去向` 写具体 Action ID 或已定义的硬件响应，并与 Routes、RecoveryRules 一致；正常完成不要混入异常列。
- `推荐切换方式` 是节点级设计说明，不代替 Routes 的逐边 Profile。`关联需求` 保留已知需求编号；没有依据的编号不得编造。
- `关键参数（需求清单 V0.83）` 从原始需求清单回填，保留需求编号和“暂按/待冻结/待标定”标记；不得把暂定值当作已验证或冻结阈值。
- `分组` 是展示分类，不自动授予跨组切换或恢复权限；`调用方` 与 `终端/锁存` 要符合动作实际权限。

### 3.2 Routes：显式有向边

实际字段如下，每一行只允许一个源 Action 和一个目标 Action：

| 字段 | 维护规则 |
| --- | --- |
| `edge_id` | 唯一、稳定 ID，例如 E003；新增使用未占用的新 ID，不重用删除的 ID，不批量重编号 |
| `from`, `to` | 必须分别引用一个真实 Action ID；禁止用斜杠、箭头、组合名称代替节点 |
| `event` | 触发事件，如请求停止、正常完成、用户取消、外力阻挡 |
| `kind` | `正常` / `中断` / `异常` / `恢复` / `复位`，严格使用现有枚举 |
| `initiator` | 大脑、运控内部、安全管理器/硬件保护等实际触发方 |
| `source_exit` | 普通边引用 `<from>.exit`；独立安全抢占不受普通退出守卫阻塞时用 `N/A：独立安全规则优先` 或相应 N/A 说明 |
| `target_entry` | 引用 `<to>.entry`，仍需确认恢复动作自身的物理可执行条件 |
| `edge_guard` | 本边专用限制；若没有额外条件也明确说明，不留空 |
| `profile_id` | 引用 Profiles 中已有的真实 ID |
| `timeout` | 等待/交接超时；未冻结写 `待冻结`，不要捏造数值 |
| `rejection` | 控制权未交接时的拒绝/等待及必要控制保持 |
| `failure` | 已开始过渡或实际交接后失败的具体分流；不得无条件跳回源动作 |
| `context` | form、source_mode、return_anchor、资源 ID、变身 phase 等路径上下文；无特殊要求可留空 |
| `status` | `待评审` / `已评审` / `已实现` / `已验证` / `禁用` |
| `source` | 原设计路由、需求、用户修订记录等可追溯来源 |

一条 A→C→B 路径必须拆为 A→C 和 C→B 两条独立边，C 是实际 Action。A→B 与 B→A 是不同边，不能默认互为反向。相同 from/to 可以有不同 event 或 context 的平行边，不应仅因端点相同而合并。优先用 `禁用` 保留暂不开放的边和稳定 ID；同步处理受影响场景。确需删除时检查全部引用，并记录旧 ID。

区分请求被接受、调度进入过渡 Action、控制权实际交接、目标稳定完成。`SEQUENCE` 表示过渡序列调度，并不意味着进入节点的第一拍就把 RL 输出改为 PD 输出。

`恢复` 表示恢复动作完成并交回稳定状态；`复位` 表示安全模式经授权后重建控制。二者都不能标成 `正常`，也不进入任务路径搜索；恢复动作没有“正常”出边是设计选择，不是漏定义。

### 3.3 Profiles：内部切换配置

字段为 `profile_id, name, operation, parameters, constraints`。当前已有：

| ID | 语义 |
| --- | --- |
| DIRECT | 条件通过且输出兼容后原子交接 |
| GATED | 源控制持续，等待退出和接管条件 |
| RAMP_CMD | 速度命令变化率限制与渐变，不是 RL Actor 原始输出混合 |
| OVERLAY | 保留必要基座，局部关节/输入资源移交 |
| SEQUENCE | 实际动作序列调度，内部进行源动作收尾和交接 |
| RECOVERY | 按当前状态分类进入已定义的恢复动作 |
| HARDWARE | 独立硬件保护响应，不等待普通 Action 完成 |

除非交接语义确实不同，否则复用上述配置，不为每条边新增 Profile。具体关节参考、增益、速度 Ramp 的数值和算法需控制验证；不要默认把不同 RL 输出插值。Profile 本身不是动作节点。

### 3.4 RecoveryRules：公共异常规则

字段为 `rule_id, sources, to, event, guard, profile_id, status, source, context`。

`sources` 使用英文分号 `;` 分隔明确的源 Action ID 列表。构建器将每个源展开为 `rule_id::Action_ID`，类型为 `异常`。修改公共规则可能同时改变许多出边，先列出受影响源节点。新增 Action 不自动继承同组规则；按物理状态和控制范围逐项确认是否加入。仅排除某个源时修改 sources，不要误删整个规则。不要在显式 Routes 重复维护同一异常事件的同义边；确需特例时明确排除公共规则中的对应源，或证明触发条件不重叠。

当前 REC-01 为四足直立恢复、REC-02 为跌倒起身、REC-03 为姿态过渡中止、REC-04 为阻尼接管、REC-05 为硬件保护。不要把公共规则理解为无条件可执行的跳转。`build.py` 当前没有运行时优先级、规则互斥或物理可行性判断，需设计者检查；涉及规则选择机制的改动须明确说明。

### 3.5 Dependencies / Scenarios / OpenIssues

- `Dependencies`：`action, depends_on, kind, condition, status`。依赖方向表示前者需要后者控制能力，不是普通路由边。双足 CSV、牵手、局部柔顺、双足上肢回位依赖平衡基座；牵绳的两种底座是按 source_mode 择一，不是同时控制。
- `Scenarios`：`scenario_id, name, edge_ids, note, status`。`edge_ids` 以英文分号分隔，逐条引用有效显式边或公共规则展开边；检查相邻边端点连续、事件和上下文一致，不应使用禁用边作为有效任务路径。修改路由后更新受影响场景。
- `OpenIssues`：`issue_id, priority, subject, detail`。记录未决条件、物理限制及需要谁提供证据。仅在有用户确认或验证证据时关闭对应事项。
- `V1.3原路由`：原始追溯资料，不参与构建。默认保留不改。

### 3.6 SwitchConfig 结构 Sheet（Signals / Guards / ProfileParams / Scopes）

这 4 个 Sheet 只服务于 `build.py --emit-switch-config` 的 88 条显式边 + 1 条硬件合同投影；默认构建不读取、不影响现有网页/JSON/YAML/测试矩阵。

| Sheet | 字段 | 规则 |
| --- | --- | --- |
| `Signals` | `signal_id, value_type, unit, frame, source, nominal_rate_hz, freshness_ms, missing_policy, status, owner, evidence_ref, description` | 只放已声明的状态快照信号；`status=pending` 表示未冻结；AST 只能引用这里存在的 signal_id |
| `Guards` | `guard_set_id, description, expression_json, unknown_policy, status, owner, validation_method, source_ref` | `expression_json` 为空表示条件尚未结构化（pending），不得当成“无条件通过”；AST 只允许受限 op（all/any/not/compare 等），禁止脚本 |
| `ProfileParams` | `profile_id, param_name, param_type, unit, required, fixed_value, safety_critical, description, status` | 定义 7 个 Profile 的参数 schema；边上的参数值仍由生成器按 schema 填 pending，不得用 0 代替 |
| `Scopes` | `scope_ref, form_scope, display_name, members_json, source_of_truth, status, owner` | 成员列表必须引用 RobotProfile/HardwareIO 的稳定 ID；成员未冻结时 `members_json=[]` |

投影约定：

- Guard ID：Action 为 `G_<ActionID>_ENTRY/EXIT/STABLE`，边为 `G_EDGE_<edge_id>`，Profile 为 `G_PROFILE_<ID>`，规则为 `G_<rule_id>`。
- 运行投影中所有 Action/Transition/Profile/RecoveryRule 必须 `under_review` / `runtime_enabled: false`；`DAMPING_SAFE` 为 `terminal=false, latched=true`；`PASSIVE_OUTPUT` 为 `terminal=true` 且无软件普通后继。
- 复位由上层发起、运控只执行；投影中 `kind=复位` 的 `initiator` 用 `brain`，`source_exit.mode=reset_bypass`，`authorization_ref=SafetyManager`，并在 `source_metadata.reset_policy` 记录三段职责。
- 中文枚举保留在 Excel；运行投影用固定英文 token，转换表见 [docs/Action_Switch_Config.md](docs/Action_Switch_Config.md) 第 6 节。未知值必须报错，不得静默 fallback。

## 4. Collie 专用设计约束

以下为当前设计的关键约束。用户明确要求调整时，可以改动，但必须同步受影响数据并说明影响；不要无意间破坏。

- `QUAD_ROLLING` 和 `QUAD_STEPPING` 都支持轮腿协同和多地形；Rolling 并非绝不踏步。两者的正常停止统一走 `Q_MOVING_TO_STAND_PD`，源 RL 保持必要控制完成减速、差速轮速收敛、步态收尾/落脚，再共用 PD 末段。当前 E003/E004 使用 SEQUENCE，E005 为站定完成后 DIRECT。
- `QUAD_STAND_RECOVERY_PD` 是仍直立、支撑可用、处于恢复域内的异常恢复动作；与正常移动停止不同。可以复用末段 PD 执行器，但恢复入口和失败判据不能混同。负载造成的稳定静态偏移不直接判失稳。已跌倒且在起身域内才允许 `QUAD_FALL_RECOVERY`。
- 站立、坐下、趴下各自是稳定状态，六条有向 PD 过渡分别定义；未验证的直达路径不能视为可执行，不能自动反向播放原轨迹。
- Q2B/B2Q 中途失败需区分源侧 ABORT 和目标侧 COMPLETE。实际 phase、支撑转移、机构可逆性和动态可控范围尚待验证。不能冻结正在失稳的动态控制输出、只靠轨迹倒放、或仅凭时间进度保证回退；回退/向前完成必须有物理可行依据。一旦选择源侧 ABORT，失败直接进入 DAMPING_SAFE/PASSIVE_OUTPUT，不做 ABORT→COMPLETE 的二次切换；目标侧 COMPLETE 只在初始失败决策时选择，且从实测状态重新规划，不是继续原变身策略。
- `BIPED_RL_BALANCE_BASE` 是平衡基座；`BIPED_HAND_GUIDED` 是其上的交互 Bundle。默认模式可包含柔顺上肢，但外力到速度的映射必须有明确使能条件；受阻、回位、示教或其他动作期间不误触发牵手移动。基座不拥有的关节仍要有明确输出源。
- `BIPED_BALANCE_CSV_OVERLAY` 只移交声明的上肢资源；下肢平衡在仍可维持时持续运行。CSV 优先从 `BIPED_RL_BALANCE_BASE` 直接进入（E056）；若当前在 `BIPED_HAND_GUIDED`，先经 E052 退出交互至 BASE，再进入 CSV，不在 HAND 上直接叠加 CSV。用户中断与外力异常分别建边。受阻先暂停轨迹并受控让位，进入 `BIPED_UPPER_BODY_COMPLIANT_HOLD`；外力仍在时禁止强制回位，默认不自动恢复 CSV。
- `UPPER_BODY_RETURN_HOME_PD` 仅限双轮足上肢回位；四足动作库/四足姿态不得经过该 Action 回位，也不得由该 Action 进入双足。双足回位必须保留 `return_anchor`（HAND/BASE）与上肢资源上下文；Home 不等于任意 CSV 首帧。全身 RL 必须先完成动态平衡交接，不能仅靠上肢回位恢复全身控制。四足前腿承载时不能按独立上肢处理；四足如需上肢动作，应由四足专用资源或后续评审定义。
- `QUAD_ACTION_PLAYBACK` 仅处理四足动作资源；末态可为四足站立、四足坐下或四足趴下（按资源声明），不得进入双足状态或 `UPPER_BODY_RETURN_HOME_PD`。资源必须声明形态、控制范围、初末态和可中断性。
- `QUAD_POSE_ABORT_TO_SUPPORT_PD` 是姿态过渡的兜底回退：轻微异常下的重规划由源 transition 自己实现和判定；只有重规划不可行或异常升级时才进入本 Action，并默认回退该过渡的源锚点。按 `source_action + phase` 选择独立回退 profile，从实测状态规划受限 PD/WBC 轨迹；不在此 Action 内规划目标侧或第三锚点。无可用源锚点则转安全分支。
- `BIPED_FULLBODY_TO_BALANCE`（历史 ID `BIPED_FULLBODY_TO_BALANCE_PD`）是全身平衡 RL 退出策略，不是 PD：按 `skill_id` 训练，观测/动作覆盖全身 q/dq、机身状态、轮速、接触/支撑和 phase，输出经限幅与安全检查，从实测状态初始化并进入平衡基座接管域。不得用固定 PD 维持全身动态平衡；需要专用训练/验证资源，未验证前保持 P2，不开放。
- `TEACH_DRAG` 仅支持双轮足上肢非承载关节示教；四足站立/坐下/趴下不开放示教，原 E080-E082、E088-E090 已删除。从 `BIPED_HAND_GUIDED` 进入示教前必须停用外力→速度映射，避免拖动被误解释为牵手移动。
- `DAMPING_SAFE` 是仍需可信执行条件的主动控制模式，`PASSIVE_OUTPUT` 是硬件定义的终端安全状态，二者均不保证机器人站稳。硬件急停/保护独立于普通路由；不得因等待准入条件而延误必要保护。PASSIVE_OUTPUT 不设置软件普通后继。不能依据本工具直接下发机器人控制命令。`DAMPING_SAFE` 的授权复位边必须带 `form`、`return_anchor` 上下文，只能回到当前形态，不能跨形态直接复位。

## 5. 本地 Agent 的修改流程

### 5.1 先读取，再定位

1. 阅读本文件、README、当前 Action_Design.xlsx、build.py、Validation_Report.md 和 Test_Result.md。若用户有新的需求清单或修订文件，以其实际内容为准。
2. 确认工作目录与当前版本，Git 项目先执行 `git status --short`；保留用户未提交的修改。没有 Git 时先在独立备份位置保存原工作簿。不要覆盖用户已有备份。
3. 从 Excel 或 `build.read_xlsx()` 读取当前原始数据，不以历史导出文件为唯一依据。定位需要修改的 Action ID 和 Edge ID，查找入边、出边、公共规则展开边、依赖、场景及相关未决项。
4. 区分用户反馈是数据错误、生成器错误、展示错误还是尚未确认的设计需求。只修正显示问题时不要改路由数据；只改路由时不要重写整个前端或生成器。

### 5.2 进行最小范围修改

- 先形成简短变更清单，标出修改前/后、影响节点与边、是否需要同步规则/场景。对明确要求直接执行，不必逐条询问；遇到真正未决的物理条件可保留待确认，并记录假设，不要自行冻结阈值或扩大安全权限。
- 若修改 Action 的物理条件或异常出口，同步相关 Routes 的 guard、failure、context 和必要的 RecoveryRules；检查 Actions 的文字是否仍与实际边一致。
- 新增 Action 时定义所有必要入边、正常出边、用户中断出边（如允许）和异常分流；终端状态例外要明确。按需更新 Dependencies、Scenarios、OpenIssues。若只是新增技能资源，先判断能否复用现有 Action。
- 改名/合并 Action 时搜索整个工作簿所有 ID 引用，包括自由文本、规则 sources、依赖、展开边 ID、场景、默认搜索节点及文档；优先保留旧 ID，确需改名记录映射关系。
- 如果通过 Python 编辑工作簿，可使用 `openpyxl`（本地环境另行安装），按表头和 ID 查找，不按固定行号覆盖整表。构建脚本并不依赖 openpyxl；若本地工具环境无该库，可用 Excel 或在用户同意的环境中安装。避免把 Excel 导出为 CSV 后再整体重建，防止丢失其他 Sheet 和格式。

### 5.3 重新生成

在项目根目录执行以下任一命令（Windows 推荐第一条）：

```text
py -3 build.py
python build.py
python3 build.py
```

也可双击 `build.bat`。Python 3.9+，构建无需额外库。检查进程退出码和本次 `Validation_Report.md`。构建失败时旧网页可能仍然存在，不能拿旧网页充当修订结果。修复错误后重新运行，不得通过删除检查规则、过滤错误或修改报告来制造通过结果。

构建成功后，必须确保 HTML、JSON、YAML、MD、CSV、检查报告均由本次数据生成。若仅需重新打包，先确认全部派生文件已同步，不把备份、临时文件或私有日志纳入交付。

运行时投影：执行 `py -3 build.py --emit-switch-config` 会在默认产物之外生成 `action_switch/`（88 条显式边 + 1 条硬件合同）和 `Action_Switch_Review.html`。默认命令不生成，也不得手工修改；投影校验失败应视为构建失败。评审页必须保持离线：无 CDN/外部 API；数据经 JSON 安全转义；评审记录只存 `localStorage`，不写回工作簿。

### 5.4 结构与语义验收

`build.py` 已检查主要 ID/引用、Profile、条件引用、边类型、PASSIVE 出边和场景端点连续性，并对部分出入边/异常覆盖及重复候选给出提醒。它不是完整的语义检查器。0 错误不等于设计正确。

每次修改至少额外核对：

- 修改前后 Action/显式边/展开边数量变化是否符合预期；检查重复和悬空 ID、失效场景引用；禁用边不应出现在有效场景或被视为已覆盖中断/异常。
- Actions 的启动、退出、中断和失败说明是否与实际边一致；中断只包含用户取消，安全接管单独分类。
- 平行边的事件、上下文和附加条件是否足以区分；公共异常规则是否重复或漏掉源节点；恢复失败是否有有限重试和明确终点，不出现无上限的恢复循环。
- Dependency 不被当作可调用 Route；共享节点不能跨形态/锚点错误跳转；完整输出、单一控制权及必要平衡控制没有空窗。
- 任务路径搜索只是图论候选，不保证物理可行。不得根据搜索结果把边升级为已验证。
- 如生成 `action_switch/`：核对 89 条 Transition（88 显式 + 1 硬件）、209 GuardSet、所有对象 `runtime_enabled=false`；`DAMPING_SAFE terminal=false/latched=true`、`PASSIVE_OUTPUT terminal=true` 且无软件后继；复位边 `initiator=brain` + `reset_bypass` + `SafetyManager` 授权；pending 不得按 0/默认值执行。
- 如生成评审页：`Action_Switch_Review.html` 必须内联数据且 `__SWITCH_DATA__` 不残留；检查边/Action/Guard 切换、搜索、已看/有问题备注、导出 JSON/CSV、无外部网络请求、无 JavaScript 异常。评审记录只在本机浏览器。
- 如本次涉及数据规范或生成器，补充正向与反向测试，例如非法 ID、重复边 ID、无效 Profile、场景不连续和新增分组；测试数据不写入正式工作簿。

### 5.5 浏览器验收

用 Chrome/Edge 打开本次生成的 `Action_Graph.html`。若企业策略限制本地文件，可在项目目录运行 `python -m http.server 8000 --bind 127.0.0.1` 并访问 `http://localhost:8000/Action_Graph.html`（仅用于本地查看）。

至少检查本次受影响动作的邻接图和详细信息，再检查全局图、路由表、矩阵、场景、公共规则页及统计数据是否与 Excel 一致。改动前端时还应实际测试搜索、节点/边点击、分组展开、过滤、缩放/拖动、SVG/CSV 导出及控制台错误；没有浏览器能力时明确标记未测试。不要声称执行过未实际运行的测试。

保持网页离线可用：无 CDN、外部 API、上传或机器人连接。若修改模板，`__GRAPH_DATA__` 占位符必须恰好保留一次；工作簿文本必须经过安全转义，不插入可执行 HTML/JS。不要为了界面显示自行硬编码路由、数量或分组。

## 6. 交付要求

完成后给用户一份简明修订说明，包含：

- 修改的 Action ID、Edge ID、Rule ID、Profile ID 和 Scenario ID（按需），以及修改前后的关键差异；若是公共规则，说明实际受影响的展开边。
- 实际修改文件、重新生成文件、构建命令及退出结果；结构错误/提醒数量和仍待解决的问题。
- 实际执行过的浏览器/数据测试与未执行项；说明任何新增假设、未冻结阈值和对现有路由的影响。
- 本次需要用户重点验收的 Action 和具体路由。需要时更新 `Test_Result.md`，不把工具测试冒充机器人实机验证。

若工作量较大，可在根目录新增 `CHANGELOG.md` 记录每轮业务修改，默认不要求额外文档。不得自动提交、推送 Git、联网发送企业数据或部署控制系统，除非用户明确授权相应操作。

## 7. 给后续 Agent 的典型任务输入

用户可以在本地 IDE/Agent 中打开整个项目目录并发送：

```text
请先阅读根目录 AGENTS.md 和 README.md，基于当前 Action_Design.xlsx 修订本项目。
不要只修改生成的 HTML。以下是我本轮的修改意见：

1. [具体 Action 或路由的修改]
2. [新的准入准出、异常或中断要求]
3. [需要修正的展示或交互问题]

先定位现有 Action/Edge/Rule ID，确认修改影响，然后直接修改原始数据；
涉及生成器/前端问题才修改 build.py 或 viewer_template.html。
同步全部受影响的动作定义、路由、公共规则、依赖、场景和待确认项。
完成后运行 build.py，检查生成结果，并尽可能实际测试网页。
保留未涉及的设计和既有 ID；不擅自冻结控制阈值或将候选边标为已验证。
最后给我修改前后差异、构建/测试结果和我需要验收的路径。
```

只需给出中文修改意见，不要求用户自己填写 Excel 字段或手工维护图形源码。Agent 应将这些修改转换为结构化数据，并保证各输出一致。

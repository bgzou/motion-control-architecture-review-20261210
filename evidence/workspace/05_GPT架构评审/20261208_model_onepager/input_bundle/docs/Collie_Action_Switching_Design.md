# Collie Action 切换、准入准出与恢复设计说明

> 版本：V1.4 Review（2026-12-06 形态边界清理后）
> 配套：[Action_Design.xlsx](../Action_Design.xlsx)、[Action_Graph.html](../Action_Graph.html)、[Collie_Action_Graph_Design.md](Collie_Action_Graph_Design.md)
> 本文定义运控侧 Action 组织、切换和恢复逻辑，不替代软件团队的 Runner/API 架构设计，也不是运行时配置。

## 1. 四类对象与控制权

- **Action**：可调用的动作、控制模式、动作组合、姿态/形态过渡、异常恢复或安全接管。
- **Route**：两个 Action 之间的一条有向调度关系；一行只允许一个源和一个目标。
- **Profile**：小脑内部交接机制，不是可调用节点；描述源控制如何退出、目标如何接管。
- **Dependency**：控制组合关系；不是可调用路由，不能被任务路径搜索当作跳转边。

大脑负责已批准的任务动作组合；小脑负责实际控制交接的准入准出、控制权仲裁和异常安全处理。任何时刻每个受控关节只能有一个有效输出源，必要的支撑/平衡控制不能因调度切换出现空窗。

恢复及安全接管由小脑安全链路授权。Action 总表出现某个恢复 Action，不等于允许大脑在任意状态直接调用它。

## 2. Profile 语义

| Profile | 语义 | 边界 |
|---|---|---|
| `DIRECT` | 条件通过且输出兼容后原子交接 | 不适用于输出不连续或目标首拍未验证的情况 |
| `GATED` | 源控制持续，等待退出和接管条件 | 等待期间不能撤销必要的平衡输出 |
| `RAMP_CMD` | 对速度/参考命令做变化率限制 | 不是 RL Actor 原始输出插值 |
| `OVERLAY` | 保留必要基座，只移交声明的关节/输入资源 | `owns_mask` 必须明确，平衡关节不得被覆盖 |
| `SEQUENCE` | 实际动作序列调度，内部完成源收尾和交接 | 调度进入不等于第一拍就切换输出 |
| `RECOVERY` | 按当前状态分类进入已定义的恢复动作 | 不能只凭源 Action 名称盲目回退 |
| `HARDWARE` | 独立硬件保护响应 | 不等待普通 Action 完成，不设置软件普通后继 |

Profile 本身不是 Action；本轮没有新增 Profile。具体增益、Ramp 数值、超时、关节映射和 `owns_mask` 仍需控制验证。

## 3. 边的准入准出合同

每条 Route 至少明确：

| 字段 | 作用 |
|---|---|
| `event` | 触发事件：请求停止、正常完成、用户取消、外力阻挡、恢复完成等 |
| `kind` | `正常` / `中断` / `异常` / `恢复` / `复位` |
| `initiator` | 大脑、运控内部、安全管理器/硬件保护 |
| `source_exit` | 源退出条件；普通边引用 `<from>.exit`，独立安全抢占可用 N/A |
| `target_entry` | 目标准入条件；仍需确认恢复动作自身的物理可执行条件 |
| `edge_guard` | 本边专用附加条件 |
| `profile_id` | 实际内部交接机制 |
| `timeout` | 等待/交接超时；未冻结写 `待冻结` |
| `rejection` | 控制权未交接时的拒绝/等待及必要控制保持 |
| `failure` | 已开始过渡或交接后失败的具体分流，不得无条件跳回源动作 |
| `context` | `form`、`source_mode`、`return_anchor`、资源 ID、变身 phase 等 |
| `status` | `待评审` / `已评审` / `已实现` / `已验证` / `禁用` |

必须区分：请求被接受、调度进入过渡 Action、控制权实际交接、目标稳定完成。四件事不能用一个布尔值代替。

Actions 的 `关键参数（需求清单 V0.83）` 列已按原始需求清单回填，保留“暂按/待冻结/待标定”标记；这些数值不是控制参数冻结值，也不能替代本体验证。

### 3.1 kind 的语义

- `正常`：正常任务完成或正常模式切换；任务路径搜索只使用这类显式边。
- `中断`：用户取消或普通停止请求；安全接管另算。
- `异常`：异常分流、安全接管或恢复失败分流。
- `恢复`：恢复动作完成并通过稳定窗口后交回稳定状态。
- `复位`：安全模式经故障清除、人工授权和当前形态确认后重新建立控制。

恢复动作的完成边不能标成 `正常`。否则：
1. 会掩盖安全授权和恢复稳定窗口；
2. 任务路径搜索会把恢复完成当成普通任务路径；
3. Review 时无法区分“正常完成”和“异常恢复后回稳定状态”。

## 4. 正常切换

### 4.1 四足移动停止

`QUAD_ROLLING` / `QUAD_STEPPING` 都通过 `Q_MOVING_TO_STAND_PD` 回到 `QUAD_STAND`：

- Rolling 分支：受限归零速度参考，收敛差速轮速和机身角速度，保留必要的腿部支撑调整；
- Stepping 分支：等待允许退出的步态相位，完成可安全收尾的步态周期和落脚；
- 共同末段：从实测 q/dq 生成受限 PD 轨迹，收敛到当前负载档的站立包络；
- 稳定窗口通过后才交接，不能按时间进度判定完成。

### 4.2 四足姿态过渡

六个方向独立定义，不能把某条 PD 过渡简单反向播放。每条 Action 需要独立起点范围、目标姿态、轨迹和稳定判据。

### 4.3 Q2B / B2Q

`Q2B_TRANSITION` 是四足到双足的唯一正常桥；`B2Q_TRANSITION` 是双足到四足的唯一正常桥。正常完成分别进入 `BIPED_RL_BALANCE_BASE` 和 `QUAD_STAND`。

变身中途失败不简单倒放原轨迹，而是按 phase 选择：

- 源侧支撑可恢复：`Q2B_ABORT_TO_QUAD_STAND` 或 `B2Q_ABORT_TO_BIPED_BALANCE`；
- 源侧不可恢复但目标侧可完成：`Q2B_COMPLETE_TO_BIPED_BALANCE` 或 `B2Q_COMPLETE_TO_QUAD_STAND`；
- 两侧均不可行：`DAMPING_SAFE` / `PASSIVE_OUTPUT`。

这里的 COMPLETE 是“异常后目标侧受控完成”，不是继续原变身策略，也不是正常完成。目标侧完成只在初始失败决策时选择；一旦选择源侧 ABORT，失败直接进入安全分支，不再做 ABORT→COMPLETE 的二次切换。

### 4.4 双足内部

- `BIPED_RL_BALANCE_BASE` 是下肢/躯干平衡底座；
- `BIPED_HAND_GUIDED` 是默认交互 Bundle，外力到速度的映射必须有明确使能条件；
- `BIPED_BALANCE_CSV_OVERLAY` 只移交声明的上肢资源，下肢平衡持续；从 `BIPED_RL_BALANCE_BASE` 直接进入（E056），若当前在 `BIPED_HAND_GUIDED`，先经 E052 退出交互至 BASE，不在 HAND 上直接叠加 CSV；
- 全身 RL 的准备、正常退出、异常退出分别使用 `BIPED_FULLBODY_PREPARE_PD`、`BIPED_FULLBODY_TO_BALANCE`、`BIPED_FULLBODY_ABORT_TO_BALANCE`；
- `BIPED_FULLBODY_TO_BALANCE`（历史 ID `BIPED_FULLBODY_TO_BALANCE_PD`）是全身平衡 RL 退出策略，不是 PD：按 `skill_id` 训练，观测/动作覆盖全身 q/dq、机身状态、轮速、接触/支撑和 phase，输出经限幅与安全检查，从实测状态初始化并进入平衡基座接管域；未验证前保持 P2。

## 5. 四足 / 双足形态边界

这是本轮重点清理的边界：

1. 四足动作只与四足状态交接；双足动作只与双足状态交接。
2. 跨形态只能经 `Q2B_TRANSITION` / `B2Q_TRANSITION` 及其 ABORT/COMPLETE 恢复动作。
3. `UPPER_BODY_RETURN_HOME_PD` 仅限双足，不接四足动作库或四足姿态回位。
4. `TEACH_DRAG` 仅限双足非承载上肢；四足不开放示教。
5. `QUAD_ACTION_PLAYBACK` 仅处理四足资源，末态可为四足站立、坐下或趴下（按资源声明）。
6. `DAMPING_SAFE` / `PASSIVE_OUTPUT` 是形态无关安全状态；`DAMPING_SAFE` 的复位边必须带 `form` 和 `return_anchor`，只能回当前形态。

## 6. 恢复动作的出口

### 6.1 四足恢复

| 恢复动作 | 出口 | 说明 |
|---|---|---|
| `QUAD_STAND_RECOVERY_PD` | E093 `恢复` → `QUAD_STAND` | 稳定窗口通过后交回正常站立；E098/REC-02 失败转跌倒起身；REC-04/05 转安全 |
| `QUAD_FALL_RECOVERY` | E094 `恢复` → `QUAD_STAND` | 起身后仍需站立稳定判据 |
| `QUAD_POSE_ABORT_TO_SUPPORT_PD` | E095-E097 `恢复` → 站立/坐下/趴下（按源锚点三选一） | 兜底默认回退该过渡的源锚点；重规划归源 transition |

`QUAD_POSE_ABORT_TO_SUPPORT_PD` 是兜底回退，不是重规划主体。源 transition 检测到轻微异常时自己判断并重规划继续；只有重规划不可行或异常升级时才进入本 Action。本 Action 按 `source_action + phase` 选择源侧回退 profile，从实测状态回到源锚点（ST→SI 回 ST；SI→ST 回 SI；ST→LI 回 ST；LI→ST 回 LI；SI→LI 回 SI；LI→SI 回 LI），不规划目标侧或第三锚点；没有可用源锚点时才转安全分支。具体 abort profile、源锚点映射和起点包络见 I11。

### 6.2 变身恢复

| 恢复动作 | 出口 | 说明 |
|---|---|---|
| `Q2B_ABORT_TO_QUAD_STAND` | E047 `恢复` → `QUAD_STAND` | 回退失败直接进入安全分支，不再切 COMPLETE |
| `Q2B_COMPLETE_TO_BIPED_BALANCE` | E048 `恢复` → `BIPED_RL_BALANCE_BASE` | 初始失败决策选择的目标侧受控完成 |
| `B2Q_ABORT_TO_BIPED_BALANCE` | E049 `恢复` → `BIPED_RL_BALANCE_BASE` | 回退失败直接进入安全分支，不再切 COMPLETE |
| `B2Q_COMPLETE_TO_QUAD_STAND` | E050 `恢复` → `QUAD_STAND` | 初始失败决策选择的目标侧受控完成 |

### 6.3 双足恢复与安全

| 恢复动作 | 出口 | 说明 |
|---|---|---|
| `BIPED_UPPER_BODY_COMPLIANT_HOLD` | E061 `恢复` → `UPPER_BODY_RETURN_HOME_PD` | 外力解除后回位；外力仍在时禁止强拉 |
| `BIPED_FULLBODY_ABORT_TO_BALANCE` | E079 `恢复` → `BIPED_RL_BALANCE_BASE` | 全身异常退出 |
| `DAMPING_SAFE` | E099-E102 `复位` → 四足/双足状态 | 故障清除、人工授权、当前形态匹配后才允许 |
| `PASSIVE_OUTPUT` | 无普通后继 | 硬件终端安全状态，可能导致机器人倒下 |

恢复动作不是没有出口，而是出口类型为 `恢复` 或 `复位`。网页查看时需保持“恢复/复位”筛选开启；只勾选“正常”会看不到这些完成边。

## 7. Q2B / B2Q 的 phase-aware 恢复

### 7.1 不要倒放原轨迹

变身改变关节构型、质心、支撑点和机械承载关系。正向可达不代表反向安全。ABORT/COMPLETE 应定义为按 phase 选择的新恢复/完成序列：

1. 在控制周期边界冻结源 Runner；
2. 捕获 q/dq、机身姿态/角速度、轮速、驱动状态、机构限位和支撑估计；
3. 识别 phase 和当前物理状态；
4. 判断源侧支撑是否可重新建立；
5. 源侧可行则选 phase-specific rollback profile；否则判断目标侧 completion；
6. 两侧都不可行才进入 `DAMPING_SAFE` / `PASSIVE_OUTPUT`；
7. 完成后必须通过源/目标形态的稳定窗口，不能按时间进度判定。

### 7.2 逻辑 phase

| Phase | 物理状态 | 回源 | 目标侧完成 |
|---|---|---|---|
| P0 源姿态确认 | 机构未动，源形态稳定 | 取消启动，保持源状态 | 不需要 |
| P1 源侧预备 | 源支撑仍完整 | 回到源预备姿态 | 通常不需要 |
| P2 支撑/质心转移 | 支撑或机构构型已变化 | 源支撑可重建则 ABORT | 源不可恢复但目标可建立则 COMPLETE |
| P3 目标支撑捕获 | 目标支撑正在建立 | 只有回源不进一步失稳才 ABORT | 优先受控完成目标 |
| P4 目标稳定 | 目标构型已建立 | 不再 ABORT | 进入目标基座并稳定 |

逻辑 phase 必须映射到真实机构、关节位置、限位/锁止和支撑状态，不能只用时间百分比。

### 7.3 需要的输入

- `phase_id` / 机构状态；
- 关节 q/dq；
- IMU 姿态/角速度；
- 轮速、电机电流/估算力矩；
- 机构限位/锁止状态；
- 源/目标支撑估计及置信度；
- 驱动/反馈有效性。

## 8. CSV 外力、牵手与示教

### 8.1 CSV 外力阻挡

CSV 只从 `BIPED_RL_BALANCE_BASE` 直接进入（E056）；若当前在 `BIPED_HAND_GUIDED`，先经 E052 退出交互至 BASE，再进入 CSV，不在 HAND 上直接叠加。

至少联合检查关节位置跟踪误差、速度偏差、电机电流/估算力矩残差、轨迹时间推进一致性和驱动器限流/限矩状态。不能只用位置误差判断外力。

持续阻挡时：

1. 暂停 CSV 时间推进；
2. 停止 CSV 对上肢关节的输出；
3. 将上肢控制权交给 `BIPED_UPPER_BODY_COMPLIANT_HOLD`；
4. 下肢 `BIPED_RL_BALANCE_BASE` 继续平衡；
5. 不把外力自动解释为牵手速度命令；
6. 外力解除并稳定后，默认经 `UPPER_BODY_RETURN_HOME_PD` 回位；只有资源允许且能重新规划时才恢复 CSV。

### 8.2 牵手随行

`BIPED_HAND_GUIDED` 是双足默认交互 Bundle。外力到速度的映射必须有使能条件、死区、滤波、迟滞、限幅和底座姿态安全检查。外力估计未启用或校准未通过时，退回零速平衡，不能运行不可信映射。

### 8.3 示教

`TEACH_DRAG` 仅限双足上肢非承载关节。进入前必须停用牵手外力→速度映射；中断/取消时先退出拖动控制并保持柔顺，外力解除后才允许回位。正常完成可保留末态，但只能回 `BIPED_HAND_GUIDED` 或 `BIPED_RL_BALANCE_BASE`。

## 9. 验收建议

### 结构与数据

- 修改前后 Action/显式边/展开边数量符合预期；无重复 Edge ID、悬空引用、失效 Scenario。
- 每个恢复动作至少有一条 `恢复` 或 `复位` 出口，或明确是终端状态。
- 四足/双足之间没有直接普通边；所有跨形态路径包含 Q2B/B2Q。
- Scenario 相邻边端点连续，形态变化处包含变身 Action。
- Dependency 不被当作 Route；共享节点不跨形态错误跳转。

### 浏览器

- 搜索 `QUAD_STAND_RECOVERY_PD`，确认详情显示“出边类型：正常 0 · 中断 0 · 异常 4 · 恢复 1 · 复位 0”，并有 E093；双向邻居摘要应显示 `QUAD_STAND（入 REC-01::QUAD_STAND；出 E093）`。
- 打开“异常”和“恢复”筛选，确认局部图出现“双向邻居”区域，E093 与 REC-01 分别可见。
- 检查 `DAMPING_SAFE`：普通出边只有 `复位` E099-E102；另有 REC-05 硬件保护异常边。打开“复位”筛选后才显示 E099-E102。
- 检查 `PASSIVE_OUTPUT`：没有软件普通后继。
- 检查任务路径：S01 为 `E003;E005;E036;E037;E056`，直接从 BASE 进入 CSV；从 `BIPED_HAND_GUIDED` 查询到 CSV 时应为 `E052;E056`，不存在 HAND→CSV 直连；搜索时不使用 `恢复`/`复位`/`异常`/`中断` 边。

### 控制与实机

- Q2B/B2Q 每个 phase 注入失败，验证 source rollback 与 target completion；额外验证一旦选择 ABORT，失败直接进安全分支，不再切 COMPLETE；
- Rolling/Stepping 不同速度、轮速和步态相位下请求停止；
- CSV 轻推、持续抵住、突然释放、单关节阻挡和驱动故障；
- 示教外力释放/未释放两种回位请求；
- 恢复起点包络、稳定窗口、执行器余量和负载档；
- 任何时刻不得出现源/恢复 Runner 双写或平衡输出空窗。

## 10. 待确认事项

1. `E032 → QUAD_SIT` 已恢复；具体哪些四足动作资源允许坐姿末态，需资源清单确认。
2. `QUAD_ACTION_PLAYBACK` 纯上肢动作取消的内部 PD 出口是否需要显式中断边。
3. `REC-01` guard 的“承载示教排除”在四足示教删除后是否仍保留。
4. 四足是否需要独立的通用上肢回位 Action；当前设计不复用双足 `UPPER_BODY_RETURN_HOME_PD`。
5. Q2B/B2Q 真实 phase、机构锁止、支撑估计、恢复包络和超时；目标侧 COMPLETE 是否保留为初始失败决策的可选分支。
6. 上肢 home pose、低阻抗参数、外力释放阈值、牵手映射死区/限幅。
7. 全身 RL 正常退出的专用全身平衡 RL 策略、终态、异常恢复包络和训练域；未验证前保持 P2。

## 11. 证据边界

本文是候选设计说明，不是运行时配置，也不是物理可行性或安全验证报告。所有保留边为 `待评审`，没有 `已验证` 路由。恢复出口存在不代表恢复轨迹、阈值和控制参数已经冻结；必须由本体、驱动、运控联合验证后才能升级状态。

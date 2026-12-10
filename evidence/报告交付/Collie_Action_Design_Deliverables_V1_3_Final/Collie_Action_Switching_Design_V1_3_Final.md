# Collie Action 调用、过渡与异常恢复设计说明

> 版本：V1.3  
> 配套文件：`Collie_Action_Inventory_and_Routing_V1_3_Final.xlsx`、`Collie_Action_Graph_V1_3_Final.md`。  
> 本文定义运控侧 Action 组织和恢复逻辑，不替代软件团队的 Runner/API 架构设计。

## 1. 本版的核心边界

**大脑调用 Action 或 ActionBundle；小脑负责 Action 内部的策略初始化、参考量 Ramp、准入/准出检查、owns_mask 仲裁、Runner 生命周期和控制权交接。**

因此：
- Action 总表包含所有可调用的动作、动作组合、姿态过渡、形态过渡、异常恢复和安全接管。
- 内部切换机制不作为 Action，不要求大脑单独调用。
- 过渡 Action 是实际动作序列，例如 `Q_MOVING_TO_STAND_PD`、`Q2B_ABORT_TO_QUAD_STAND`、`UPPER_BODY_RETURN_HOME_PD`。
- Ramp、Gated handoff、Runner 初始化、Overlay ownership handoff 是小脑内部执行机制。
- 不再单独维护重复的“非独立Action归类”和“过渡动作模板”；对应内容归入 Action 总表或内部切换机制。

## 2. Q2B/B2Q 中途失败：回退如何实现

### 2.1 不要把回退理解为原轨迹倒放

变身过程会改变关节构型、质心位置、支撑点和机械承载关系。正向动作在某一时刻可达，不代表反向动作在同一时刻也安全。

因此，`Q2B_ABORT_TO_QUAD_STAND` 和 `B2Q_ABORT_TO_BIPED_BALANCE` 应定义为 **phase-aware 的新恢复动作序列**：

- 读取当前实际状态；
- 判断当前 phase 和支撑关系；
- 判断源侧是否仍可恢复；
- 选择该 phase 专用的回退 profile；
- 从当前实测状态重新规划；
- 逐步恢复源形态的支撑和构型；
- 到达源形态稳定锚点后再交给源稳定 Action。

它们不是原 Q2B/B2Q Runner 的时间反向播放，也不是把原策略输出取负号。

### 2.2 恢复动作的内部执行步骤

```mermaid
flowchart TD
  FAIL["Q2B / B2Q 当前 Runner 发现失败"] --> FREEZE["在控制周期边界冻结源 Runner"]
  FREEZE --> SNAP["捕获 q/dq、机身姿态/角速度、轮速、驱动状态、机构锁止和支撑估计"]
  SNAP --> PHASE{"识别 phase 与当前物理状态"}
  PHASE --> SRC{"源形态支撑可重新建立？"}
  SRC -->|"是"| ABORT["调用对应 ABORT Action<br/>选择 phase-specific rollback profile"]
  SRC -->|"否"| TGT{"目标形态能安全完成？"}
  TGT -->|"是"| COMPLETE["调用对应 COMPLETE Action<br/>选择 phase-specific forward profile"]
  TGT -->|"否"| SAFE["DAMPING_SAFE / PASSIVE_OUTPUT"]
  ABORT --> REBUILD["恢复支撑 → 质心移回 → 恢复机构/关节构型"]
  REBUILD --> CHECK["源形态稳定判据"]
  CHECK -->|"通过"| SRCSTATE["QUAD_STAND 或 BIPED_RL_BALANCE_BASE"]
  CHECK -->|"失败"| SAFE
  COMPLETE --> TARGET["完成目标构型与支撑捕获"]
  TARGET --> CHECKT["目标策略接管判据"]
  CHECKT -->|"通过"| TGTSTATE["BIPED_RL_BALANCE_BASE 或 QUAD_STAND"]
  CHECKT -->|"失败"| SAFE
```

### 2.3 Q2B：四轮足 → 双轮足中途失败

逻辑 phase 需要按真实机构动作细化。首版可先用以下五段逻辑阶段作为设计骨架：

| Phase | 物理状态 | 回源路径 | 目标侧完成路径 |
|---|---|---|---|
| P0 源姿态确认 | 尚未改变机构，四足站立稳定 | 取消启动，保持 QUAD_STAND | 不需要 |
| P1 源侧预备 | 预备姿态/质心调整，四足支撑仍完整 | 回到四足预备姿态，再 QUAD_STAND | 通常不需要 |
| P2 支撑/质心转移 | 部分支撑或机构构型已变化 | 如果四足源支撑可重新部署，执行 Q2B_ABORT_TO_QUAD_STAND | 如果源支撑不可恢复但双轮目标支撑可建立，执行 Q2B_COMPLETE_TO_BIPED_BALANCE |
| P3 目标支撑捕获 | 双轮目标支撑正在建立，源支撑可能不完整 | 只有回源不会进一步失稳时才执行 ABORT | 若目标侧更可行，受控完成到双轮平衡接管状态 |
| P4 目标稳定 | 双轮构型已建立，目标策略可接管 | 不再调用 Q2B_ABORT | 进入 BIPED_RL_BALANCE_BASE，再默认进入 BIPED_HAND_GUIDED |

`Q2B_ABORT_TO_QUAD_STAND` 的动作序列：

1. 停止 Q2B 的 phase 推进，锁定最后一个有效状态。
2. 判断源四足支撑相关机构/关节是否可逆、是否存在碰撞或限位冲突。
3. 选择当前 phase 对应的 `rollback_profile_id`。
4. 按已验证顺序恢复四足源侧支撑；支撑恢复过程中限制机身姿态和质心变化。
5. 将机身/质心移回四足支撑可控范围。
6. 将变形关节和相关腿部关节送回四足构型。
7. 检查四足支撑、机身姿态/角速度、关节误差和执行器余量。
8. 稳定窗口通过后交给 QUAD_STAND。

如果第 2 步发现源四足支撑已无法重新建立，但双轮目标支撑仍可安全建立，就不应继续强行回源，而应调用 `Q2B_COMPLETE_TO_BIPED_BALANCE`。该 Action 不是“继续旧策略不管”，而是使用目标侧 phase-specific completion profile 受控完成剩余变形。

### 2.4 B2Q：双轮足 → 四轮足中途失败

| Phase | 物理状态 | 回源路径 | 目标侧完成路径 |
|---|---|---|---|
| P0 源姿态确认 | 双轮平衡稳定，四足机构未动作 | 取消启动，保持 BIPED_RL_BALANCE_BASE | 不需要 |
| P1 双足预备 | 双轮支撑仍完整，机构刚开始展开 | 收回机构并重建双轮平衡 | 通常不需要 |
| P2 四足支撑展开 | 四足支撑正在建立，双轮源支撑可能仍可恢复 | 双轮支撑可恢复时执行 B2Q_ABORT_TO_BIPED_BALANCE | 双轮不可恢复但四足目标支撑可建立时执行 B2Q_COMPLETE_TO_QUAD_STAND |
| P3 四足承载接管 | 四足支撑已承载较大载荷，双轮回退可能更危险 | 只有双轮源支撑确实更安全时才回退 | 通常优先完成四足构型 |
| P4 四足稳定 | 四足构型和支撑已建立 | 不再调用 B2Q_ABORT | 交给 QUAD_STAND |

`B2Q_ABORT_TO_BIPED_BALANCE` 的动作序列：

1. 冻结 B2Q Runner 并捕获当前状态。
2. 判断双轮源支撑能否重新建立，检查轮端状态和变形机构是否可逆。
3. 选择 phase-specific rollback profile。
4. 按已验证顺序恢复双轮构型和轮端支撑。
5. 将机身状态送入 BIPED_RL_BALANCE_BASE 的接管范围。
6. 用当前实测状态初始化平衡策略；验证零速度平衡稳定。
7. 默认进入 BIPED_HAND_GUIDED。

如果双轮支撑已无法安全恢复，而四足支撑已经建立或能够安全完成，就调用 `B2Q_COMPLETE_TO_QUAD_STAND`，不要为了回到双轮而破坏已经建立的四足支撑。

### 2.5 回退需要哪些输入

| 输入 | 用途 | 备注 |
|---|---|---|
| `phase_id / phase_progress` | 选择回退/完成 profile | 不能只按时间百分比推断 phase |
| 关节 `q/dq` | 从真实状态重新规划 | 不能使用旧策略缓存目标 |
| IMU 姿态/角速度 | 质心和姿态约束 | 需要时间同步 |
| 轮速/电机电流/估算力矩 | 支撑、滑移和执行器负载估计 | 需结合运动学和驱动状态 |
| 机构限位/锁止状态 | 判断能否反向驱动 | 应由本体/驱动明确提供 |
| 源/目标支撑估计 | 决定回源还是前向完成 | 无足端力传感器时需给出估计置信度 |
| 驱动故障/反馈有效性 | 排除不允许软件恢复的故障 | 由独立安全链路检查 |

### 2.6 首版实现建议

优先采用：
- 变身状态机记录 phase；
- 每个 phase 对应一条回退 PD/WBC 轨迹；
- 支撑和质心转移使用约束/限幅；
- 每段完成后检查支撑与姿态；
- 只有在确定性轨迹无法覆盖的接触/质心转移阶段，才考虑训练专用 RL recovery policy。

这意味着 Q2B_ABORT/B2Q_ABORT 不一定需要 RL。它们首先是**按 phase 选择的安全动作序列**。是否用 RL 是具体控制实现选择，不是 Action 定义本身。

## 3. Q_MOVING_TO_STAND_PD：Rolling/Stepping 共用一个 Action

### 3.1 为什么可以合并

两个移动策略都要停止运动并进入 QUAD_STAND。大脑不需要知道它们内部如何完成停止，只需要调用：

`Q_MOVING_TO_STAND_PD(source_mode=ROLLING | STEPPING)`

小脑内部根据源模式选择停止分支，最后进入统一站姿 PD 收敛。

### 3.2 两个入口分支

**Rolling 分支**

- 将 vx/vy/wz 参考受限归零；
- yaw 差速轮速逐步收敛到零；
- rolling 仍可能包含腿部步态/支撑调整，因此检查当前支撑状态；
- 进入共同末段前，机身速度、角速度、轮速和支撑状态满足阈值。

**Stepping 分支**

- 等待允许退出的步态相位；
- 完成当前可安全收尾的步态周期；
- 使足端进入可支撑落脚位置；
- 进入共同末段。

**共同末段**

- 从当前实测 q/dq 生成受限 PD 轨迹；
- 目标为当前负载档 QUAD_STAND 参考；
- 约束关节速度、加速度、jerk、力矩/电流和关节限位；
- 姿态、角速度、关节误差、支撑和执行器余量通过稳定窗口后交给 QUAD_STAND。

### 3.3 与 QUAD_STAND_RECOVERY_PD 的区别

| 项目 | Q_MOVING_TO_STAND_PD | QUAD_STAND_RECOVERY_PD |
|---|---|---|
| 触发 | 大脑正常停止移动 | 安全监测发现站姿异常 |
| 起点 | Rolling/Stepping 的可控移动状态 | 仍直立、有支撑，但姿态偏离 |
| 目标 | 正常负载档站立姿态 | 最近可达的安全站立姿态 |
| 是否允许异常状态 | 不处理已经失控的状态 | 只处理在恢复包络内的状态 |
| 失败处理 | 转异常分类 | 转跌倒起身或安全模式 |

## 4. QUAD_STAND_RECOVERY_PD 怎么实现

它不是把关节直接拉回一个固定 `q_stand`。建议分成四段：

1. **状态捕获**：记录当前 q/dq、机身姿态/角速度、轮速、支撑估计、电机电流/力矩余量。
2. **起点分类**：确认机器人仍直立、支撑可用、驱动可控，且状态在某个恢复 profile 的起点范围内。
3. **受限恢复轨迹**：根据负载档选择站姿参考；从当前实测状态生成新的 PD/WBC 轨迹，限制关节速度、加速度、jerk 和力矩。
4. **稳定确认**：不是轨迹时间到就完成；需要姿态、角速度、关节误差、支撑和执行器余量通过稳定窗口。

若起点超出恢复包络，不应继续强拉：
- 已跌倒且在起身策略训练域：QUAD_FALL_RECOVERY；
- 驱动/反馈不可信：DAMPING_SAFE 或 PASSIVE_OUTPUT；
- 其他无法恢复状态：安全管理器按风险选择，不允许无限尝试。

## 5. BIPED_BALANCE_CSV_OVERLAY：外力阻挡如何识别

### 5.1 检测量

CSV 播放时，至少需要联合检查：

\[
e_q=q_{\mathrm{ref}}-q
\]

- 关节位置跟踪误差；
- 关节实际速度与 CSV 期望速度的偏差；
- 电机电流/估算力矩；
- 基于动力学模型的力矩残差；
- 轨迹时间推进与实际关节运动是否一致；
- 驱动器限流/限矩状态。

外力矩可作为估计量：

\[
\hat\tau_{\mathrm{ext}}=\hat\tau_{\mathrm{motor}}-\tau_{\mathrm{model}}(q,\dot q,\ddot q)
\]

无腕部力传感器时，这只是关节外力矩的代理估计，受摩擦、减速器回差、重力补偿和电流标定误差影响。不能声称直接测得了手部外力。

### 5.2 分级处理

| 级别 | 现象 | 处理 |
|---|---|---|
| 正常 | 跟踪误差和力矩残差在范围内 | CSV 正常推进 |
| 短时扰动 | 短时间误差增加，未达到持续阈值 | 暂停或减慢轨迹推进，受限柔顺处理 |
| 持续阻挡/用户抵住 | 误差、速度偏差和力矩残差持续异常 | 停止 CSV 时间推进，调用 BIPED_UPPER_BODY_COMPLIANT_HOLD |
| 驱动/反馈异常 | 驱动 fault、反馈失效或持续饱和 | 上肢局部 DAMPING_SAFE 或硬件保护；下肢平衡独立运行 |

### 5.3 为什么不立即反向回退

如果用户正在抵住机器人手臂，立即反向播放 CSV 可能让机器人继续向用户施力。正确做法是：

1. 暂停 CSV 时间推进。
2. 停止 CSV 对上肢关节的输出。
3. 把上肢控制权交给 BIPED_UPPER_BODY_COMPLIANT_HOLD。
4. 下肢 BIPED_RL_BALANCE_BASE 继续平衡。
5. 等待外力残差低于释放阈值并稳定保持。
6. 外力解除后，默认调用 UPPER_BODY_RETURN_HOME_PD；只有资源允许且能从当前实测状态重新规划时，才恢复 CSV。

`BIPED_UPPER_BODY_COMPLIANT_HOLD` 不把外力映射为底座速度。否则用户只是抵住手臂，机器人却可能开始移动。

## 6. BIPED_HAND_GUIDED 作为默认双足交互模式

### 6.1 Action 组织

`BIPED_RL_BALANCE_BASE` 是下肢/躯干平衡底座；`BIPED_HAND_GUIDED` 是默认交互 Bundle。

| 控制层 | 控制方式 | 作用 |
|---|---|---|
| 下肢/躯干 | RL 平衡基座 | 始终保持双轮平衡并执行速度参考 |
| 上肢 | 重力补偿 + 低阻抗 | 人可以推动/牵引上肢，不与人硬顶 |
| 外力估计 | 电流/力矩残差 + 运动学 | 估计手部交互方向和大小 |
| 导纳外环 | 受限速度映射 | 将手部外力映射为 vx/wz 等运动参考 |
| 安全限制 | 死区、滤波、迟滞、限幅、变化率限制 | 防止噪声或突然推力导致速度突变 |

上肢阻抗可写成：

\[
\tau=\tau_g+K_p(q_{\mathrm{ref}}-q)-K_d\dot q
\]

低 Kp 让上肢具有柔顺性，Kd 限制运动速度；重力补偿用于抵消上肢自身重力。Kp/Kd 不能只追求低，需要按关节负载、摩擦和驱动器能力验证。

若没有腕部力传感器，可用：

\[
\hat\tau_{\mathrm{ext}}=\hat\tau_{\mathrm{motor}}-\tau_{\mathrm{model}}
\]

并结合末端 Jacobian：

\[
\hat F_{\mathrm{hand}}\approx (J^T)^\dagger\hat\tau_{\mathrm{ext}}
\]

再经过导纳映射。该估计必须经过标定和限幅；若残差可信度不足，冻结手部力到速度映射，退回零速平衡保持。

### 6.2 全身 RL 的准备、正常退出和异常退出

全身 RL 的初态准备、正常结束和异常中止是三种不同动作，均列入 Action 总表：

- `BIPED_FULLBODY_PREPARE_PD`：当前姿态不在某个技能的初始状态范围时，执行该技能专用的起始姿态准备序列；准备完成后再启动全身 RL。
- `BIPED_FULLBODY_TO_BALANCE_PD`：全身 RL 正常结束，但下肢/躯干终态还不在平衡基座接管范围时，执行技能专用的正常退出轨迹，再交回 `BIPED_RL_BALANCE_BASE`。
- `BIPED_FULLBODY_ABORT_TO_BALANCE`：全身 RL 运行中发生异常时，只有当前状态落在经过验证的异常恢复包络内才执行。

三者不能混用。上肢回位 Action 不能代替下肢/躯干恢复到平衡基座接管范围。

### 6.3 默认模式与动作结束后的回归

建议把双足默认状态定义为：

`BIPED_RL_BALANCE_BASE + BIPED_HAND_GUIDED`

其中 BIPED_HAND_GUIDED 是交互层，BIPED_RL_BALANCE_BASE 是下肢平衡底座。没有外力时，速度命令为零，机器人保持平衡。

- Q2B 完成：平衡基座稳定后默认进入 BIPED_HAND_GUIDED。
- CSV 正常完成：末态在 home 范围内则直接交接；否则 UPPER_BODY_RETURN_HOME_PD 后进入 BIPED_HAND_GUIDED。
- 全身 RL 完成：若终态不在平衡基座接管范围，先调用 BIPED_FULLBODY_TO_BALANCE_PD；随后确保下肢/躯干由平衡基座稳定接管，再处理上肢 home，最后进入 BIPED_HAND_GUIDED。
- TEACH_DRAG 中断：停止录制，退出拖动控制；外力释放后调用 UPPER_BODY_RETURN_HOME_PD，再回到原形态默认控制。
- 若 hand-guided 外力估计未启用/校准未通过：退回 BIPED_RL_BALANCE_BASE 零速平衡，而不是运行不可信的外力映射。

## 7. 统一上肢回位 Action

`UPPER_BODY_RETURN_HOME_PD` 是一个真实的姿态过渡 Action，可以复用给多个上层动作。

### 7.1 执行逻辑

1. 确认当前上肢控制权已释放。
2. 确认外力/阻挡残差已低于释放阈值。
3. 捕获当前上肢 q/dq。
4. 按当前形态和动作资源选择 home pose profile。
5. 从当前实测状态生成 PD 轨迹，约束速度、加速度、jerk、力矩和关节限位。
6. 达到 home pose 允许范围并稳定后，交给默认上肢控制器。

默认采用 PD 重新规划，不默认反向播放原 CSV。反向 CSV 只有在资源专门验证可逆、当前状态仍在轨迹管道内、无外力阻挡时才可用。

### 7.2 复用范围

| 来源 | 何时调用 | 回位后 |
|---|---|---|
| BIPED_BALANCE_CSV_OVERLAY | 正常结束/用户中断，且外力已解除 | BIPED_HAND_GUIDED |
| BIPED_FULL_BODY_RL | 全身策略先把下肢交还平衡基座后，上肢仍未 home | BIPED_HAND_GUIDED |
| TEACH_DRAG | 上肢示教中断/取消 | 原稳定姿态或 BIPED_HAND_GUIDED |
| QUAD_ACTION_PLAYBACK | 资源声明为纯上肢动作且末态需要回位 | 原四足稳定姿态 |

正常完成 TEACH_DRAG 时是否保留示教末态，应由示教任务参数决定；中断/取消才默认回位。

## 8. Action 表与内部机制表如何避免重复

### Action 总表

只记录大脑可调用或小脑安全管理器可调用的 Action：
- 普通稳定状态/移动 Action；
- 有向姿态过渡 Action；
- Q2B/B2Q 形态过渡 Action；
- 移动停止和上肢回位等过渡动作序列；
- 异常恢复 Action；
- 安全接管 Action 和终端安全状态；
- ActionBundle。

### 内部切换机制

只记录小脑内部如何执行：
- Runner 状态捕获和初始化；
- Gated handoff；
- Command/reference ramp；
- owns_mask 原子移交；
- Overlay 仲裁；
- 安全覆盖和故障锁存。

例如，大脑调用 `BIPED_BALANCE_CSV_OVERLAY`，小脑内部完成上肢控制权移交；CSV 结束后，小脑内部按 Action 总表调用 `UPPER_BODY_RETURN_HOME_PD`，再回到 `BIPED_HAND_GUIDED`。大脑不需要逐个控制 Ramp 和 Runner。

## 9. 关键实现与验收实验

### Q2B/B2Q
- 在每个逻辑 phase 的入口、出口和中间状态注入可控失败。
- 验证 source rollback 和 target completion 两种路径。
- 对关键变形关节/机构分别注入卡滞、限位和反馈异常。
- 验证任意时刻没有源 Runner 与恢复 Runner 双写。
- 验证恢复完成后源/目标策略都能从实测状态初始化并稳定。

### Q_MOVING_TO_STAND_PD
- Rolling：不同 vx/vy/wz 和轮速下请求停止，验证差速轮速、机身角速度和腿部支撑收敛。
- Stepping：在不同步态相位请求停止，验证允许退出相位、落脚和共同 PD 末段。
- 验证负载变化时站立目标使用正确负载档。

### CSV 外力异常
- 轻推、持续抵住、突然释放、反向推、单关节阻挡和驱动故障分别测试。
- 记录 q_ref/q/dq、电流/估算力矩、残差、CSV 时间和控制权变化。
- 验证持续阻挡时不会继续播放，也不会自动反向推人。
- 验证下肢平衡基座不因上肢 Overlay 异常被错误关闭。

### Hand-guided 与上肢回位
- 测试不同方向、不同幅度的外力输入，确认死区、限速、迟滞和释放行为。
- 验证无外力时速度参考回零。
- 在外力未释放时请求回位，必须保持柔顺而不是强拉。
- 验证 CSV 和 TEACH_DRAG 中断都能调用同一上肢回位 Action。
- 验证全身 RL 必须先恢复平衡基座接管，再执行上肢回位。

## 10. 待确认事项

Excel 的“待确认事项”工作表给出负责人和优先级。当前 P0 项主要是：
1. Q2B/B2Q 真实 phase、机构锁止状态和支撑估计；
2. 源回退与目标完成的物理可行域；
3. Rolling/Stepping 停止分支和共用站姿末段；
4. CSV 外力估计能力和腕部力传感器需求；
5. 上肢 home pose、低阻抗参数、外力释放判据；
6. BIPED_HAND_GUIDED 的外力映射和安全约束；
7. 全身 RL 终态和异常恢复包络。

## 11. 设计边界

本版依据用户提供的 V1.3 Action 表和此前 Collie Action 设计输入。Q2B/B2Q phase 化回退、CSV 外力检测、hand-guided 默认交互模式和统一上肢回位是本版提出的设计方案，不表示当前本体已经具备这些能力。逻辑 phase、传感器可用性、阈值、轨迹和控制参数必须经本体、驱动、运控联合验证后冻结。

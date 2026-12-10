# Collie Action Graph

> 版本：V1.3  
> 设计边界：Action 是大脑可调用的动作或动作组合；Ramp、Gated handoff、Runner 初始化、控制权移交等属于小脑内部机制，不是 Action。所有可调用的姿态过渡、形态过渡、异常恢复和安全接管均列入 Action 总表。

## 1. 总体组织

- `QUAD_ROLLING` 与 `QUAD_STEPPING` 是两种四足移动控制组织，均需要多地形能力。Rolling 不等于完全不踏步；其 yaw 可通过轮端差速实现。
- 两种移动模式统一通过 `Q_MOVING_TO_STAND_PD` 回到 `QUAD_STAND`，内部根据源模式选择减速/步态收尾分支。
- `QUAD_STAND_RECOVERY_PD` 只处理仍直立、有支撑且在恢复轨迹范围内的姿态偏离；`QUAD_FALL_RECOVERY` 负责从跌倒姿态起身。
- Q2B/B2Q 中途异常不简单倒放原策略。先判断源侧回退可行性与目标侧完成可行性，再选择 ABORT、COMPLETE 或安全终端。
- 双足下肢/躯干由 `BIPED_RL_BALANCE_BASE` 持续平衡；`BIPED_HAND_GUIDED` 是默认交互 Bundle，上肢重力补偿+低阻抗，手部外力经导纳映射成受限底座速度。
- CSV/TEACH_DRAG/上肢动作统一复用 `UPPER_BODY_RETURN_HOME_PD`；持续外力阻挡时先进入 `BIPED_UPPER_BODY_COMPLIANT_HOLD`，不能强行回位。
- `DAMPING_SAFE` 是主动阻尼安全 Action；`PASSIVE_OUTPUT` 是终端硬件/驱动安全状态。

## 2. 四足移动与统一站定 Action

```mermaid
flowchart LR
  ST["QUAD_STAND"]
  R["QUAD_ROLLING<br/>轮腿协同 / yaw差速"]
  W["QUAD_STEPPING<br/>显式步态相位"]
  STOP["Q_MOVING_TO_STAND_PD<br/>统一移动退出 Action"]

  ST -->|"启动 rolling"| R
  ST -->|"启动 stepping"| W
  R <-->|"Gated + 内部命令渐入"| W
  R -->|"大脑调用统一停止 Action<br/>source_mode=ROLLING"| STOP
  W -->|"大脑调用统一停止 Action<br/>source_mode=STEPPING"| STOP
  STOP -->|"共同末段：PD站姿收敛 + 稳定窗口"| ST
```

`Q_MOVING_TO_STAND_PD` 有两个入口分支：

| 分支 | 执行过程 |
|---|---|
| Rolling | 受限归零 vx/vy/wz；收敛差速轮速和机身角速度；保留 rolling 策略需要的腿部支撑调整；满足末段入口条件后进入共同 PD 站定。 |
| Stepping | 等待允许退出的步态相位；完成当前可安全收尾的步态周期和落脚；进入共同 PD 站定。 |
| 共同末段 | 从当前实测 q/dq 生成受限 PD 轨迹，收敛到负载档 QUAD_STAND 允许包络；姿态、角速度、关节误差、支撑和执行器余量通过稳定窗口。 |

Rolling 不是“不踏步”。它可以包含腿部支撑调整/步态动作，主要区别是运动输出和 yaw 实现方式；停止时不能假设腿部完全静止。

## 3. 正常四足姿态路由

```mermaid
flowchart LR
  ST["QUAD_STAND"]
  SI["QUAD_SIT"]
  LI["QUAD_LIE_DOWN"]
  A["Q_STAND_TO_SIT_PD"]
  B["Q_SIT_TO_STAND_PD"]
  C["Q_STAND_TO_LIE_PD"]
  D["Q_LIE_TO_STAND_PD"]
  E["Q_SIT_TO_LIE_PD"]
  F["Q_LIE_TO_SIT_PD"]
  ST --> A --> SI
  SI --> B --> ST
  ST --> C --> LI
  LI --> D --> ST
  SI --> E --> LI
  LI --> F --> SI
```

每条有向姿态路径在 Action 总表中独立列出。底层可复用 PD 轨迹执行器，但每条 Action 需要独立起点范围、目标姿态、轨迹和稳定判据。

## 4. Q2B/B2Q 变身与中途恢复

```mermaid
flowchart TD
  QST["QUAD_STAND"] --> Q2B["Q2B_TRANSITION"]
  Q2B --> QDEC{"变身异常：检查当前phase"}
  QDEC -->|"源四足支撑可恢复"| QA["Q2B_ABORT_TO_QUAD_STAND"]
  QDEC -->|"源支撑不可恢复，但双轮目标可完成"| QC["Q2B_COMPLETE_TO_BIPED_BALANCE"]
  QDEC -->|"两侧均不可行"| SAFE["DAMPING_SAFE / PASSIVE_OUTPUT"]
  QA --> QST
  QC --> BB["BIPED_RL_BALANCE_BASE"]
  BB --> HG["BIPED_HAND_GUIDED"]

  HG --> B2Q["B2Q_TRANSITION"]
  B2Q --> BDEC{"变身异常：检查当前phase"}
  BDEC -->|"双轮源支撑可恢复"| BA["B2Q_ABORT_TO_BIPED_BALANCE"]
  BDEC -->|"双轮不可恢复，但四足目标可完成"| BC["B2Q_COMPLETE_TO_QUAD_STAND"]
  BDEC -->|"两侧均不可行"| SAFE
  BA --> BB
  BC --> QST
```

### 4.1 关键原则

`Q2B_ABORT_TO_QUAD_STAND` 和 `B2Q_ABORT_TO_BIPED_BALANCE` 都是可调用的恢复动作序列，不是把原变身轨迹的时间倒放。

它们由以下步骤组成：

1. **冻结源变身 Runner**：在控制周期边界停止推进原变身动作，锁定当前 phase；不能让源 Runner 和 abort Runner 同时写相同关节。
2. **捕获当前状态**：读取关节 q/dq、机身姿态/角速度、轮速、可用的支撑估计、机构限位/锁止状态和驱动状态。
3. **判断回源可行性**：确认源形态的支撑是否能够重新建立、关键机构是否可逆、回退路径是否处于验证包络内。
4. **选择 phase-specific profile**：从当前实测状态生成新的恢复轨迹；先恢复支撑和质心，再恢复源形态机构/关节构型。
5. **重建源形态稳定状态**：Q2B 回到 QUAD_STAND；B2Q 回到 BIPED_RL_BALANCE_BASE。目标基座以实测状态重新初始化并通过稳定窗口。
6. **失败时不盲目重试**：源侧不可恢复但目标侧可安全完成时，改走 COMPLETE Action；两侧都不可行才进入 DAMPING_SAFE/PASSIVE_OUTPUT。

### 4.2 逻辑 phase（必须映射到真实机构）

| 逻辑 phase | Q2B 回退/完成 | B2Q 回退/完成 |
|---|---|---|
| P0 源姿态确认 | 尚未改变机构，取消启动并保持 QUAD_STAND。 | 尚未改变机构，取消启动并保持双轮平衡。 |
| P1 源侧预备 | 四足支撑完整时，回到四足预备姿态并恢复 QUAD_STAND。 | 双轮支撑完整时，回到双轮构型并恢复平衡。 |
| P2 支撑/质心转移 | 判断四足源支撑是否能重新部署；能则回源，否则评估双轮目标完成。 | 判断双轮源支撑能否重建；能则回源，否则评估四足目标完成。 |
| P3 目标支撑捕获 | 若四足回退会进一步失稳，则受控完成双轮目标构型。 | 若双轮回退会进一步失稳，则受控完成四足目标构型。 |
| P4 目标稳定 | 双轮构型已稳定，进入 BIPED_RL_BALANCE_BASE，再默认进入 BIPED_HAND_GUIDED。 | 四足构型已稳定，进入 QUAD_STAND。 |

逻辑 phase 不是按时间百分比切分。实际 phase 必须根据本体变形机构、关节/连杆位置、机械限位/锁止和支撑状态定义。

### 4.3 为什么不能直接倒放原轨迹

- 变形过程中质心和支撑关系会变化，正向与反向的受力条件不对称。
- 某些机构在中间位置可能已改变承载路径，原轨迹反向播放不一定能重新建立源支撑。
- 执行器故障或机构卡死时，反向驱动可能进一步增加结构载荷。
- 原变身策略可能只在正向训练/验证过，没有证明反向状态处于策略分布内。

首版建议先采用 **phase 状态机 + PD/WBC 专用恢复轨迹**；只有在质心/接触转移无法由确定性轨迹可靠覆盖时，再考虑为特定 phase 训练专用 RL recovery policy。

## 5. 双足默认模式与上肢控制权

```mermaid
flowchart TD
  BASE["BIPED_RL_BALANCE_BASE<br/>下肢/躯干平衡 Runner"]
  HAND["BIPED_HAND_GUIDED<br/>默认交互 Bundle"]
  CSV["BIPED_BALANCE_CSV_OVERLAY<br/>上肢 CSV owns_mask"]
  FULLPREP["BIPED_FULLBODY_PREPARE_PD<br/>全身技能初态准备"]
  FULL["BIPED_FULL_BODY_RL<br/>全身策略独占"]
  FULLEXIT["BIPED_FULLBODY_TO_BALANCE_PD<br/>正常终态回平衡基座"]
  HOLD["BIPED_UPPER_BODY_COMPLIANT_HOLD"]
  HOME["UPPER_BODY_RETURN_HOME_PD"]
  BASE -->|"稳定后默认进入"| HAND
  HAND -->|"启动 CSV：上肢控制权交接"| CSV
  CSV -->|"末态已在 home 范围"| HAND
  CSV -->|"末态/中断需回位"| HOME --> HAND
  CSV -->|"持续外力阻挡"| HOLD
  HOLD -->|"外力释放稳定"| HOME
  HAND -->|"初态不匹配时"| FULLPREP --> FULL
  HAND -->|"初态已匹配"| FULL
  FULL -->|"终态已在 base 接管范围"| BASE
  FULL -->|"终态未匹配"| FULLEXIT --> BASE
  BASE -->|"上肢不在home时"| HOME
  HOME --> HAND
```

### 5.1 BIPED_HAND_GUIDED 的定位

`BIPED_RL_BALANCE_BASE` 是下肢/躯干持续运行的平衡基座；`BIPED_HAND_GUIDED` 是其上的默认交互 Bundle：

- 下肢：RL 平衡基座持续运行。
- 上肢：重力补偿 + 低刚度/低阻尼阻抗控制，保持柔顺。
- 外力输入：估计手部/上肢外力，经导纳映射为受限 vx/wz 等底座运动参考。
- 无外力：速度参考回零，基座保持零速平衡。

因此，Q2B 完成后建议先让平衡基座稳定，再默认进入 BIPED_HAND_GUIDED。若手部外力估计功能未启用或校准未通过，则退回纯 BIPED_RL_BALANCE_BASE 零速平衡。

### 5.2 上肢柔顺控制与手部外力估计

上肢关节控制可采用重力补偿加低阻抗形式：

\[
\tau = \tau_g + K_p(q_{\mathrm{ref}}-q)-K_d\dot q
\]

其中 \(K_p\) 需要足够低以允许人手推动，但仍要保证关节不会因重力和外部扰动失控；\(K_d\) 用于限制运动速度。实际参数必须按关节、负载和驱动器能力验证，不能只把 Kp/Kd 设得越低越好。

没有腕部力传感器时，可由电机电流/力矩估计和动力学模型残差估计外力矩：

\[
\hat{\tau}_{ext} = \hat{\tau}_{motor} - \tau_{model}(q,\dot q,\ddot q)
\]

再结合末端 Jacobian 做手部外力估计：

\[
\hat F_{hand} \approx (J^T)^\dagger \hat{\tau}_{ext}
\]

该估计受减速器摩擦、回差、重力模型误差和电机电流标定影响，不能当成直接测得的手部力。进入速度映射前必须经过死区、滤波、迟滞、限幅、加速度限制和底座姿态安全检查。

## 6. CSV 外力阻挡与异常恢复

```mermaid
flowchart TD
  CSV["BIPED_BALANCE_CSV_OVERLAY"] --> DET{"跟踪误差、速度偏差、力矩残差是否持续异常？"}
  DET -->|"否"| CSV
  DET -->|"短时扰动"| PAUSE["暂停CSV时间推进<br/>受限柔顺处理"]
  DET -->|"持续外力/阻挡"| HOLD["BIPED_UPPER_BODY_COMPLIANT_HOLD"]
  PAUSE --> HOLD
  HOLD --> REL{"外力残差低于释放阈值<br/>并持续满足稳定时间？"}
  REL -->|"否"| HOLD
  REL -->|"是"| HOME["UPPER_BODY_RETURN_HOME_PD"]
  HOME --> HAND["BIPED_HAND_GUIDED"]
```

建议联合使用：

- 关节位置跟踪误差 \(e_q=q_{\mathrm{ref}}-q\)；
- 关节速度与轨迹期望速度偏差；
- 电机电流/估算力矩与模型预测力矩残差；
- 轨迹推进时间与实际关节运动是否一致；
- 驱动器是否持续限流/限矩。

**不要只用位置误差判断外力。** 单个关节跟踪差也可能来自电机故障、反馈异常或轨迹不连续。

外力阻挡时的原则：

1. 立即暂停 CSV 时间推进，不能让轨迹继续向前积累误差。
2. 将上肢 owns_mask 交给 `BIPED_UPPER_BODY_COMPLIANT_HOLD`。
3. 下肢 `BIPED_RL_BALANCE_BASE` 继续运行。
4. 不把该外力自动解释为 BIPED_HAND_GUIDED 的底座速度输入，避免误触发机器人移动。
5. 外力解除后，默认通过 `UPPER_BODY_RETURN_HOME_PD` 回到默认姿态；只有资源允许且能从当前实测状态重新规划时，才恢复 CSV。
6. 外力仍存在时禁止强行回位或倒放 CSV，避免和人对抗。

## 7. 统一上肢回位 Action

`UPPER_BODY_RETURN_HOME_PD` 是一个真实可调用的姿态过渡 Action，不是一个切换方式。

适用：
- BIPED_BALANCE_CSV_OVERLAY 正常结束或中断；
- TEACH_DRAG 中断/取消；
- 四足动作库中纯上肢动作结束/中断；
- BIPED_FULL_BODY_RL 完成并且下肢已交回平衡基座后，上肢仍未回到 home。

执行过程：
1. 确认上肢控制权已经释放，且没有持续外力阻挡。
2. 捕获当前上肢 q/dq。
3. 从当前状态生成限速 PD 轨迹到形态/任务配置的 home pose。
4. 完成关节位置、速度和跟踪误差稳定判据。
5. 将上肢控制权交给 BIPED_HAND_GUIDED 或原形态的默认姿态控制。

默认使用 PD 从当前状态规划新轨迹；不默认反向播放 CSV。只有专门验证过时间可逆、初末态兼容且无外力阻挡的资源，才允许使用反向 CSV profile。

若上肢已经位于 home 允许范围内，可跳过该 Action，直接完成控制权交接。

## 8. Action 与内部切换机制的边界

### 大脑可以调用的 Action / ActionBundle

例如：
- `Q_MOVING_TO_STAND_PD`
- `Q2B_TRANSITION`
- `Q2B_ABORT_TO_QUAD_STAND`
- `B2Q_ABORT_TO_BIPED_BALANCE`
- `BIPED_HAND_GUIDED`
- `BIPED_BALANCE_CSV_OVERLAY`
- `UPPER_BODY_RETURN_HOME_PD`
- `BIPED_UPPER_BODY_COMPLIANT_HOLD`

这些均列在 Excel 的 Action 总表。

### 小脑内部机制，不是 Action

- Gated handoff：等待源退出和目标接管条件。
- Command/reference ramp：速度、关节参考或经验证增益平滑。
- Runner 初始化和状态捕获。
- owns_mask 原子移交和 Overlay 仲裁。
- 策略预加载、观测初始化和首拍输出检查。
- OutputGuard、安全覆盖和故障锁存。

这些机制在 Action 被调用时由小脑内部执行，不要求大脑逐个调用。

## 9. 安全分支

- `QUAD_STAND_RECOVERY_PD` 只处理仍直立且可恢复的状态。
- `QUAD_FALL_RECOVERY` 处理跌倒起身；起身完成后仍需站立稳定判据。
- Q2B/B2Q 的 ABORT/COMPLETE 由 phase 和支撑可行性选择。
- CSV 外力阻挡优先上肢柔顺保持，不中断健康的下肢平衡基座。
- `DAMPING_SAFE` 仍是主动控制，可按关节子集接管。
- `PASSIVE_OUTPUT` 是终端硬件状态，可能导致机器人倒下，不能作为普通异常的默认后继。

## 10. 关键待确认项

1. Q2B/B2Q 实际 phase 与机械动作、关节位置、锁止状态的映射。
2. 各 phase 的源侧 rollback envelope 和目标侧 completion envelope。
3. 变身故障检测所需的传感器/驱动状态是否可用且同步。
4. Q_MOVING_TO_STAND_PD 两种源模式的入口范围、停止 profile 和共用末段。
5. QUAD_STAND_RECOVERY_PD 的起点包络、负载档和进展判据。
6. QUAD_FALL_RECOVERY 的跌倒姿态覆盖、训练域和失败条件。
7. CSV 外力估计是否有足够的电流/力矩模型支持，是否需要腕部力传感器。
8. 上肢 home pose、回位速度/力矩限制和外力释放判据。
9. BIPED_HAND_GUIDED 的力到速度映射、死区、滤波、限幅和安全约束。
10. 全身 RL 终态和异常 abort 能力是否需要训练。

## 11. 证据与推断边界

本版 Action 名称和需求组织以用户本轮提供的 Action 总表为基线；具体的 phase 化变身回退、CSV 外力判定、hand-guided 默认模式和上肢统一回位，是基于本体控制逻辑提出的 Collie 设计建议，不应标记为现有硬件或 T1 已经实现的能力。具体阈值、机构 phase、传感器可用性和控制参数均待本体/驱动/运控联合验证。

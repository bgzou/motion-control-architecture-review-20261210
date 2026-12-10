# Collie Action Graph 设计说明

> 版本：V1.4 Review（2026-12-10 运镜接口确认后）
> 配套：[Action_Design.xlsx](../Action_Design.xlsx)、[Action_Graph.html](../Action_Graph.html)、[Action_Graph.md](../Action_Graph.md)、[Collie_Action_Switching_Design.md](Collie_Action_Switching_Design.md)
> 定位：设计评审说明，不是运行时配置，不是机器人控制软件。

## 1. Action 与形态边界

本项目把可调用的动作、控制模式、动作组合和实际过渡/恢复序列都定义为 Action。Route 是两个 Action 之间的有向调度关系；Profile 是小脑内部交接机制；Dependency 是控制组合关系，三者不混用。

当前设计遵守以下形态边界：

- **四足动作只与四足状态交接**，包括站立、坐下、趴下、移动、姿态过渡、楼梯、牵绳和四足动作库。
- **双足动作只与双足状态交接**，包括平衡基座、牵手随行、CSV Overlay、运镜、全身 RL、双足示教和双足上肢回位。
- **四足与双足之间只能经过 `Q2B_TRANSITION` / `B2Q_TRANSITION`**，以及对应的 ABORT/COMPLETE 恢复动作；不存在四足动作直接进入双足动作，或双足动作直接进入四足动作的普通边。
- `DAMPING_SAFE` 和 `PASSIVE_OUTPUT` 是形态无关的安全状态/响应；它们不是四足或双足的任务状态。`DAMPING_SAFE` 的授权复位边必须带当前形态上下文。
- `UPPER_BODY_RETURN_HOME_PD` 仅用于双足上肢回位；四足动作库和四足姿态不经过该 Action 回位。
- `TEACH_DRAG` 仅用于双足上肢非承载关节示教；四足不开放示教。
- `QUAD_ACTION_PLAYBACK` 仅处理四足动作资源；末态可为四足站立、坐下或趴下，按资源声明选择。
- `BIPED_CAMERA_MOVE` 仅用于双足运镜：运镜解算在上游，运控只跟踪“上肢 12 维关节 PD 目标 + 底盘 2 维速度指令”；下半身复用平衡基座，不进入四足动作库，也不经过四足回位。

### 1.1 正常、恢复、复位、异常的区别

| kind | 语义 | 是否进入任务路径搜索 |
|---|---|---|
| `正常` | 正常任务完成或正常模式切换 | 是，仅显式普通边 |
| `恢复` | 恢复动作完成并通过稳定窗口，交回稳定状态 | 否 |
| `复位` | 安全模式经故障清除、人工授权和当前形态确认后重新建立控制 | 否 |
| `异常` | 异常分流、安全接管或恢复失败分流 | 否 |
| `中断` | 用户取消或普通停止请求 | 否 |

这条区分直接决定了恢复动作在网页里的呈现方式：`QUAD_STAND_RECOVERY_PD` 有出边 `E093 → QUAD_STAND`，但它的 kind 是 `恢复`，不是 `正常`。如果只看“正常”筛选，就会误以为它没有出口。恢复动作的完成边不能标成“正常”，否则任务路径搜索会把安全恢复当成普通任务路径，掩盖安全授权和稳定窗口要求。

## 2. 总体组织

当前 7 个展示分组：

| 分组 | 主要内容 |
|---|---|
| 四足姿态 | `QUAD_STAND`、`QUAD_SIT`、`QUAD_LIE_DOWN` |
| 四足姿态过渡 | 六条有向 PD 姿态过渡 |
| 四足移动 | Rolling、Stepping、统一站定、楼梯、牵绳 |
| 形态变换 | `Q2B_TRANSITION`、`B2Q_TRANSITION` |
| 双足控制 | 平衡基座、牵手、CSV Overlay、运镜、全身 RL、示教、双足上肢回位 |
| 四足动作 | 四足动作库播放 |
| 异常恢复与安全 | 四足恢复、变身恢复、双足柔顺保持、全身异常退出、阻尼、Passive |

```mermaid
flowchart TB
  QUAD["四足域<br/>姿态 / 移动 / 姿态过渡 / 楼梯 / 牵绳 / 动作库"]
  Q2B["Q2B_TRANSITION"]
  BIPED["双足域<br/>平衡基座 / 牵手 / CSV / 运镜 / 全身 RL / 示教 / 上肢回位"]
  B2Q["B2Q_TRANSITION"]
  SAFE["DAMPING_SAFE / PASSIVE_OUTPUT<br/>形态无关安全状态"]

  QUAD -->|"Q2B 正常完成"| Q2B
  Q2B -->|"目标双轮支撑与平衡"| BIPED
  BIPED -->|"B2Q 正常完成"| B2Q
  B2Q -->|"目标四足支撑与站姿"| QUAD
  QUAD -.->|"安全接管"| SAFE
  BIPED -.->|"安全接管"| SAFE
```

## 3. 四足正常路由

### 3.1 稳定姿态与六条 PD 过渡

`QUAD_STAND`、`QUAD_SIT`、`QUAD_LIE_DOWN` 是三个稳定状态。六个方向分别定义，不能把某条过渡简单反向播放：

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

每条边在 Routes 中独立记录起点范围、目标姿态、轨迹资源、稳定窗口和失败分流。底层可以复用 PD 执行器，但不能因此把六条 Action 合并成一条无方向的边。

### 3.2 四足移动与统一停止

`QUAD_ROLLING` 和 `QUAD_STEPPING` 都支持轮腿协同和多地形；Rolling 不等于完全不踏步。两者的正常停止统一走 `Q_MOVING_TO_STAND_PD`，源 RL 保持必要控制完成减速、轮速收敛、步态收尾或落脚，再进入共同的 PD 站定末段。

```mermaid
flowchart LR
  ST["QUAD_STAND"]
  R["QUAD_ROLLING<br/>轮腿协同"]
  W["QUAD_STEPPING<br/>步态相位"]
  STOP["Q_MOVING_TO_STAND_PD<br/>统一停止"]
  STAIR["QUAD_STAIR_CLIMB"]
  LEASH["QUAD_LEASH_FOLLOW"]

  ST -->|"E001"| R
  ST -->|"E002"| W
  R <-->|"E006 / E007"| W
  R -->|"E003"| STOP
  W -->|"E004"| STOP
  STOP -->|"E005"| ST
  ST -->|"E020"| STAIR
  W -->|"E021"| STAIR
  STAIR -->|"E022"| W
  R -->|"E024"| LEASH
  W -->|"E026"| LEASH
  LEASH -->|"E025 / E027"| R
  LEASH -->|"E027"| W
```

停止过程中的“请求被接受”“调度进入过渡 Action”“控制权实际交接”“目标稳定完成”是不同状态；不能把调度进入 `Q_MOVING_TO_STAND_PD` 等同于第一拍就切断源 RL 输出。

### 3.3 四足动作库播放

`QUAD_ACTION_PLAYBACK` 只处理四足动作资源，入边为 `QUAD_STAND`/`QUAD_SIT`/`QUAD_LIE_DOWN`（E028-E030），出边按资源末态保留：

- `E031 → QUAD_STAND`（资源完成，末态匹配站立锚点）
- `E032 → QUAD_SIT`（资源完成，末态匹配坐下锚点）
- `E033 → QUAD_LIE_DOWN`（资源完成，末态匹配趴下锚点）

资源必须声明形态、控制范围、初末态和可中断性；四足动作库不经过 `UPPER_BODY_RETURN_HOME_PD`，也不进入任何双足状态。

```mermaid
flowchart LR
  ST["QUAD_STAND"]
  SI["QUAD_SIT"]
  LI["QUAD_LIE_DOWN"]
  AP["QUAD_ACTION_PLAYBACK<br/>仅四足资源"]

  ST -->|"E028"| AP
  SI -->|"E029"| AP
  LI -->|"E030"| AP
  AP -->|"E031 资源完成"| ST
  AP -->|"E032 资源完成"| SI
  AP -->|"E033 资源完成"| LI
```

## 4. 形态变换 Q2B / B2Q

`Q2B_TRANSITION` 和 `B2Q_TRANSITION` 是跨形态的唯一正常桥。变身中途失败不简单倒放原轨迹，而是按 phase 判断源侧回退或目标侧完成：

- `Q2B_TRANSITION` 正常完成 → `BIPED_RL_BALANCE_BASE`（E037）；
- Q2B 失败 → `Q2B_ABORT_TO_QUAD_STAND`（源侧回退）或 `Q2B_COMPLETE_TO_BIPED_BALANCE`（目标侧完成）；
- `B2Q_TRANSITION` 正常完成 → `QUAD_STAND`（E040）；
- B2Q 失败 → `B2Q_ABORT_TO_BIPED_BALANCE`（源侧回退）或 `B2Q_COMPLETE_TO_QUAD_STAND`（目标侧完成）。

这里的 `COMPLETE` 不是“正常完成”或“继续原变身策略”：它表示变身异常后，源侧回退不可行时，从实测状态重新规划、把目标形态受控完成。`ABORT` 一旦选定，失败直接进入 `DAMPING_SAFE`/`PASSIVE_OUTPUT`，不再二次切换到 `COMPLETE`。

```mermaid
flowchart TD
  QST["QUAD_STAND"]
  Q2B["Q2B_TRANSITION"]
  QA["Q2B_ABORT_TO_QUAD_STAND<br/>源侧回退"]
  QC["Q2B_COMPLETE_TO_BIPED_BALANCE<br/>目标侧完成"]
  BB["BIPED_RL_BALANCE_BASE"]
  BQ["B2Q_TRANSITION"]
  BA["B2Q_ABORT_TO_BIPED_BALANCE<br/>源侧回退"]
  BC["B2Q_COMPLETE_TO_QUAD_STAND<br/>目标侧完成"]

  QST -->|"E036"| Q2B
  Q2B -->|"E037 正常完成"| BB
  Q2B -->|"E041 ABORT"| QA
  Q2B -->|"E042 COMPLETE"| QC
  QA -->|"E047 恢复完成"| QST
  QC -->|"E048 恢复完成"| BB
  BB -->|"E038"| BQ
  BQ -->|"E040 正常完成"| QST
  BQ -->|"E043 ABORT"| BA
  BQ -->|"E044 COMPLETE"| BC
  BA -->|"E049 恢复完成"| BB
  BC -->|"E050 恢复完成"| QST
```

ABORT/COMPLETE 动作本身是真实的恢复/完成序列，不是变身的反向播放。实际 phase、支撑转移、机构可逆性和动态可控范围仍未冻结。

## 5. 双足正常路由

双足下肢/躯干由 `BIPED_RL_BALANCE_BASE` 持续平衡；`BIPED_HAND_GUIDED` 是默认交互 Bundle；CSV Overlay 只移交声明的上肢资源，并且只从 `BIPED_RL_BALANCE_BASE` 直接进入；WBC 运镜同样只从 BASE 直接进入，但上半身用 WBC 末端位姿而不是 CSV 逐帧回放；全身 RL 有准备、正常退出和异常退出三个独立 Action；示教仅限双足非承载上肢。

```mermaid
flowchart TD
  BASE["BIPED_RL_BALANCE_BASE"]
  HAND["BIPED_HAND_GUIDED"]
  CSV["BIPED_BALANCE_CSV_OVERLAY"]
  CAM["BIPED_CAMERA_MOVE"]
  PREP["BIPED_FULLBODY_PREPARE_PD"]
  FULL["BIPED_FULL_BODY_RL"]
  EXIT["BIPED_FULLBODY_TO_BALANCE"]
  HOME["UPPER_BODY_RETURN_HOME_PD<br/>仅双足"]
  HOLD["BIPED_UPPER_BODY_COMPLIANT_HOLD"]
  TEACH["TEACH_DRAG<br/>仅双足"]

  BASE -->|"E051"| HAND
  HAND -->|"E052"| BASE
  BASE -->|"E054"| HOME
  BASE -->|"E056"| CSV
  CSV -->|"E057"| HAND
  CSV -->|"E058 / E059"| HOME
  CSV -->|"E060 外力持续"| HOLD
  BASE -->|"E103"| CAM
  CAM -->|"E104"| BASE
  CAM -->|"E105 / E106"| HOME
  CAM -->|"E107 外力持续"| HOLD
  HOLD -->|"E061 外力解除"| HOME
  HOME -->|"E063"| HAND
  HOME -->|"E062 受阻"| HOLD
  BASE -->|"E067"| FULL
  BASE -->|"E068"| PREP
  HAND -->|"E069"| FULL
  HAND -->|"E070"| PREP
  PREP -->|"E071"| FULL
  FULL -->|"E073"| BASE
  FULL -->|"E074"| EXIT
  EXIT -->|"E075"| BASE
  BASE -->|"E083"| TEACH
  HAND -->|"E084"| TEACH
  TEACH -->|"E085 / E086"| HOME
  TEACH -->|"E087 外力仍在"| HOLD
  TEACH -->|"E091"| HAND
  TEACH -->|"E092"| BASE
```

关键边界：

- `BIPED_BALANCE_CSV_OVERLAY` 只从 `BIPED_RL_BALANCE_BASE` 直接进入（E056）；如果当前在 `BIPED_HAND_GUIDED`，先经 E052 退出交互回到 BASE，再进入 CSV，不在 HAND 上直接叠加 CSV。
- `BIPED_CAMERA_MOVE`（D6-06 运镜）同样只从 `BIPED_RL_BALANCE_BASE` 直接进入（E103），在 HAND 上不直接叠加；下半身复用同一平衡基座跟踪底盘速度指令，上半身 PD 跟踪上游解算的关节目标，与 CSV 的逐帧轨迹回放、示教的零力矩拖动是三种不同的上肢控制组织。
- 运镜正常结束：末态仍落在基座接管包络时直接回 BASE（E104）；末态不兼容时经 `UPPER_BODY_RETURN_HOME_PD` 回位（E105）。用户取消走 E106；外力阻挡/末端跟踪残差异常走 E107 到 `BIPED_UPPER_BODY_COMPLIANT_HOLD`，再由 E061 回位。运镜不自动跨形态，也不直接回四足。
- `UPPER_BODY_RETURN_HOME_PD` 只服务双足 CSV、运镜、示教、全身 RL 交还后的上肢回位；它不接管下肢平衡，也不进入四足状态。
- `BIPED_UPPER_BODY_COMPLIANT_HOLD` 只负责双足上肢柔顺让位，不把外力自动解释为牵手移动。
- 从 `BIPED_HAND_GUIDED` 进入 `TEACH_DRAG` 前必须停用外力→速度映射，避免拖动被误解释为牵手移动。
- `TEACH_DRAG` 正常完成可保留末态，但只允许回 `BIPED_HAND_GUIDED` 或 `BIPED_RL_BALANCE_BASE`。
- `BIPED_FULLBODY_TO_BALANCE`（历史 ID `BIPED_FULLBODY_TO_BALANCE_PD`）是全身平衡 RL 退出策略，不是 PD：按 `skill_id` 训练，观测/动作覆盖全身 q/dq、机身状态、轮速、接触/支撑和 phase，输出经限幅与安全检查，从实测状态初始化并进入平衡基座接管域。全身 RL 正常终态不兼容时使用该策略，不能用固定 PD 维持全身动态平衡。
- `BIPED_FULLBODY_PREPARE_PD` 只做技能初态姿态准备，不承担全身动态平衡；不能以 PD 准备轨迹代替平衡策略。

## 6. 异常恢复与安全出口

### 6.1 恢复动作的完成边

| 恢复动作 | 完成/恢复边 | 目标 | 说明 |
|---|---|---|---|
| `QUAD_STAND_RECOVERY_PD` | E093 `恢复` | `QUAD_STAND` | 稳定窗口通过后交回正常站立 |
| `QUAD_FALL_RECOVERY` | E094 `恢复` | `QUAD_STAND` | 起身后仍需站立稳定判据 |
| `QUAD_POSE_ABORT_TO_SUPPORT_PD` | E095/E096/E097 `恢复`（三选一） | `QUAD_STAND`/`QUAD_SIT`/`QUAD_LIE_DOWN` | 兜底默认回退该过渡的源锚点；重规划归源 transition |
| `Q2B_ABORT_TO_QUAD_STAND` | E047 `恢复` | `QUAD_STAND` | 源侧回退成功 |
| `Q2B_COMPLETE_TO_BIPED_BALANCE` | E048 `恢复` | `BIPED_RL_BALANCE_BASE` | 目标侧受控完成 |
| `B2Q_ABORT_TO_BIPED_BALANCE` | E049 `恢复` | `BIPED_RL_BALANCE_BASE` | 源侧回退成功 |
| `B2Q_COMPLETE_TO_QUAD_STAND` | E050 `恢复` | `QUAD_STAND` | 目标侧受控完成 |
| `BIPED_UPPER_BODY_COMPLIANT_HOLD` | E061 `恢复` | `UPPER_BODY_RETURN_HOME_PD` | 外力解除后回位 |
| `BIPED_FULLBODY_ABORT_TO_BALANCE` | E079 `恢复` | `BIPED_RL_BALANCE_BASE` | 全身异常退出 |
| `DAMPING_SAFE` | E099-E102 `复位` | 四足站立/坐下/趴下或双足基座 | 仅在故障清除、人工授权、当前形态匹配后 |
| `PASSIVE_OUTPUT` | 无普通后继 | — | 终端硬件安全状态 |

```mermaid
flowchart LR
  REC["QUAD_STAND_RECOVERY_PD"]
  FALL["QUAD_FALL_RECOVERY"]
  ABORT["QUAD_POSE_ABORT_TO_SUPPORT_PD"]
  ST["QUAD_STAND"]
  SI["QUAD_SIT"]
  LI["QUAD_LIE_DOWN"]
  DAMP["DAMPING_SAFE"]
  PASS["PASSIVE_OUTPUT"]

  REC -->|"E093 恢复"| ST
  REC -->|"E098 异常"| FALL
  FALL -->|"E094 恢复"| ST
  ABORT -->|"E095 恢复（源 ST）"| ST
  ABORT -->|"E096 恢复（源 SI）"| SI
  ABORT -->|"E097 恢复（源 LI）"| LI
  REC -.->|"REC-04 / REC-05"| DAMP
  REC -.->|"REC-05"| PASS
```

E095/E096/E097 是三个互斥的源锚点回退出口：只有当前过渡的源锚点为 ST/SI/LI 时才使用对应边，不是一次同时回到三个状态。具体 `source_action` 映射见 Routes 的 context。

### 6.2 为什么恢复动作没有“正常”出边

恢复动作的完成边被有意归类为 `恢复`，原因有三点：

1. **安全授权不同**：恢复动作由安全管理器授权或由异常分类触发，不是大脑正常任务调用；标成 `正常` 会掩盖这个前提。
2. **准入准出不同**：完成边要求恢复稳定窗口、支撑状态、执行器余量和当前形态匹配；普通任务“正常完成”不包含这些条件。
3. **路径搜索不同**：网页的任务路径搜索只使用 `正常` 显式边。如果恢复完成边改成 `正常`，拓扑搜索就会把“异常恢复后回站立”当成普通任务路径，可能误导评审。

`DAMPING_SAFE` 更特殊：它不自动恢复普通 Action，只有经过故障清除、人工授权、当前形态匹配和目标的实测入口检查后，才允许 `复位` 到四足或双足状态。`PASSIVE_OUTPUT` 是硬件终端状态，设计上不设置软件普通后继。

网页的改进方式是显示“出边类型：正常/中断/异常/恢复/复位”，并在存在恢复/复位边时提示保持相应筛选；不是把 `恢复` 改写成 `正常`。

### 6.3 四足姿态中止恢复不是简单回退

`QUAD_POSE_ABORT_TO_SUPPORT_PD` 是兜底回退，不是重规划主体。源 transition 在检测到轻微异常时自己判断并重规划继续；只有重规划不可行或异常升级时才进入本 Action。本 Action 按 `source_action + phase` 选择源侧回退 profile，从实测状态规划受限 PD/WBC 轨迹回到源锚点（ST→SI 回 ST；SI→ST 回 SI；ST→LI 回 ST；LI→ST 回 LI；SI→LI 回 SI；LI→SI 回 LI），不规划目标侧或第三锚点；没有可用源锚点时才转安全分支。具体 abort profile、源锚点映射和起点包络仍待验证。

## 7. Action 与内部切换机制的边界

以下内容不是 Action，不要求大脑逐个调用：

- Gated handoff：等待源退出和目标接管条件；
- Command/reference ramp：速度、关节参考或经验证增益平滑；
- Runner 初始化和状态捕获；
- `owns_mask` 原子移交和 Overlay 仲裁；
- 策略预加载、观测初始化、首拍输出检查；
- OutputGuard、安全覆盖和故障锁存。

Profile 描述小脑内部如何完成交接，不是可调用节点；具体增益、Ramp 数值、超时和关节映射仍需控制验证。

## 8. 需求参数沉淀

Actions 新增 `关键参数（需求清单 V0.83）` 列，已回填 37/37 个 Action。规则：

- 每个 Action 按 `关联需求` 列出对应需求编号和关键数值，例如 `D1-10：牵手启动3~5N、急拉保护>25N、跟随0.2~1.0m/s`；
- 数值来自原始需求清单 V0.83，不由本工具重新推导或冻结；
- “暂按/待冻结/待标定”保留原始不确定性，不得当作已验证参数；
- 需求没有量化阈值时明确写“无量化阈值”，避免被误认为漏填；
- I13 记录参数回填与冻结状态。

该列用于评审时快速定位数值来源；具体控制参数仍需按形态、动作和本体验证后冻结。

## 9. 当前数据快照

- 37 个 Action；
- 93 条显式边（无禁用边）；
- 100 条公共规则展开边；
- 合计 193 条候选边；
- 7 个 Profile、5 条公共恢复规则、10 个 Scenario、8 条 Dependency、14 个 OpenIssue；
- 结构检查 0 错误、5 提醒；
- 所有保留边为 `待评审`，没有 `已验证` 路由。

## 10. 待确认事项

1. `E032 → QUAD_SIT` 已恢复：资源末态可为坐姿；具体哪些动作资源允许坐姿结束，需资源清单确认。
2. `QUAD_ACTION_PLAYBACK` 的纯上肢动作取消当前由内部 PD 回到四足安全姿态描述，未单列中断边；是否需要显式中断边待确认。
3. `REC-01` 的 guard 仍保留“承载示教排除”；四足示教已删除，该条件当前不可达，是否调整待确认。
4. 四足是否还需要独立的通用上肢回位 Action；当前设计明确不经过双足 `UPPER_BODY_RETURN_HOME_PD`。
5. `Q2B_COMPLETE`/`B2Q_COMPLETE` 目标侧完成策略是否保留：当前保留为初始失败决策的可选分支；一旦选择 ABORT，失败直接进入安全分支。
6. `BIPED_FULLBODY_TO_BALANCE` 的全身平衡 RL 退出策略需要专用训练/验证资源；未验证前保持 P2。
7. 恢复起点包络、稳定窗口、负载档、超时、关节/力矩限制和支撑估计仍待本体/驱动/运控联合验证。
8. `BIPED_CAMERA_MOVE` 的跟踪误差/饱和阈值、目标流断流超时、目标流周期与运行周期对齐后的保持/插值方式、带云台载荷的平衡重辨识、样例 gains 与速度上限、FL/FR 关节映射与真机方向均未验证（样例数据来自另一台机器人）；经 `UPPER_BODY_RETURN_HOME_PD` 回位后当前只有 E063 回 `BIPED_HAND_GUIDED`，若运镜需要回 BASE 需确认是否新增 HOME→BASE 边（见 I14）。

## 11. 证据边界

本文是候选设计说明，不是机器人运行时配置，也不是物理可行性或安全验证报告。图中边可达不代表当前状态可执行；恢复动作的出口存在，不代表恢复轨迹和控制参数已经验证。所有新增或实质修改的设计保持 `待评审`，只有具备验收证据后才能升级状态。

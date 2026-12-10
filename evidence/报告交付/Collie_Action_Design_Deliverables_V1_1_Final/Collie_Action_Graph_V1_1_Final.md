# Collie Action Graph

> 版本：V1.1  
> 用途：展示 Collie 运控 Action 的分类、状态锚点、有向切换分支和过渡 Action。  
> 说明：图中的准入/准出只描述动作相关的物理状态；传感器在线、系统电量、充电状态、配件互锁等由上层/安全服务管理，不作为普通 Action 准入条件。

## 1. Action 划分原则

- 四轮足移动分为 `QUAD_ROLLING`（滑行）和 `QUAD_STEPPING`（踏步行走）。两者都要求具备多地形适应能力；两者的地形能力范围可以不同，但不能把多地形能力只放在某一个模式中。
- 双轮足做动作分为两种控制组织：
  - `BIPED_BALANCE_CSV_OVERLAY`：RL 平衡基座持续运行，上半身 CSV 只覆盖动作资源声明的关节。
  - `BIPED_FULL_BODY_RL`：全身 RL 技能控制声明的全身关节范围。
- 四轮足站立、坐下、趴下是三个稳定姿态状态。它们之间按方向定义不同的 PD 过渡 Action，不默认把所有姿态转换当成同一条通用 transition。
- `QUAD_STAIR_CLIMB` 保留为独立连续楼梯技能；它与多地形普通滑行/踏步能力不是同一层级。
- `SAFETY_OVERRIDE` 是异常分支，不是用户中断方式，也不参与普通 Action 路由选择。

## 2. 全局 Action Graph

```mermaid
flowchart LR
  subgraph QUAD_MOVE["四轮足移动（两种方式均需多地形适应）"]
    QROLL["QUAD_ROLLING<br/>滑行"]
    QSTEP["QUAD_STEPPING<br/>踏步行走"]
    QSTAIR["QUAD_STAIR_CLIMB<br/>连续楼梯技能"]
    QSTOP["Q_STEPPING_TO_STAND_PD<br/>步态收尾 + PD 站定"]
    QROLL -->|"速度进入踏步策略初态范围<br/>GATED + RAMPED"| QSTEP
    QSTEP -->|"步态相位边界、支撑稳定<br/>GATED + RAMPED"| QROLL
    QSTEP -->|"楼梯入口状态满足<br/>GATED + DEDICATED"| QSTAIR
    QSTAIR -->|"梯段结束、平地支撑稳定<br/>DEDICATED + GATED"| QSTEP
    QSTEP -->|"完成当前周期并落脚<br/>GATED"| QSTOP
  end

  subgraph QUAD_POSE["四轮足静态姿态与有向 PD 过渡"]
    QSTAND["QUAD_STAND<br/>站立"]
    QSIT["QUAD_SIT<br/>坐下"]
    QLIE["QUAD_LIE_DOWN<br/>趴下"]

    STS["Q_STAND_TO_SIT_PD"]
    STL["Q_STAND_TO_LIE_PD"]
    S2T["Q_SIT_TO_STAND_PD"]
    S2L["Q_SIT_TO_LIE_PD"]
    L2S["Q_LIE_TO_STAND_PD"]
    L2I["Q_LIE_TO_SIT_PD"]

    QSTAND -->|"POSE_TRAJECTORY"| STS --> QSIT
    QSIT -->|"POSE_TRAJECTORY"| S2T --> QSTAND
    QSTAND -->|"POSE_TRAJECTORY"| STL --> QLIE
    QLIE -->|"POSE_TRAJECTORY；直达路径需验证"| L2S --> QSTAND
    QSIT -->|"POSE_TRAJECTORY"| S2L --> QLIE
    QLIE -->|"POSE_TRAJECTORY"| L2I --> QSIT
    QSTOP -->|"站立姿态误差/稳定判据通过"| QSTAND
  end

  QSTAND -->|"RAMPED_HANDOFF"| QROLL
  QSTAND -->|"RAMPED_HANDOFF"| QSTEP
  QSTAND -->|"楼梯入口初态满足<br/>GATED + DEDICATED"| QSTAIR
  QROLL -->|"速度参考归零；实际速度/轮速达标<br/>GATED_HANDOFF"| QSTAND
  QROLL -.->|"仅当滑行策略不能可靠减速时"| QBRAKE["Q_ROLLING_TO_STAND_BRAKE<br/>可选制动过渡 Action"]
  QBRAKE -->|"速度/轮速达到站定范围"| QSTAND
  QSTAND -->|"GATED + DEDICATED"| Q2B["Q2B_TRANSITION<br/>四轮足→双轮足"]

  subgraph BIPED["双轮足"]
    BB["BIPED_RL_BALANCE_BASE<br/>RL 平衡基座<br/>零速=平衡保持"]
    CSV_PREP["BIPED_CSV_PREPARE_PD<br/>可选：上身首帧准备"]
    CSV["BIPED_BALANCE_CSV_OVERLAY<br/>RL 平衡 + 上半身 CSV"]
    CSV_RET["BIPED_CSV_RETURN_PD<br/>可选：上身回位"]
    FULL_PREP["BIPED_FULLBODY_PREPARE_PD<br/>可选：全身 RL 初态准备"]
    FULL["BIPED_FULL_BODY_RL<br/>全身 RL 动作"]
    FULL_RET["BIPED_FULLBODY_RETURN_PD<br/>可选：全身 RL 终态回收"]
    HAND["BIPED_HAND_GUIDED<br/>牵手随行 Bundle"]

    BB -->|"首帧已匹配：OVERLAY_HANDOFF"| CSV
    BB -->|"首帧不匹配：POSE_TRAJECTORY"| CSV_PREP --> CSV
    CSV -->|"末帧/handback pose 已匹配"| BB
    CSV -->|"需要回位或用户中断"| CSV_RET --> BB

    BB -->|"初态已匹配：DIRECT_HANDOFF"| FULL
    BB -->|"初态不匹配：POSE_TRAJECTORY"| FULL_PREP --> FULL
    FULL -->|"终态满足平衡接管范围"| BB
    FULL -->|"终态不匹配：POSE_TRAJECTORY"| FULL_RET --> BB

    BB -->|"牵引输入渐入"| HAND
    HAND -->|"松手/停止，牵引和速度归零"| BB
  end

  Q2B -->|"目标构型到位；机身姿态/角速度进入平衡接管范围"| BB
  BB -->|"零速平衡稳定；上层动作已退出<br/>GATED + DEDICATED"| B2Q["B2Q_TRANSITION<br/>双轮足→四轮足"]
  B2Q -->|"四足构型/支撑/站立姿态到位"| QSTAND

  QROLL -->|"底层步态不变，张力输入叠加"| LEASH["QUAD_LEASH_FOLLOW<br/>牵绳随行 Bundle"]
  QSTEP -->|"底层步态不变，张力输入叠加"| LEASH
  LEASH -->|"张力参考归零，回到底层 gait"| QROLL
  LEASH -->|"或回到底层 gait"| QSTEP

  QSTAND -->|"动作资源初态匹配"| QPLAY["QUAD_ACTION_PLAYBACK<br/>四轮足动作库"]
  QPLAY -->|"动作完成；必要时 PD 回位"| QSTAND

  QSTAND -->|"稳定姿态下进入"| TEACH["TEACH_DRAG<br/>零力矩示教"]
  TEACH -->|"用户结束；恢复控制参数并回姿态锚点"| QSTAND

  ABN["ABNORMAL_BRANCH / SAFETY_OVERRIDE<br/>独立安全异常分支"]
  QROLL -.->|"运行异常"| ABN
  QSTEP -.->|"运行异常"| ABN
  QSTAIR -.->|"运行异常"| ABN
  Q2B -.->|"变形异常"| ABN
  BB -.->|"运行异常"| ABN
  CSV -.->|"运行异常"| ABN
  FULL -.->|"运行异常"| ABN
  B2Q -.->|"变形异常"| ABN
```

## 3. 四轮足姿态：必须保留有向分支

```mermaid
flowchart LR
  ST["QUAD_STAND<br/>站立"]
  SI["QUAD_SIT<br/>坐下"]
  LI["QUAD_LIE_DOWN<br/>趴下"]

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

每条箭头对应一条独立的有向 PD 过渡 Action。底层可以复用同一个 PD 轨迹执行器，但不能默认反向播放同一条轨迹，也不能只用“从当前姿态插值到目标姿态”代替动作设计。

- `QUAD_LIE_DOWN → QUAD_STAND`：直达 PD 轨迹需要单独验证；如果不可达，采用 `QUAD_LIE_DOWN → QUAD_SIT → QUAD_STAND`。
- `QUAD_STAND → QUAD_LIE_DOWN`：直达轨迹需要单独验证；如果不可达，采用 `QUAD_STAND → QUAD_SIT → QUAD_LIE_DOWN`。
- 每条过渡 Action 都需要自己的起始姿态范围、轨迹、目标姿态误差和稳定保持判据。

## 4. 四轮足移动：滑行与踏步的切换

```mermaid
flowchart LR
  ST["QUAD_STAND"]
  R["QUAD_ROLLING<br/>滑行"]
  W["QUAD_STEPPING<br/>踏步行走"]
  S["QUAD_STAIR_CLIMB<br/>连续楼梯"]
  SET["Q_STEPPING_TO_STAND_PD<br/>步态收尾 + PD 站定"]

  ST -->|"速度参考渐入"| R
  ST -->|"步态相位启动/参考渐入"| W
  R -->|"实际速度进入踏步初态范围"| W
  W -->|"完成当前步态周期并进入允许相位"| R
  R -->|"速度参考归零；实际机身速度和轮速达标"| ST
  W -->|"完成当前周期、落脚稳定"| SET --> ST
  W -->|"楼梯入口状态满足"| S
  S -->|"到达梯段顶部/底部，平地支撑稳定"| W
```

### 两种移动方式的共同要求

`QUAD_ROLLING` 和 `QUAD_STEPPING` 都必须具备多地形适应能力。地形适应不是单独的 Action，也不是只给踏步策略增加的可选档位。

需要分别定义两种策略的地形能力边界，例如可通过的地面类型、起伏、坡度、障碍高度和速度范围。两种策略可以有不同的能力范围，但需要由运控团队明确验证，不能默认滑行只适合平地、踏步才负责多地形。

### 关键切换判据

| 路由 | 源动作退出要求 | 目标动作准入要求 | 推荐方式 |
|---|---|---|---|
| 滑行 → 站立 | 速度参考归零；实际机身速度和轮速低于站定阈值，并稳定保持一段时间。 | 站立姿态接管范围可达。 | `GATED_HANDOFF` |
| 踏步 → 站立 | 当前步态到允许退出相位；完成落脚，足端进入可支撑状态。 | 站立 PD 轨迹的初始状态范围满足。 | `GATED_HANDOFF + Q_STEPPING_TO_STAND_PD` |
| 滑行 → 踏步 | 实际速度降到踏步策略初始范围；机身姿态和轮速满足接管范围。 | 踏步策略可从指定步态相位启动。 | `GATED_HANDOFF + RAMPED_HANDOFF` |
| 踏步 → 滑行 | 当前步态周期完成；到达允许退出相位；足端支撑稳定。 | 机身速度和轮速进入滑行策略初始范围。 | `GATED_HANDOFF + RAMPED_HANDOFF` |
| 踏步 → 楼梯 | 到达楼梯入口；速度、姿态和首阶接触状态符合楼梯策略初态。 | 楼梯策略能够从首阶接触状态接管。 | `GATED_HANDOFF + DEDICATED_TRANSITION` |
| 楼梯 → 踏步 | 梯段结束；平地接触和机身姿态稳定。 | 普通踏步策略能够从当前落脚状态接管。 | `DEDICATED_TRANSITION + GATED_HANDOFF` |

滑行停止优先由 `QUAD_ROLLING` 自身把速度参考平滑降到零。只有当真机验证发现滑行策略无法可靠完成减速/站定时，才增加独立的 `Q_ROLLING_TO_STAND_BRAKE` 过渡 Action。

## 5. 双轮足动作：两种控制组织方式

```mermaid
flowchart TB
  BASE["BIPED_RL_BALANCE_BASE<br/>RL 平衡基座<br/>零速度命令时持续平衡"]

  subgraph CSV_MODE["方式 A：RL 平衡基座 + 上半身 CSV"]
    CP["可选：CSV 首帧准备 PD"]
    CSV["BIPED_BALANCE_CSV_OVERLAY<br/>下身 RL 持续平衡<br/>上身 CSV 控制声明关节"]
    CR["可选：CSV 回位 PD"]
    CP --> CSV --> CR
  end

  subgraph FULL_MODE["方式 B：全身动作 RL"]
    FP["可选：全身 RL 初态准备 PD"]
    FULL["BIPED_FULL_BODY_RL<br/>全身 RL 策略控制"]
    FR["可选：全身 RL 终态回收 PD"]
    FP --> FULL --> FR
  end

  BASE -->|"上身首帧匹配可直接进入"| CSV
  BASE -->|"初态不匹配时先准备"| CP
  CSV -->|"末态与基座 handback pose 对齐"| BASE
  CR --> BASE

  BASE -->|"全身技能初态匹配可直接进入"| FULL
  BASE -->|"初态不匹配时先准备"| FP
  FULL -->|"终态满足平衡基座接管范围"| BASE
  FR --> BASE
```

### 方式 A：RL 平衡基座 + 上半身 CSV 覆写

- RL 平衡基座持续运行，不因上半身动作播放而退出。
- CSV 只控制动作资源声明的上半身关节；RL 对这些关节的输出必须明确屏蔽或保持，不能双写。
- CSV 首帧与当前上身姿态匹配时可以直接进入；不匹配时先执行 `BIPED_CSV_PREPARE_PD`。
- 正常结束或用户中断时，如果需要回位，执行 `BIPED_CSV_RETURN_PD`；上身参考与 RL 侧接管参考对齐后再归还控制权。
- 用户可以中断纯上身 CSV 动作；中断不停止下身 RL 平衡基座。

### 方式 B：全身动作 RL

- 全身 RL 技能在其声明的控制范围内独占控制权，与 RL 平衡基座不同时写相同关节。
- 每个技能必须声明自己的初始状态范围和终止状态范围。
- 当前状态满足技能初态时可以直接交接；否则使用 `BIPED_FULLBODY_PREPARE_PD`。
- 技能终态满足平衡基座接管范围时可以直接交接；否则使用 `BIPED_FULLBODY_RETURN_PD`。
- 涉及腿部/支撑的全身动作默认不支持普通用户中断。

## 6. 用户中断规则

用户中断只描述用户是否可以打断当前 Action。安全接管、跌倒、反馈异常和输出异常属于独立异常分支，不写入用户中断处理。

| Action 类型 | 用户是否可中断 | 说明 |
|---|---|---|
| 四轮足滑行 | 否；接受停止请求作为正常退出 | 先减速，达到速度退出范围后再切换，不瞬时切断腿部控制。 |
| 四轮足踏步 | 否；接受停止请求作为正常退出 | 完成当前步态周期并落脚，再进入站立过渡。 |
| 连续楼梯 | 仅允许受控停驻/让行 | 到稳定踏步后暂停，不能在任意摆动相瞬时打断。 |
| 四轮足站/坐/趴 PD 过渡 | 否 | 作为完整姿态过渡动作执行。 |
| Q2B / B2Q | 否 | 普通用户请求不打断形态过渡。 |
| 双轮足 RL 平衡基座 | 否（停止移动后继续平衡） | 停止速度命令不等于关闭平衡策略。 |
| 双轮足 RL + CSV | 是，仅上身 CSV | 停止 CSV 推进并回到资源声明的 handback pose；RL 平衡持续运行。 |
| 双轮足全身 RL | 否 | 涉及腿部/支撑的全身动作不支持普通用户中断。 |
| 牵手/牵绳 | 是，受控退出 | 牵引输入和速度参考渐变到零，回到对应底座动作。 |
| 四轮足动作库 | 按资源声明 | 纯上身可中断；涉及支撑腿的动作不可中断。 |
| 零力矩示教 | 是 | 停止录制，恢复控制参数，再回姿态锚点。 |

## 7. 准入/准出与上层职责边界

### 写入 Action 准入/准出的内容

- 实际机身速度、角速度、轮速。
- 姿态角、姿态变化率和目标姿态误差。
- 步态相位、足端支撑状态和落脚位置。
- 当前关节位置/速度是否落在目标动作的初始范围。
- 当前动作是否到达声明的末态或 handback pose。
- 目标策略可接管的姿态/速度范围。

### 不写入 Action 准入/准出的内容

- IMU、相机或关节传感器是否在线。
- 系统电量、充电状态、通信链路是否可用。
- 配件是否在位、周围空间是否满足变形要求。
- 上层任务是否授权、语音/APP 是否完成二次确认。

这些条件由上层状态管理、任务仲裁或独立安全服务判断。运控 Action 只消费已经形成的动作状态和物理状态判据。

**特别说明：** Q2B 完成后，可以用机身 roll/pitch、角速度和关键关节状态判断是否达到双轮平衡策略的接管范围；但 IMU 数据是否在线/有效，不属于该 Action 的动作准入条件。

## 8. 异常分支（与用户中断分开）

```mermaid
flowchart LR
  RUN["任意运行 Action"] -->|"安全监测发现异常"| ABN["ABNORMAL_BRANCH"]
  ABN --> DEC{"当前状态是否可控"}
  DEC -->|"可控"| SAFE["执行对应受控停止/阻尼/回退"]
  DEC -->|"不可控"| HW["升级驱动或硬件安全保护"]
  SAFE --> LATCH["记录原因并等待复位条件"]
  HW --> LATCH
```

异常处置可以按全局、形态、Action 和过渡阶段选择不同安全参数。它不属于普通 Action 切换，也不表示用户可以打断该 Action。

## 9. 不单独建立 Runner 的输入与能力

- 地形识别、可通行性评分和导航任务属于上层输入；`QUAD_ROLLING` 与 `QUAD_STEPPING` 自身都要具备多地形适应能力。
- 双轮足站立是 `BIPED_RL_BALANCE_BASE` 在零速度命令下的平衡保持状态，不另建静态站立 Runner。
- 视觉动作模仿提供动作参考，最终映射到上半身 CSV Overlay 或全身 RL 技能；它本身不预设一套独立关节控制 Runner。
- 音乐 BPM/节拍只提供动作时序，实际动作由 CSV Overlay 或全身 RL 技能执行。
- 滑行停止优先由滑行策略自身减速；只有验证发现无法可靠站定时，才增加独立制动过渡 Action。

## 10. 可编辑源文件说明

本文件中的所有动作图均为 Mermaid 源码，可直接在 Markdown Preview Enhanced 中预览和修改。详细 Action 表、路由边表、过渡动作模板和待确认事项见配套文件：

- `Collie_Action_Inventory_and_Routing_V1_1.xlsx`
- `Collie_Action_Switching_Design_V1_1.md`

需求编号只保留在 Excel 的“关联需求”列；推荐切换方式不混入需求编号。

# Collie Action 切换设计说明

> 版本：V1.1  
> 性质：运控领域设计输入，不替代软件团队的软件架构设计。  
> 配套文件：`Collie_Action_Inventory_and_Routing_V1_1.xlsx`、`Collie_Action_Graph_V1_1.md`。

## 1. 本次 Action 组织原则

### 四轮足移动拆分

四轮足移动分为两个独立 Action：

- `QUAD_ROLLING`：四轮足滑行，轮端驱动为主要运动输出，腿部关节负责姿态和轮腿协调。
- `QUAD_STEPPING`：四轮足踏步行走，四肢关节和轮端协同，显式处理步态相位与足端落点。

两者都要求具备多地形适应能力。多地形不是某一个 Action 的专属配置，也不单独建 `terrain_adaptive` Action。两种移动方式的地形能力边界可以不同，但需要分别定义地形类型、坡度、起伏、障碍高度和速度范围。

连续楼梯 `QUAD_STAIR_CLIMB` 仍作为独立技能，因为连续楼梯的梯级接触、停驻/让行/续爬和梯段结束判据不同于普通单点地形通过。

### 双轮足动作拆分

双轮足做动作采用两种控制组织方式：

1. `BIPED_BALANCE_CSV_OVERLAY`：RL 平衡基座持续运行，上半身 CSV 只覆盖动作资源声明的关节。CSV 结束或用户中断时，按资源定义保持末帧或回到 handback pose，再归还上身控制权。
2. `BIPED_FULL_BODY_RL`：全身 RL 技能控制声明的全身关节范围，与平衡基座互斥。每个技能必须声明初态和终态范围；必要时配置 PD 准备/回收动作。

这两种方式不能合并成一个泛化的 `MOTION_PLAYBACK`。上身 CSV 是 Overlay；全身 RL 是独立全身技能。

## 2. 四轮足静态姿态与分支

四轮足保留三个稳定姿态状态：

- `QUAD_STAND`
- `QUAD_SIT`
- `QUAD_LIE_DOWN`

它们之间按方向定义独立的逻辑过渡 Action：

| 起点 | 过渡 Action | 终点 |
|---|---|---|
| QUAD_STAND | `Q_STAND_TO_SIT_PD` | QUAD_SIT |
| QUAD_SIT | `Q_SIT_TO_STAND_PD` | QUAD_STAND |
| QUAD_STAND | `Q_STAND_TO_LIE_PD` | QUAD_LIE_DOWN |
| QUAD_LIE_DOWN | `Q_LIE_TO_STAND_PD` | QUAD_STAND |
| QUAD_SIT | `Q_SIT_TO_LIE_PD` | QUAD_LIE_DOWN |
| QUAD_LIE_DOWN | `Q_LIE_TO_SIT_PD` | QUAD_SIT |

这些逻辑 Action 可以复用同一个 PD 轨迹执行器，但每条有向路径需要独立的起始姿态范围、轨迹、目标姿态和稳定判据。不能默认反向播放同一轨迹。

`QUAD_LIE_DOWN → QUAD_STAND` 和 `QUAD_STAND → QUAD_LIE_DOWN` 是否支持直达，需要分别验证。若直达路径不可达，则使用两段路径：

- 趴下 → 坐下 → 站立
- 站立 → 坐下 → 趴下

踏步行走退出到静态站立也不是简单切换：需要先完成当前步态周期、落脚并进入允许退出相位，再由 `Q_STEPPING_TO_STAND_PD` 执行站定。

## 3. 四轮足滑行与踏步的路由判据

| 路由 | 源动作退出判据 | 目标动作准入判据 | 推荐切换方式 |
|---|---|---|---|
| QUAD_STAND → QUAD_ROLLING | 站姿保持稳定。 | 机身姿态、轮速进入滑行策略初态范围。 | RAMPED_HANDOFF |
| QUAD_STAND → QUAD_STEPPING | 站姿保持稳定。 | 机身/关节状态进入踏步策略初态，步态从指定相位启动。 | RAMPED_HANDOFF |
| QUAD_ROLLING → QUAD_STAND | 速度参考归零；实际机身速度和轮速低于站定阈值并保持稳定。 | 站立姿态接管范围可达。 | GATED_HANDOFF |
| QUAD_STEPPING → QUAD_STAND | 当前步态周期完成；到达允许退出相位；足端进入支撑状态。 | 站立 PD 过渡轨迹可从当前落脚状态启动。 | GATED_HANDOFF + Q_STEPPING_TO_STAND_PD |
| QUAD_ROLLING → QUAD_STEPPING | 实际速度进入踏步策略初始范围。 | 踏步策略能够从指定相位接管。 | GATED_HANDOFF + RAMPED_HANDOFF |
| QUAD_STEPPING → QUAD_ROLLING | 当前步态周期完成；到达允许退出相位；足端支撑稳定。 | 实际速度进入滑行策略初始范围。 | GATED_HANDOFF + RAMPED_HANDOFF |
| QUAD_STAND → QUAD_STAIR_CLIMB | 到达楼梯入口，机身速度、姿态和首阶接触状态进入楼梯策略初态。 | 楼梯策略可从首阶接触状态接管。 | GATED_HANDOFF + DEDICATED_TRANSITION |
| QUAD_STEPPING → QUAD_STAIR_CLIMB | 到达楼梯入口，速度/姿态/首阶接触状态进入楼梯策略初态。 | 楼梯策略可从首阶接触状态接管。 | GATED_HANDOFF + DEDICATED_TRANSITION |
| QUAD_STAIR_CLIMB → QUAD_STEPPING | 到达梯段顶部/底部，平地支撑稳定。 | 普通踏步策略可从当前落脚状态接管。 | DEDICATED_TRANSITION + GATED_HANDOFF |

滑行停止优先由 `QUAD_ROLLING` 自身将速度参考平滑降为零。只有当仿真和真机验证发现滑行策略不能可靠减速/站定时，才增加独立的 `Q_ROLLING_TO_STAND_BRAKE` 过渡 Action。

## 4. 双轮足两种动作的准入/退出

### 4.1 RL 平衡基座 + 上半身 CSV

准入：
- `BIPED_RL_BALANCE_BASE` 已稳定。
- 上身当前姿态位于 CSV 第一帧允许范围；否则先执行 `BIPED_CSV_PREPARE_PD`。
- CSV 的关节映射、作用关节和末帧行为由动作资源声明。
- RL 与 CSV 的关节控制范围不冲突；CSV 控制的关节不能同时接受 RL 输出。

退出：
- CSV 到达末帧。
- 若资源声明末帧保持，必须明确保持对象和后继接管方式。
- 若资源要求回位，执行 `BIPED_CSV_RETURN_PD`。
- 上身参考与 RL 侧接管参考对齐后，才归还上身控制权。
- 用户可以中断纯上身 CSV 动作；中断后停止 CSV 时间推进并回到 handback pose，下身 RL 平衡继续运行。

首版建议仅在双轮足零速平衡保持时开放；是否允许边走边做，应按每条 CSV 的幅度、速度和重心影响逐项验证。

### 4.2 全身 RL 动作

准入：
- 从 `BIPED_RL_BALANCE_BASE` 或该技能指定的起始动作进入。
- 当前姿态和速度处于该技能训练/验证过的初始状态范围。
- 若初态不匹配，使用 `BIPED_FULLBODY_PREPARE_PD`；若没有验证过的准备轨迹，则拒绝启动。

退出：
- 技能到达资源声明的终止状态。
- 若终态已进入平衡基座的接管范围，可直接交接。
- 若终态不匹配，执行 `BIPED_FULLBODY_RETURN_PD`。
- 涉及腿部/支撑的全身动作默认不可普通用户中断。

## 5. Action 准入/准出的职责边界

Action 条件只描述动作本身需要的物理状态和动作状态，例如：

- 机身线速度、角速度和轮速；
- 机身姿态、角速度和目标姿态误差；
- 步态相位、足端支撑和落脚位置；
- 关节位置/速度是否进入目标策略初始范围；
- 当前动作是否达到末态或 handback pose；
- 目标策略可以接管的姿态和速度范围。

以下不写入 Action 准入/准出：

- IMU、相机或关节传感器是否在线；
- 电量、充电状态和通信链路；
- 配件是否在位、周围空间是否满足变形要求；
- 上层任务是否授权、语音/APP 是否完成二次确认。

这些由上层状态管理、任务仲裁或独立安全服务判断。

Q2B 完成后，可以使用机身 roll/pitch、角速度和关键关节状态判断是否达到双轮平衡策略接管范围；但 IMU 数据是否在线/有效不属于该 Action 的准入条件。

## 6. 用户中断与异常分支分离

用户中断只表示用户是否可以中断普通 Action：

- 四轮足滑行/踏步：不支持瞬时中断；停止请求作为正常退出，分别走减速或步态收尾。
- 连续楼梯：仅支持在稳定踏步处受控停驻/让行。
- 四轮足姿态 PD 过渡、Q2B/B2Q：不支持普通用户中断。
- 双轮足 RL + CSV：纯上身 CSV 可以中断；下身 RL 平衡持续运行。
- 双轮足全身 RL：涉及腿部/支撑，默认不支持普通用户中断。
- 牵手/牵绳：允许松手/松绳或停止请求，按受控退出处理。
- 四轮足动作库：按动作资源控制范围声明；纯上身动作可中断，涉及支撑腿的动作不可中断。
- 零力矩示教：允许用户结束。

跌倒、拎起、反馈超时、输出异常、变形失败等属于独立异常分支，由安全链路处理，不属于用户中断。

## 7. 切换方式

| 方式 | 定义 | 典型用途 | 限制 |
|---|---|---|---|
| DIRECT_HANDOFF | 源退出后，目标从当前实测状态接管。 | 初末态兼容的同形态策略交接。 | 不保证目标已经稳定。 |
| GATED_HANDOFF | 等速度、步态相位、支撑或姿态条件满足后再交接。 | 滑行→站立、踏步→站立、滑行↔踏步、变形前站定。 | 等待必须有超时和明确结果。 |
| RAMPED_HANDOFF | 对兼容的速度参考、增益、动作权重或同语义参考做统一渐变。 | 站立→移动、牵引输入接入/退出。 | 不混合不同 RL 策略的原始输出；跨形态禁止。 |
| POSE_TRAJECTORY | 使用 PD/WBC 轨迹从当前姿态到目标姿态。 | 六条四足姿态分支、CSV 首帧准备/回位、全身 RL 初末态准备/回收。 | 每条有向路径需要独立轨迹和判据。 |
| DEDICATED_TRANSITION | 使用独立过渡 Action 改变形态或接触关系。 | Q2B、B2Q、连续楼梯。 | 不允许源/目标策略同时写相同关节。 |
| OVERLAY_HANDOFF | 底座继续运行，另一个 Action 接管明确的关节子集。 | RL 平衡基座 + 上半身 CSV、牵手/牵绳输入叠加。 | 每个关节同一时刻只能有一个有效控制源。 |

安全接管不列为普通切换方式，而作为独立 `ABNORMAL_BRANCH`。

## 8. 需要软件架构支持的配置字段

每条 Action：
- `action_id`
- `form`
- `action_type`
- `control_scope / owns_mask`
- `entry_state_range`
- `exit_state_range`
- `user_interruptible`
- `completion_event`
- `failure_route`

每条有向路由：
- `from_action`
- `to_action`
- `transition_type`
- `source_exit_condition`
- `target_entry_condition`
- `transition_action`（可为空或引用明确的中间 Action）
- `timeout`
- `fallback_route`

每个 PD/CSV/RL 动作资源：
- 适用形态；
- 初始状态范围；
- 终止状态范围；
- 控制关节范围；
- 轨迹/策略资源标识；
- 末帧保持或回位语义；
- 用户可中断性。

## 9. 待冻结事项

详细问题见 Excel 的“待确认事项”工作表。优先需要冻结：

1. 滑行与踏步各自的多地形能力边界。
2. 滑行↔踏步是否允许非零速度交接。
3. 滑行策略是否能自行完成减速站定。
4. 趴下↔站立是否存在可验证的直达 PD 轨迹。
5. 踏步→站立的允许退出相位和站定轨迹。
6. Q2B 末态到双轮平衡基座的姿态/角速度接管范围。
7. 每条 CSV 的首帧、末帧、handback pose 和可中断性。
8. 每个全身 RL 技能的初始状态和终止状态范围。
9. 楼梯稳定踏步暂停和续爬条件。

## 10. 需求依据

主要依据 `Collie需求清单_D0-D19_V0.83.csv` 中的形态变换、姿态切换、地形通过性、连续楼梯、牵手/牵绳、动作库、分级打断和安全需求。需求编号只用于追溯，不混入推荐切换方式字段。

T1 Pro 资料只用于参考“按动作配置退出判据”“显式过渡动作”“上身 CSV 与下身平衡分离”等组织方式，不复制其数值、动作 ID、关节映射或具体控制参数。

# Collie Action 切换设计说明

> 版本：V1.0（需求提取与架构建议稿）  
> 需求基线：`Collie需求清单_D0-D19_V0.83.csv`，共 151 条需求。  
> 配套交付：`Collie_Action_Inventory_and_Routing.xlsx`、`Collie_Action_Graph.mmd`。

## 0. 核心结论

建议采用 **5 类普通切换 + 1 条安全旁路**。所有普通切换共用同一套 `Plan → Prepare → Handoff → Stabilize` 生命周期；切换差异由边上的 `TransitionSpec` 描述，不为每个 Action 单独写切换函数。

当前清单提取出 16 个 Action/控制模式条目，其中包含复合 ActionBundle 和 Overlay。它们不等于 16 个独立 ONNX 权重。牵手、牵绳复用形态 locomotion 基座；动作库复用一个播放框架；导航、跟随、避障和运镜作为上游任务/速度源。

## 1. 先划清 Action、任务和配置档

### 1.1 独立 Action

只有在有独立关节输出、独立生命周期、不同物理接触/控制语义，或需要独立失败回退时，才单独建 Action。

主 Action/控制模式：

- `QUAD_STAND`、`QUAD_SIT`、`QUAD_LIE_DOWN`
- `QUAD_LOCOMOTION`
- `QUAD_STAIR_CLIMB`
- `Q2B_TRANSITION`、`B2Q_TRANSITION`
- `BIPED_LOCOMOTION`
- `BIPED_HAND_GUIDED`、`QUAD_LEASH_FOLLOW`
- `MOTION_PLAYBACK`
- `TEACH_DRAG`、`VISUAL_MIMIC`
- `SAFETY_OVERRIDE`

Overlay：

- `BIPED_UPPER_COMPLIANCE`
- `BIPED_FRONTLIMB_COMPLIANCE`

### 1.2 不单独建 Action 的能力

| 能力 | 归属 | 原因 |
|---|---|---|
| 导航到点、跟随、运镜 | 上层 Task → locomotion | 输出路径/速度参考，不直接定义关节控制器 |
| 避障、近人限速、悬崖检测 | Guard / Safety | 是约束或安全触发器，不是新的运动策略 |
| 普通、越野、载荷、静音、高速 | locomotion 配置档 | 不因参数不同就复制 Runner |
| 挥手、握手、比心、撒娇、节拍舞蹈 | `MOTION_PLAYBACK` 资源 | 不为每支舞/每个手势创建 Runner |
| 四轮足 STOP | 退出门控 | 速度归零、稳定后交接，不单独创建 `QuadStop` |
| 双轮足站立 | `BIPED_LOCOMOTION.balance_hold` | `cmd_vel=0` 时仍运行平衡闭环，不另建重复的 BipedStand Runner |
| 语音、APP、遥控 | Action Router / 命令源 | 决定请求什么，不直接定义电机输出 |
| 跌倒后自主起身 | V0.83 未确认 | D11-03 备注列为遗留项，不纳入已确认 P0 Action |

## 2. 切换模式分类

### M1. `DIRECT_HANDOFF`：直接原子交接

**适用条件：** 源/目标处于同一形态，关节顺序、单位、动作语义和输出范围兼容；源 Action 已满足退出条件。

**执行过程：**

1. 目标策略已加载，目标首拍所需输入已准备。
2. 冻结源策略输出。
3. 原子切换唯一 writer 和 `epoch`。
4. 目标策略首拍有效后开始输出。

**典型用途：** 同一接口契约下的策略换版；牵绳输入模式开关可在命令/适配层完成。

**能保证什么：** 保证控制权交接原子、不会双写。

**不能保证什么：** 不自动保证姿态、速度或力矩连续。若目标首拍可能跳变，仍需加 `RAMPED_HANDOFF`。

**限制：** 跨形态、支撑不稳、源策略尚未准备退出时禁止。

### M2. `GATED_HANDOFF`：门控后交接

**适用条件：** 需要先等物理条件满足，例如速度归零、轮/足接触稳定、滑移下降、手臂回位、楼梯落脚或安全互锁解除。

**执行过程：**

1. 进入 `WAIT_EXIT`。
2. 当前 Action 的 `can_exit()` 返回三态之一：`ready`、`wait`、`refuse`。
3. `wait` 时持续检查物理条件；`ready` 后才允许交接。
4. 超时则拒绝或执行已声明的回退，不允许无限等待。

**典型用途：** 四轮足行走→变形、行走→姿态、双轮足→B2Q、楼梯策略→普通平地行走。

**限制：** 门控等待不是一个新的 Runner，也不是一个新的模型。不要为了每条边复制一个“停止策略”。

### M3. `RAMPED_HANDOFF`：通用参数渐变

**适用条件：** 源/目标形态相同，关节顺序、单位和控制语义一致，且双方均可稳定运行。

**统一实现：** 全系统只保留一个通用插值函数，建议默认 `smoothstep`，并允许在配置中选择 `linear / smoothstep / cubic`。

令：

\[
s=\operatorname{clamp}\left(\frac{t-t_0}{T},0,1\right)
\]

\[
\alpha(s)=3s^2-2s^3
\]

\[
x(t)=(1-\alpha)x_0+\alpha x_1
\]

其中 \(x\) 是 TransitionSpec 明确允许渐变的字段。可支持：

- `kp`、`kd`、`action_scale`
- 最大速度、最大加速度、速度命令权重
- Overlay `alpha`
- 同一关节语义下的姿态参考 `q_ref`

**典型用途：** 站立→行走的增益/命令渐入；静音档切换；上肢动作 Overlay 淡入淡出；牵手/牵绳输入权重变化。

**关键限制：**

- 只有同形态、同关节顺序、同单位、同动作语义的量才能插值。
- 不同 RL 策略的输出不能默认做线性混合。
- Q2B/B2Q 禁止使用跨形态 `output_blend`。

### M4. `POSE_TRAJECTORY`：通用姿态锚点轨迹

**适用条件：** 同一形态内，从当前测量姿态到目标姿态存在安全可达轨迹。

**执行过程：**

1. 读取当前 `q/dq`。
2. 根据目标姿态锚点生成有限速度/加速度的 `q_ref(t)`。
3. 由 PD/WBC 跟踪。
4. 检查位置误差、速度、姿态和稳定窗。
5. 达标后释放到目标 Action。

**典型用途：** 四轮足站/坐/趴；上肢动作中断后回默认位；进入安全站姿。

**限制：** 不适合跨形态、腾空、未知接触或强动态技能。轨迹必须有软限位、速度/加速度限制和超时。

### M5. `DEDICATED_TRANSITION`：独立过渡策略

**适用条件：** 形态、接触拓扑、控制语义或策略吸引域明显变化，通用参数插值无法表达。

**执行过程：**

1. 先由 `GATED_HANDOFF` 确认源形态已进入可变形状态。
2. 由独立 Q2B/B2Q Runner 执行相位/参考姿态控制。
3. 专用守卫监测姿态、重力方向、接触和执行器状态。
4. 到达目标姿态锚点后，目标策略重建观测历史并以安全命令进入。
5. 目标侧通过稳定窗后才发布 `switch_ready=true`。

**典型用途：** Q2B、B2Q。

**限制：** 过渡期间不得让源、目标和过渡 Runner 同时写同一关节。跨形态不能靠插值两个 RL 输出代替。

### M6. `SAFE_OVERRIDE`：安全旁路接管

**适用条件：** 软急停、拎起、跌倒、悬崖、反馈过期、命令超时、变形失败、输出越界等。

**执行过程：**

1. 安全模块撤销普通控制 lease。
2. 安全控制器取得唯一输出权。
3. 根据事件选择受控停车或高阻尼保持。
4. 锁存故障原因；不等待普通策略推理，也不做模型插值。
5. 只有原因解除、自检通过并经显式确认后，才允许回到当前形态的稳定基态。

**限制：** 不自动恢复上一个 Action，不恢复旧速度命令，不允许普通 Action 抢占安全控制。

## 3. 统一状态机

```mermaid
stateDiagram-v2
  [*] --> REQUESTED
  REQUESTED --> PLANNED: 查图并生成完整 plan[]
  PLANNED --> ADMITTED: 守卫/资源/所有权通过
  PLANNED --> REJECTED: 非法边或准入失败
  ADMITTED --> PREPARE_EXIT
  PREPARE_EXIT --> WAIT_EXIT: can_exit=wait
  PREPARE_EXIT --> HANDOFF: can_exit=ready
  WAIT_EXIT --> HANDOFF: 物理条件满足
  WAIT_EXIT --> ABORTED: 超时/拒绝
  HANDOFF --> ENTER: 原子切换 writer/epoch
  ENTER --> STABILIZE: 目标首拍有效
  ENTER --> ROLLBACK: 首拍失败/NaN/超时
  STABILIZE --> RUNNING: 姿态/接触/速度稳定
  STABILIZE --> ROLLBACK: 稳定失败
  ROLLBACK --> RUNNING: 回到原稳定 Action
  ROLLBACK --> SAFE: 回退失败
  ABORTED --> RUNNING: 源 Action 仍稳定
  ABORTED --> SAFE: 源 Action 已不可控
```

### 三个事件必须分开

- `completed`：动作自身完成，例如 Q2B phase 到终点。
- `stable`：目标形态的姿态、接触、速度和误差通过稳定窗。
- `switch_ready`：当前 Action 已稳定并允许接受下一条普通请求。

它们不能共用一个布尔值。上层不能只看动作名判断机器人已稳定。

### `can_exit` 三态

| 返回值 | 语义 | 行为 |
|---|---|---|
| `ready` | 物理上允许交出控制权 | 进入 HANDOFF |
| `wait` | 还需减速/落脚/回位 | 进入 WAIT_EXIT，持续检查到超时 |
| `refuse` | 当前状态不允许切换 | 拒绝请求并返回原因码 |

## 4. 大脑仲裁和 MC 切换的边界

建议大脑/任务层负责选择**目标 Action 和业务意图**，例如“变双足”“开始跟随”“停止表演”。

切换模式不应由大脑任意选择。每条 `from → to` 边在 MC 配置中声明固定的 `TransitionSpec`，或声明一个很小的允许集合。MC 根据实际物理状态执行准入和退出检查；安全模块拥有最终否决权。

因此：

- 大脑可以请求 `QUAD_LOCOMOTION → Q2B_TRANSITION`。
- MC 检查是否存在这条边、是否停稳、空间/载荷/坡度/电量是否满足。
- MC 按该边预先配置的 `GATED_HANDOFF + DEDICATED_TRANSITION` 执行。
- 大脑不能把 Q2B 临时改成 `RAMPED_HANDOFF`，也不能绕过安全守卫。

这能避免“AI 每次临时决定怎么切”导致切换行为不一致。

## 5. TransitionSpec 的统一字段

每条边建议只配置：

| 字段 | 作用 |
|---|---|
| `id/from/to` | 边的唯一标识和起止 Action |
| `kind` | 允许的切换模式 |
| `admission_guards` | 目标 Action 准入条件 |
| `source_exit` | 源 Action 退出判据和三态等待条件 |
| `phases` | wait/ramp/handoff/stabilize 等阶段 |
| `interpolation` | 曲线、时长、字段白名单 |
| `ownership` | source/transition/target 的关节所有权 |
| `history` | 观测历史、last_action、滤波器/积分器重建规则 |
| `command_policy` | 过渡时速度命令保持、归零或冻结 |
| `timeouts` | 阶段超时和总超时 |
| `fallback` | 回退目标、回退策略、回退失败安全动作 |
| `events` | accepted/planned/phase/completed/failed/aborted |
| `logging` | 回放所需关节、IMU、命令、守卫和阶段数据 |

### Q2B 配置示意

```yaml
id: quad_locomotion_to_q2b
from: QUAD_LOCOMOTION
to: Q2B_TRANSITION
kind: gated_handoff

guards:
  admission:
    - morphology == QUADRUPED
    - payload_allowed == false
    - accessory_interlock == CLEAR
    - slope_and_clearance == PASS
    - battery_guard == PASS
    - safety_level == NORMAL
  source_exit:
    speed_below_limit: TBD
    support_stable: true
    slip_below_limit: TBD

ownership:
  source: QUAD_LOCOMOTION
  transition: Q2B_TRANSITION
  target: BIPED_LOCOMOTION
  single_writer: true

history:
  source: stop_and_snapshot
  transition: initialize_phase
  target: rebuild_and_prefill

command:
  during_transition: FREEZE
  after_transition: ZERO_UNTIL_STABLE

timeouts:
  wait_exit_ms: TBD
  transition_total_ms: 3000
  stabilize_ms: TBD

fallback:
  rollback_target: QUAD_STAND
  rollback_policy: Q2B_ABORT_TO_QUAD
  if_rollback_fails: SAFETY_OVERRIDE
```

`3000 ms` 是 D1-01/D1-03 的需求目标，不代表已在 Collie 本体验证可达。其他 `TBD` 必须由仿真和真机数据冻结。

## 6. 关键路由和回退规则

| 路由 | 推荐模式 | 失败回退 |
|---|---|---|
| QUAD_STAND → QUAD_LOCOMOTION | RAMPED_HANDOFF | 保持 QUAD_STAND |
| QUAD_LOCOMOTION → QUAD_STAND | GATED_HANDOFF，可选 POSE_TRAJECTORY | 等待或 SAFETY_OVERRIDE |
| QUAD_STAND ↔ QUAD_SIT/LIE_DOWN | POSE_TRAJECTORY | 保持最近安全姿态 |
| QUAD_LOCOMOTION → Q2B | GATED_HANDOFF + DEDICATED_TRANSITION | QUAD_STAND；回滚失败 SAFETY_OVERRIDE |
| Q2B → BIPED_LOCOMOTION | DEDICATED_TRANSITION + RAMPED_HANDOFF | 回 QUAD_STAND 或 SAFETY_OVERRIDE |
| BIPED_LOCOMOTION → B2Q | GATED_HANDOFF + DEDICATED_TRANSITION | BIPED_LOCOMOTION 零速平衡 |
| B2Q → QUAD_STAND | DEDICATED_TRANSITION + RAMPED_HANDOFF | 回双轮足稳定锚点或 SAFETY_OVERRIDE |
| QUAD_LOCOMOTION ↔ QUAD_LEASH_FOLLOW | DIRECT/RAMPED | 传感器失效停车 |
| BIPED_LOCOMOTION ↔ BIPED_HAND_GUIDED | GATED/RAMPED | 松手后回零速平衡 |
| locomotion ↔ MOTION_PLAYBACK | RAMPED Overlay；退出 POSE_TRAJECTORY | 回中立位；回位失败 SAFETY_OVERRIDE |
| 任意 Action → SAFETY_OVERRIDE | SAFE_OVERRIDE | 锁存，不自动回原动作 |

完整的 28 条边、准入守卫和失败回退见 Excel 的“路由边表”。

## 7. 用户中断规则

| Action 类别 | 普通用户中断 | 中断处理 |
|---|---|---|
| 连续行走 | 可请求停止/改向 | 速度归零、稳定后交接；不杀 Runner |
| 坐/站/趴姿态 | 不任意中断 | 完成到安全姿态，或走已验证的中止轨迹 |
| Q2B/B2Q | 不可普通打断 | 仅安全旁路中止；按相位回滚或高阻尼保持 |
| 楼梯攀爬 | 只允许稳定踏步暂停 | PAUSED→检查→RESUME；不能盲目倒退 |
| 上肢表演 | 可打断 | 冻结帧、快照当前位置、统一轨迹回中立位 |
| 全身/腿部表演 | 默认不可立即打断 | 完成或到安全检查点退出 |
| 牵手/牵绳 | 松手/松绳触发受控退出 | 输入归零、减速、回到平衡/普通行走 |
| 示教 | 用户可显式结束 | 恢复增益，再回安全姿态 |
| 安全接管 | 普通动作不可打断 | 人工确认、自检后复位 |

D3-03 的具体限制优先于 D5-01 泛化的“强打断”：双手表演类可打断，双腿/支撑类不能直接打断。每个动作资源必须声明 `owns_mask`、`support_scope` 和 `interruptible`。

## 8. 单写者和 Overlay

- `QUAD_LOCOMOTION` 拥有四轮足全部支撑关节和轮端。
- `BIPED_LOCOMOTION` 拥有双轮驱动和支撑平衡关节。
- 上肢动作只写自己的 `owns_mask`；不能覆盖底层平衡控制。
- Q2B/B2Q 过渡期间接管全部变形相关关节。
- `SAFETY_OVERRIDE` 撤销普通 lease，取得唯一写权限。
- 每次 HANDOFF 更新 `epoch`，旧 Runner 的迟到输出按旧 epoch 丢弃。

## 9. 当前需要裁决的关键问题

1. D0-02 的实时核 200Hz 与 D11-03 的实时域 500Hz 检测如何分层？
2. D10-04 的低电切四轮足与低于 5% 禁止变形如何兼容？
3. D1-01/D1-03 的≤3s变形是否能由 Collie 本体实现？
4. D1-03 禁变形配件与 D6-06 双足云台、D19-02 防滑罩如何定义互斥？
5. 双轮足 P0 是否开放无牵手自主移动/导航？
6. D1-10 仅靠电流环估算 3–5N/25N 是否足够可靠？
7. D11-04 的绝对力上限、末端加速度上限和测量来源是什么？
8. D1-14 楼梯中途暂停的稳定踏步、保持时间和失联处理是什么？
9. D3-03 与 D5-01 的打断规则如何按动作范围统一？
10. D11-03 备注中的跌倒自主恢复仍是遗留项，本版不列入已确认 Action。

完整问题、责任团队和优先级见 Excel 的“待决策问题”。

## 10. 参考资料与证据边界

### 本次直接读取的用户文件

- `Collie需求清单_D0-D19_V0.83.csv`
- `运控三链路设计分析-安全切换整形.md`
- `T1变身全流程与策略切换详解.md`
- `Design_T1Pro运控软件系统4+1架构设计简版.md`

### GitHub 参考

- [Collie Runner 架构仓库](https://github.com/bgzou/motion-runner-arch-review-20261122)
- [T1 MC 配置与切换设计仓库](https://github.com/bgzou/t1-mc-config-switch-design-20261125)
- [T1 Action 路由规则 action_ruler.yaml](https://github.com/bgzou/motion-runner-arch-review-20261122/blob/main/evidence/configs/action_ruler.yaml)
- [T1 切换设计要求](https://github.com/bgzou/t1-mc-config-switch-design-20261125/blob/main/04_SWITCHING_DESIGN_REQUIREMENTS.md)

### 证据规则

1. Collie Action 需求以 V0.83 CSV 为准。
2. T1 只用于参考动作分层、独立变形策略、退出门控、回位、重力包络和单写者机制。
3. 不复制 T1 的 Action ID、权重、关节顺序、阈值、增益和实测时长。
4. CSV 未指定算法时，控制方式只写建议或待定。
5. 当前不把跌倒后自主起身列为已确认 P0 能力。

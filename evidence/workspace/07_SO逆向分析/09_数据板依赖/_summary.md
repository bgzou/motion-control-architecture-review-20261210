# 各 Runner 的数据板依赖（RTTI/模板字符串口径）

> 来源：`.rodata` / `.dynstr` / `.data.rel.ro` 里的类型名字符串。
> `RO<T>` = 只读数据，`RW<T>` = 读写数据；`mc::data::X` 出现但没被 RO/RW 包裹的，多半是间接引用。

## 1. 总览（按引用类型数排序）

| Runner | 类型数 | 读写(RW) | 只读(RO) | 接口消息 |
|---|---:|---:|---:|---|
| `libmc_runner_rl_bi_gimbal.so` | 15 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_mimic.so` | 15 | JointCommandArray | — | — |
| `libmc_runner_rl_mimic.so` | 15 | — | — | — |
| `libmc_runner_rl_mimic_v2.so` | 15 | — | — | — |
| `libmc_runner_rl_quad_mimic.so` | 15 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_lingchuang_mimic.so` | 14 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_npz_mimic.so` | 14 | JointCommandArray | — | — |
| `libmc_runner_rl_mimic_linkcraft.so` | 14 | — | — | — |
| `libmc_runner_rl_q1_mimic_opensource.so` | 14 | — | — | — |
| `libmc_runner_rl_q1_mimic_opensource_v2.so` | 14 | — | — | — |
| `libmc_runner_rl_q1_random_recovery.so` | 14 | — | — | — |
| `libmc_runner_rl_q1_stand_up.so` | 14 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_loco_animation.so` | 13 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_loco_wbc.so` | 13 | JointCommandArray | — | — |
| `libmc_runner_rl_q1_fold_up.so` | 13 | — | — | — |
| `libmc_runner_rl_q1_leave_seat.so` | 13 | — | — | — |
| `libmc_runner_rl_q1_lie_down.so` | 13 | — | — | — |
| `libmc_runner_rl_q1_lie_down_v2.so` | 13 | — | — | — |
| `libmc_runner_rl_q1_take_seat.so` | 13 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_backbend.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_dance.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_loco.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_loco_height.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_loco_run.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_loco_wbcdance.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_moonwalk.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_recovery.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_rotate_local.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_split.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_terrain.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_to_quad.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_to_quad_frontflip.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_to_quad_rotate.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_bi_yuzuru.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_q1_blind_terrain.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_q1_walk_run.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_q1_walk_run_default.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_q1_walk_run_lower.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_q1_walk_run_neo.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_backflip.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_body_adjust.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_dance.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_frontflip.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_handshake.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_jump.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_loco.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_loco_reverse.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_loco_run.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_loco_terrain.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_pleasure.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_pride.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_pushup.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_recovery.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_step.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_stretch.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_to_bi.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_to_bi_frontflip.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_to_bi_rotate.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_quad_twist.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_whole_body_controller.so` | 12 | JointCommandArray | — | — |
| `libmc_runner_rl_q1_random_ground.so` | 11 | JointCommandArray | — | — |
| `libmc_runner_rl_t1_arm_drag_common.so` | 2 | — | — | — |

## 2. 明细

### `libmc_runner_rl_bi_gimbal.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `HandHeldState`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_mimic.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `MotionType`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_mimic.so`

- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `MotionType`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_mimic_v2.so`

- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `MotionType`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_mimic.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `MotionType`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_lingchuang_mimic.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_npz_mimic.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_mimic_linkcraft.so`

- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_q1_mimic_opensource.so`

- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_q1_mimic_opensource_v2.so`

- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_q1_random_recovery.so`

- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_q1_stand_up.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_loco_animation.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`, `T1AniAnimationRef`

### `libmc_runner_rl_bi_loco_wbc.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `HandHeldState`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_q1_fold_up.so`

- 全部类型：`BodyDesire`, `ImuState`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_q1_leave_seat.so`

- 全部类型：`BodyDesire`, `ImuState`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_q1_lie_down.so`

- 全部类型：`BodyDesire`, `ImuState`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_q1_lie_down_v2.so`

- 全部类型：`BodyDesire`, `ImuState`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_q1_take_seat.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionCommand`, `MotionIntrState`, `MotionState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_backbend.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_dance.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_loco.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_loco_height.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_loco_run.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_loco_wbcdance.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_moonwalk.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_recovery.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_rotate_local.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_split.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_terrain.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_to_quad.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_to_quad_frontflip.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_to_quad_rotate.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_bi_yuzuru.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_q1_blind_terrain.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_q1_walk_run.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_q1_walk_run_default.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_q1_walk_run_lower.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_q1_walk_run_neo.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_backflip.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_body_adjust.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_dance.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_frontflip.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_handshake.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_jump.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_loco.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_loco_reverse.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_loco_run.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_loco_terrain.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_pleasure.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_pride.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_pushup.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_recovery.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_step.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_stretch.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_to_bi.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_to_bi_frontflip.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_to_bi_rotate.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_quad_twist.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_whole_body_controller.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`, `SystemStatus`

### `libmc_runner_rl_q1_random_ground.so`

- **写**：`JointCommandArray`
- 全部类型：`BodyDesire`, `ImuState`, `JointAreaTag`, `JointCommandArray`, `JointStateArray`, `LocomotionVelocity`, `MotionIntrState`, `OdometryData`, `OmniPicker`, `PostureState`, `RLDebugInfo`

### `libmc_runner_rl_t1_arm_drag_common.so`

- 全部类型：`HandHeldState`, `JointStateArray`

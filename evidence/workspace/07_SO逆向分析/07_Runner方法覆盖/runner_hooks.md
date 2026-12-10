# T1 各 Runner 的方法覆盖与日志（二进制口径）

> 由 `scripts/runner_hooks.py` 扫描 `libmc_runner_*.so` 生成；共 68 个 Runner 库。
> 判据：`FUNC` 符号名形如 `XxxController::Method`；`Init/Run/ReadObservations/WriteActions/PreRunOnce` 的基类实现只有 4 字节（空桩），大于 4 即视为该策略自己实现。

## 1. 覆盖矩阵

| Runner 库 | 控制器类 | ReadObs | WriteAct | Predict | ExitCheck | PreRunOnce | Init | 其它自有方法 |
|---|---|---:|---:|---:|---:|---:|---:|---|
| `libmc_runner_animation_player.so` | `AnimationPlayerController` | — | — | — | 1036 | 580 | 1944 | AfterExit, Run, Shutdown |
| `libmc_runner_custom_upper.so` | `CustomUpperController` | — | — | — | 8 | 1156 | 3860 | AfterExit, EnterCheck, Run |
| `libmc_runner_fall_protection.so` | `FallProtectionController` | — | — | — | 200 | 280 | 3772 | EnterCheck |
| `libmc_runner_q1_animation_player.so` | `AnimationPlayerController` | — | — | — | 1352 | 1000 | 5856 | AfterExit, EnterCheck, Run, Shutdown |
| `libmc_runner_q1_custom_upper.so` | `CustomUpperController` | — | — | — | 8 | 1292 | 3860 | EnterCheck, Run |
| `libmc_runner_q1_damping_protection.so` | `DampingProtectionController` | — | — | — | 72 | 36 | 6436 | AfterExit, EnterCheck, Run |
| `libmc_runner_q1_upper_recorder.so` | `UpperRecorderController` | — | — | — | 316 | 2904 | 756 | EnterCheck, Run |
| `libmc_runner_rl_bi_backbend.so` | `QD1_BI_BackbendRLController` | 2304 | 4000 | — | — | 136 | 3824 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_bi_dance.so` | `QD1_BI_DanceRLController` | 3748 | 3712 | 964 | — | 712 | 576 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_bi_gimbal.so` | `BiGimbalRLController` | 3368 | 4184 | — | 1316 | 764 | 6500 | AfterExit, CalculateDelta, FillJointCommandArray, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_bi_lingchuang_mimic.so` | `BiLingchuangMimicRLController` | 4692 | 3676 | 1124 | 692 | 1428 | 412 | AfterExit, EnterCheck, FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_bi_loco.so` | `QD1_BI_WalkRLController` | 2716 | 3748 | 688 | 884 | 2068 | 576 | CalculateDelta, CheckAlignment, FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_bi_loco_animation.so` | `QD1_BI_AnimationRLController` | 3220 | 3108 | — | 352 | 432 | 604 | CalculateDelta, FillJointCommandArray, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_bi_loco_height.so` | `QD1_BI_WalkHeight_RLController` | 2076 | 4000 | — | — | 72 | 3832 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_bi_loco_run.so` | `QD1_BI_RunRLController` | 3136 | 3724 | 540 | 928 | 184 | 576 | CalculateDelta, FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_bi_loco_wbc.so` | `QD1_BI_WBCRLController` | 5056 | 3108 | 2184 | 1452 | 496 | 5140 | AfterExit, CalculateDelta, FillJointCommandArray, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_bi_loco_wbcdance.so` | `QD1_BI_WBCDanceRLController` | 2868 | 3516 | — | 948 | 992 | 812 | AfterExit, CalculateDelta, FillJointCommandArray, Run |
| `libmc_runner_rl_bi_mimic.so` | `BiMimicRLController` | 4348 | 3712 | — | 1996 | 2228 | 876 | AfterExit, CalculateDelta, EnterCheck, FillJointCommandArray, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_bi_moonwalk.so` | `QD1_BI_MoonwalkRLController` | 3480 | 3744 | 1656 | 1492 | 1932 | 1360 | CalculateDelta, FillJointCommandArray, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_bi_npz_mimic.so` | `BiNpzMimicRLController` | 4760 | 4380 | 1160 | 692 | 4904 | 416 | AfterExit, EnterCheck |
| `libmc_runner_rl_bi_recovery.so` | `QD1_BI_RecoveryRLController` | 1260 | 3784 | 540 | — | 732 | 3920 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_bi_rotate_local.so` | `QD1_BI_RotateLocalRLController` | 2108 | 3992 | — | — | 72 | 4132 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_bi_split.so` | `BI_SplitRLController` | 1268 | 3724 | — | — | 60 | 576 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_bi_terrain.so` | `QD1_BI_TerrainRLController` | 2476 | 3820 | — | — | 348 | 3620 | CalculateDelta, CheckAlignment, FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_bi_to_quad.so` | `QD1_Bi2Quad_TfRLController` | 3092 | 3936 | 548 | 956 | 72 | 744 | AfterExit, FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_bi_to_quad_frontflip.so` | `QD1_BI2QUAD_Frontflip_RLController` | 1612 | 3836 | 1168 | — | 80 | 5180 | AfterExit, FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_bi_to_quad_rotate.so` | `QD1_Bi2Quad_Rotate_TfRLController` | 2828 | 3936 | 664 | 356 | 2028 | 764 | AfterExit, CalcYaw, FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_bi_yuzuru.so` | `BI_YuzuruRLController` | 2744 | 3824 | — | — | 160 | 656 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_mimic.so` | `MimicRLController` | 7232 | 516 | 2600 | 400 | 3376 | 8520 | AfterExit, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_mimic_linkcraft.so` | `LinkcraftMimicRLController` | 4232 | 56 | 816 | 200 | 3260 | 4328 | AfterExit, EnterCheck, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_mimic_v2.so` | `MimicV2RLController` | 7748 | 516 | 2824 | 404 | 3452 | 8608 | AfterExit, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_q1_blind_terrain.so` | `BlindTerrain_RLController` | 3728 | 492 | 1060 | 684 | 1936 | 1856 | AfterExit, FillJointCommandArray, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_q1_fold_up.so` | `FoldUpRLController` | — | — | — | 320 | 68 | 4716 | AfterExit, EnterCheck, Run |
| `libmc_runner_rl_q1_leave_seat.so` | `LeaveSeatRLController` | — | — | — | 1032 | 572 | 4456 | AfterExit, EnterCheck, Run |
| `libmc_runner_rl_q1_lie_down.so` | `LieDown_RLController` | — | — | — | 676 | 436 | 1468 | AfterExit, EnterCheck, Run |
| `libmc_runner_rl_q1_lie_down_v2.so` | `LieDownV2RLController` | — | — | — | 676 | 436 | 1468 | AfterExit, EnterCheck, Run |
| `libmc_runner_rl_q1_mimic_opensource.so` | `MimicOpensourceRLController` | 3984 | 512 | 1548 | 280 | 1344 | 5024 | AfterExit, EnterCheck, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_q1_mimic_opensource_v2.so` | `MimicOpensourceV2RLController` | 3484 | 512 | 1540 | 296 | 2360 | 8936 | AfterExit, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_q1_random_ground.so` | `RandomGroundRLController` | 2636 | 56 | 1620 | 316 | 3908 | 608 | AfterExit, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_q1_random_recovery.so` | `RandomRecoveryRLController` | 2624 | 512 | 1164 | 500 | 2532 | 1004 | GetCurrentJointPosVel, Run |
| `libmc_runner_rl_q1_stand_up.so` | `StandUp_RLController` | — | — | — | 24 | 68 | 2152 | AfterExit, EnterCheck, Run |
| `libmc_runner_rl_q1_take_seat.so` | `TakeSeatRLController` | — | — | — | 372 | 52 | 4020 | AfterExit, EnterCheck, Run |
| `libmc_runner_rl_q1_walk_run.so` | `WalkRun_RLController` | 3772 | 2672 | 1032 | 668 | 2568 | 5772 | AfterExit, FillJointCommandArray, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_q1_walk_run_default.so` | `WalkRunDefault_RLController` | 2984 | 3704 | 444 | 656 | 2020 | 1128 | AfterExit, FillJointCommandArray, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_q1_walk_run_lower.so` | `WalkRunLower_RLController` | 3552 | 60 | 768 | 332 | 1952 | 1124 | FillJointCommandArray, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_q1_walk_run_neo.so` | `WalkRunNeoRLController` | 3488 | 3692 | 336 | 340 | 1996 | 1124 | FillJointCommandArray, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_quad_backflip.so` | `QD1_QUAD_BackflipRLController` | 1516 | 3836 | 996 | — | 64 | 5256 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_body_adjust.so` | `QD1_QUAD_BodyAdjustRLController` | 2196 | 3848 | 540 | — | 72 | 576 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_dance.so` | `QD1_QUAD_DanceRLController` | 1932 | 4004 | 540 | 1440 | 64 | 596 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_frontflip.so` | `QD1_QUAD_FrontflipRLController` | 1516 | 3836 | 996 | — | 64 | 5256 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_handshake.so` | `QD1_Quad_HandshakeRLController` | 1372 | 4404 | — | 792 | 1204 | 4448 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_jump.so` | `QD1_Quad_JumpRLController` | 1840 | 3724 | 540 | 792 | 56 | 656 | CalcYaw, FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_loco.so` | `QD1_QUAD_WalkRLController` | 3788 | 4208 | 912 | 944 | 1936 | 992 | ApplyYawOdomCompensation, CheckAlignment, FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_loco_reverse.so` | `QD1_QUAD_WalkReverseRLController` | 3820 | 4972 | 656 | 948 | 1936 | 992 | ApplyYawOdomCompensation, CheckAlignment, FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_loco_run.so` | `QD1_QUAD_RunRLController` | 3720 | 4208 | 540 | 804 | 652 | 992 | ApplyYawOdomCompensation, FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_loco_terrain.so` | `QD1_QUAD_WalkTerrainRLController` | 4144 | 4220 | 792 | 804 | 660 | 992 | ApplyYawOdomCompensation, FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_mimic.so` | `QuadMimicRLController` | 1652 | 4516 | 540 | 1816 | 2032 | 4160 | — |
| `libmc_runner_rl_quad_pleasure.so` | `QD1_QUAD_PleasureRLController` | 1732 | 4432 | — | 1532 | 92 | 992 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_pride.so` | `QD1_QUAD_PrideRLController` | 1500 | 4464 | 540 | 1628 | 1840 | 3984 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_pushup.so` | `QD1_QUAD_PushUpRLController` | 1408 | 4284 | 540 | 820 | 56 | 576 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_recovery.so` | `QD1_Quad_RecoveryRLController` | 2044 | 3820 | 812 | 1564 | 964 | 3696 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_step.so` | `QD1_QUAD_StepRLController` | 1880 | 4220 | 948 | 2988 | 1564 | 6588 | FillJointCommandArray, GetCurrentJointPosVel, Run |
| `libmc_runner_rl_quad_stretch.so` | `QD1_QUAD_StretchRLController` | 3080 | 4436 | 540 | 1564 | 72 | 576 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_to_bi.so` | `QD1_Quad2Bi_TfRLController` | 2720 | 3900 | 548 | 760 | 72 | 744 | AfterExit, CalcYaw, FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_to_bi_frontflip.so` | `QD1_QUAD2BI_Frontflip_RLController` | 1492 | 4308 | 540 | — | 80 | 5124 | AfterExit, FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_to_bi_rotate.so` | `QD1_Quad2Bi_Rotate_RLController` | 2876 | 4232 | 548 | 748 | 84 | 768 | AfterExit, CalcYaw, FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_quad_twist.so` | `QD1_QUAD_TwistRLController` | 1600 | 4016 | — | — | 96 | 992 | FillJointCommandArray, GetCurrentJointPosVel |
| `libmc_runner_rl_whole_body_controller.so` | `WBC_RLController` | 3624 | 60 | 760 | — | 1912 | 1072 | AfterExit, FillJointCommandArray, GetCurrentJointPosVel, Run |

> 数字是函数字节数，不是耗时；同一类在不同库里大小相同说明是同一份代码编译出来的。

## 2. 每个 Runner 的自有日志（能看出它在做什么）

### `libmc_runner_animation_player.so` · `AnimationPlayerController`

- **ExitCheck**
  - `[AniPlayer] ExitCheck trigger arm_exit_homing: target={} current={}`
  - `[AniPlayer] ExitCheck skip arm homing: target=BIPED_GIMBAL`
- **Run**
  - `[AniPlayer] Run error: {}`
  - `[AniPlayer] Run error: unknown exception`
- **Init**
  - `AnimationPlayerController::Init: animation data size: {} MB`
- **Init**
  - `[T1Common][GComp] fk ready: urdf={} nq={}`
  - `[T1Common][GComp] disabled: URDF not found: {}`
  - `[T1Common][GComp] disabled: FkPino init failed: {}`
- **_ZN3rfl7parsing16NamedTupleParserINS_4yaml6ReaderENS2_6WriterELb0ELb0ENS_10ProcessorsIJEEEJNS_5FieldIXtlNS_8internal13StringLiteralILm17EEEtlSt5arrayIcLm17EEtlA17_cLc97ELc99ELc116ELc105ELc111ELc110ELc95ELc112ELc101ELc114ELc105ELc111ELc100ELc95ELc109ELc115EEEEEPiEENS7_IXtlNS9_ILm11EEEtlSB_IcLm11EEtlA11_cLc100ELc101ELc102ELc97ELc117ELc108ELc116ELc95ELc107ELc112EEEEEPfEENS7_IXtlSG_tlSH_tlSI_Lc100ELc101ELc102ELc97ELc117ELc108ELc116ELc95ELc107ELc100EEEEESJ_EENS7_IXtlNS9_ILm26EEEtlSB_IcLm26EEtlA26_cLc115ELc119ELc105ELc116ELc99ELc104ELc95ELc115ELc116ELc97ELc114ELc116ELc95ELc115ELc101ELc97ELc114ELc99ELc104ELc95ELc114ELc97ELc116ELc105ELc111EEEEEPdEEEE11read_objectERKS3_RKNS3_15YAMLInputObjectEPNS_10NamedTupleIJSF_SK_SL_SQ_EEE**
  - ` fk ready: urdf={} nq={}`
- **_ZN3rfl7parsing16NamedTupleParserINS_4yaml6ReaderENS2_6WriterELb0ELb0ENS_10ProcessorsIJEEEJNS_5FieldIXtlNS_8internal13StringLiteralILm5EEEtlSt5arrayIcLm5EEtlA5_cLc110ELc97ELc109ELc101EEEEEPNSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEEEENS7_IXtlNS9_ILm3EEEtlSB_IcLm3EEtlA3_cLc107ELc112EEEEEPfEENS7_IXtlSM_tlSN_tlSO_Lc107ELc100EEEEESP_EENS7_IXtlNS9_ILm14EEEtlSB_IcLm14EEtlA14_cLc103ELc114ELc97ELc118ELc105ELc116ELc121ELc95ELc115ELc99ELc97ELc108ELc101EEEEESP_EEEE11read_objectERKS3_RKNS3_15YAMLInputObjectEPNS_10NamedTupleIJSL_SQ_SR_SV_EEE**
  - ` fk ready: urdf={} nq={}`

### `libmc_runner_rl_bi_gimbal.so` · `BiGimbalRLController`

- **ExitCheck**
  - `[BiGimbalRL] ExitCheck -> Exiting (target={} current={})`
- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **Init**
  - ` (target={} current={})`
  - `[BiGimbalRL] gear_motion load failed: `
  - `[BiGimbalRL] gear_motion loaded: {} frames ({})`
- **Init**
  - `[T1Common][GComp] fk ready: urdf={} nq={}`
  - `[T1Common][GComp] disabled: URDF not found: {}`
  - `[T1Common][GComp] disabled: FkPino init failed: {}`
- **AfterExit**
  - `[ACRLController] Releasing session reference: {}`

### `libmc_runner_rl_bi_loco.so` · `QD1_BI_WalkRLController`

- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **PredictActions**
  - `[ACRLController] Inference failed in PredictActions`

### `libmc_runner_rl_bi_loco_animation.so` · `QD1_BI_AnimationRLController`

- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **Init**
  - `s joint_name: {}`
- **_ZN3fmt2v86detail12write_paddedILNS0_5align4typeE2ENS0_8appenderEcZNS1_9write_intIS5_cZNS1_9write_intIcS5_jEET0_S8_NS1_13write_int_argIT1_EERKNS0_18basic_format_specsIT_EENS1_10locale_refEEUlS5_E0_EESD_SD_ijRKNSC_IS8_EESA_EUlS5_E_EES8_S8_RKNSC_ISA_EEmOT2_**
  - `s joint_name: {}`
- **_ZN3fmt2v86detail23parse_replacement_fieldIcRZNS1_10vformat_toIcEEvRNS1_6bufferIT_EENS0_17basic_string_viewIS5_EENS0_17basic_format_argsINS0_20basic_format_contextINSt11conditionalIXsrSt7is_sameINS0_13type_identityIS5_E4typeEcE5valueENS0_8appenderESt20back_insert_iteratorINS4_ISG_EEEE4typeESG_EEEENS1_10locale_refEE14format_handlerEEPKS5_SU_SU_OT0_**
  - ` joint_name: {}`

### `libmc_runner_rl_bi_loco_run.so` · `QD1_BI_RunRLController`

- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **_ZN3rfl7parsing16NamedTupleParserINS_4yaml6ReaderENS2_6WriterELb0ELb0ENS_10ProcessorsIJEEEJNS_5FieldIXtlNS_8internal13StringLiteralILm11EEEtlSt5arrayIcLm11EEtlA11_cLc99ELc121ELc99ELc108ELc101ELc95ELc116ELc105ELc109ELc101EEEEEPN4aima2mc6runner2rl22QD1_BI_RunRLController6OptionUt_EEENS7_IXtlNS9_ILm10EEEtlSB_IcLm10EEtlA10_cLc111ELc98ELc115ELc95ELc105ELc110ELc100ELc101ELc120EEEEEPNSJ_Ut0_EEENS7_IXtlSA_tlSC_tlSD_Lc111ELc98ELc115ELc95ELc115ELc99ELc97ELc108ELc101ELc115EEEEEPNSJ_Ut1_EEENS7_IXtlNS9_ILm15EEEtlSB_IcLm15EEtlA15_cLc99ELc111ELc109ELc109ELc97ELc110ELc100ELc95ELc115ELc99ELc97ELc108ELc101ELc115EEEEEPNSJ_Ut2_EEENS7_IXtlNS9_ILm7EEEtlSB_IcLm7EEtlA7_cLc102ELc105ELc108ELc116ELc101ELc114EEEEEPNSJ_Ut3_EEENS7_IXtlNS9_ILm5EEEtlSB_IcLm5EEtlA5_cLc111ELc100ELc111ELc109EEEEEPNSJ_Ut4_EEENS7_IXtlNS9_ILm8EEEtlSB_IcLm8EEtlA8_cLc121ELc97ELc119ELc95ELc97ELc99ELc99EEEEEPNSJ_Ut5_EEENS7_IXtlNS9_ILm14EEEtlSB_IcLm14EEtlA14_cLc115ELc116ELc97ELc110ELc100ELc95ELc97ELc99ELc116ELc105ELc111ELc110ELc115EEEEEPSt3setINSt7__cxx1112basic_stringIcSt11char_traitsIcESaIcEEESt4lessIS1T_ESaIS1T_EEEENS7_IXtlNS9_ILm6EEEtlSB_IcLm6EEtlA6_cLc97ELc99ELc99ELc95ELc120EEEEEPdEENS7_IXtlNS9_ILm4EEEtlSB_IcLm4EEtlA4_cLc118ELc95ELc122EEEEES23_EENS7_IXtlS1E_tlS1F_tlS1G_Lc97ELc99ELc99ELc95ELc121ELc97ELc119EEEEES23_EENS7_IXtlSW_tlSX_tlSY_Lc101ELc120ELc105ELc116ELc95ELc119ELc97ELc105ELc116ELc95ELc115ELc116ELc101ELc112EEEEEPiEENS7_IXtlS1E_tlS1F_tlS1G_Lc98ELc105ELc97ELc115ELc95ELc118ELc120EEEEES23_EENS7_IXtlSN_tlSO_tlSP_Lc98ELc105ELc97ELc115ELc95ELc100ELc121ELc97ELc119EEEEES23_EEEE11read_objectERKS3_RKNS3_15YAMLInputObjectEPNS_10NamedTupleIJSM_SS_SV_S11_S17_S1D_S1J_S1Z_S24_S28_S29_S2B_S2C_S2D_EEE**
  - `[{}.{:0>6}][{}][{}][{}:{} @{}]{}`
- **PredictActions**
  - `[ACRLController] Inference failed in PredictActions`

### `libmc_runner_rl_bi_loco_wbc.so` · `QD1_BI_WBCRLController`

- **ExitCheck**
  - `QD1_BI_WBCRLController exit wait target steps={} (vx={:.3f}, yaw={:.3f}, min={}, max={})`
- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **Init**
  - `Read param failed: {}`
- **AfterExit**
  - `[ACRLController] Releasing session reference: {}`
- **PredictActions**
  - `[ACRLController] Inference failed in PredictActions`

### `libmc_runner_rl_bi_mimic.so` · `BiMimicRLController`

- **AfterExit**
  - `[BiMimicRLController] Clear motion state`
- **EnterCheck**
  - `[BiMimicRLController] Failed to resolve trajectory file: {}`
- **ReadObservations**
  - `[BiMimicRLController] exit homing finished, allow transition to {}`
  - `[BiMimic] exit homing done: actual=[{:.3f},{:.3f},{:.3f},{:.3f},{:.3f},{:.3f}] target=[{:.3f},{:.3f},{:.3f},{:.3f},{:.3f},{:.3f}] max_err={:.3f}@joint`
- **ExitCheck**
  - `ExitCheck: traj finished (frame={}/{}) & no homing -> allow exit, SKIP arm homing (target={} current={})`
  - `ExitCheck: exit homing ready for exit (frame={}/{}) target={} current={}`
  - `ExitCheck: no traj file -> allow exit, SKIP arm homing (target={} current={})`
- **PreRunOnce**
  - `[PreRunOnce] Trajectory cache hit: {}`
  - `[PreRunOnce] Trajectory cache miss: {}`
  - `[PreRunOnce] Load trajectory file {} consumed time {} ms`
- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`

### `libmc_runner_rl_bi_to_quad.so` · `QD1_Bi2Quad_TfRLController`

- **CreateRunner**
  - `6}][{}][{}][{}:{} @{}]{}`
- **AfterExit**
  - `Start write gravity record file: {}`
- **ExitCheck**
  - `QD1_Bi2Quad_TfRLController::ExitCheck exit, current_time {}`
- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **Init**
  - `[{}] transform gravity record enabled: output_dir={}, frame_count={}`
  - `[{}] load gravity guard failed: {}, guard disabled`
  - `[{}] gravity guard enabled but path empty/not found, guard disabled`
- **AfterExit**
  - `[ACRLController] Releasing session reference: {}`

### `libmc_runner_rl_bi_to_quad_frontflip.so` · `QD1_BI2QUAD_Frontflip_RLController`

- **AfterExit**
  - `Start write gravity record file: {}`
- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **Init**
  - `act_logfile_ path: {}`
  - `obs_logfile_ path: {}`
  - `Read param failed: {}`
- **Init**
  - `[{}] transform gravity record enabled: output_dir={}, frame_count={}`
  - `[{}] load gravity guard failed: {}, guard disabled`
  - `[{}] gravity guard enabled but path empty/not found, guard disabled`
- **AfterExit**
  - `[ACRLController] Releasing session reference: {}`
- **PredictActions**
  - `[ACRLController] Inference failed in PredictActions`

### `libmc_runner_rl_bi_to_quad_rotate.so` · `QD1_Bi2Quad_Rotate_TfRLController`

- **AfterExit**
  - `Start write gravity record file: {}`
- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **Init**
  - `fully loaded model '{}' from Session Pool (type: {})`
- **Init**
  - `[{}] transform gravity record enabled: output_dir={}, frame_count={}`
  - `[{}] load gravity guard failed: {}, guard disabled`
  - `[{}] gravity guard enabled but path empty/not found, guard disabled`
- **AfterExit**
  - `[ACRLController] Releasing session reference: {}`
- **PredictActions**
  - `[ACRLController] Inference failed in PredictActions`

### `libmc_runner_rl_quad_backflip.so` · `QD1_QUAD_BackflipRLController`

- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **Init**
  - `e={}, is_moving={}, cmd=({},{},{}), x_odom={}, yaw_odom={}`
  - `act_logfile_ path: {}`
  - `obs_logfile_ path: {}`
- **PredictActions**
  - `[ACRLController] Inference failed in PredictActions`

### `libmc_runner_rl_quad_loco.so` · `QD1_QUAD_WalkRLController`

- **ApplyYawOdomCompensation**
  - `[QuadWalkYawOdom] active yaw_ref:{:.3f} yaw:{:.3f} yaw_err:{:.3f} omega_z:{:.3f} target:{:.3f} comp:{:.3f} yaw_before:{:.3f} yaw_after:{:.3f} kp:{:.3f`
  - `[QuadWalkYawOdom] inactive cmd_x:{:.3f} cmd_y:{:.3f} cmd_yaw:{:.3f} fading_comp:{:.3f}`
  - `[QuadWalkYawOdom] start yaw_ref:{:.3f} cmd_x:{:.3f}`
- **CheckAlignment**
  - `{} Eigen data is NOT 16-byte aligned!`
- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **PredictActions**
  - `[ACRLController] Inference failed in PredictActions`

### `libmc_runner_rl_quad_loco_reverse.so` · `QD1_QUAD_WalkReverseRLController`

- **CheckAlignment**
  - `{} Eigen data is NOT 16-byte aligned!`
- **ApplyYawOdomCompensation**
  - `[QuadWalkYawOdom] active yaw_ref:{:.3f} yaw:{:.3f} yaw_err:{:.3f} omega_z:{:.3f} target:{:.3f} comp:{:.3f} yaw_before:{:.3f} yaw_after:{:.3f} kp:{:.3f`
  - `[QuadWalkYawOdom] inactive cmd_x:{:.3f} cmd_y:{:.3f} cmd_yaw:{:.3f} fading_comp:{:.3f}`
  - `[QuadWalkYawOdom] start yaw_ref:{:.3f} cmd_x:{:.3f}`
- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **ReadObservations**
  - `[WithOdom] source={}, is_moving={}, cmd=({},{},{}), x_odom={}, yaw_odom={}`
- **Init**
  - `from Session Pool (type: {})`
  - ` {}, is_moving = {}, cmd=({},{},{}), eps = {}`
- **_ZN3rfl7parsing16NamedTupleParserINS_4yaml6ReaderENS2_6WriterELb0ELb0ENS_10ProcessorsIJEEEJNS_5FieldIXtlNS_8internal13StringLiteralILm8EEEtlSt5arrayIcLm8EEtlA8_cLc100ELc111ELc102ELc95ELc112ELc111ELc115EEEEEPfEENS7_IXtlSA_tlSC_tlSD_Lc100ELc111ELc102ELc95ELc118ELc101ELc108EEEEESE_EENS7_IXtlSA_tlSC_tlSD_Lc108ELc105ELc110ELc95ELc118ELc101ELc108EEEEESE_EENS7_IXtlSA_tlSC_tlSD_Lc97ELc110ELc103ELc95ELc118ELc101ELc108EEEEESE_EEEE11read_objectERKS3_RKNS3_15YAMLInputObjectEPNS_10NamedTupleIJSF_SG_SH_SI_EEE**
  - `{}.{:0>6}][{}][{}][{}:{} @{}]{}`

### `libmc_runner_rl_quad_loco_run.so` · `QD1_QUAD_RunRLController`

- **ApplyYawOdomCompensation**
  - `[QuadRunYawOdom] active yaw_ref:{:.3f} yaw:{:.3f} yaw_err:{:.3f} omega_z:{:.3f} target:{:.3f} comp:{:.3f} yaw_before:{:.3f} yaw_after:{:.3f} kp:{:.3f}`
  - `[QuadRunYawOdom] inactive cmd_x:{:.3f} cmd_y:{:.3f} cmd_yaw:{:.3f} fading_comp:{:.3f}`
  - `[QuadRunYawOdom] start yaw_ref:{:.3f} cmd_x:{:.3f} cmd_y:{:.3f}`
- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **PredictActions**
  - `[ACRLController] Inference failed in PredictActions`

### `libmc_runner_rl_quad_loco_terrain.so` · `QD1_QUAD_WalkTerrainRLController`

- **ApplyYawOdomCompensation**
  - `[QuadTerrainYawOdom] active yaw_ref:{:.3f} yaw:{:.3f} yaw_err:{:.3f} omega_z:{:.3f} target:{:.3f} comp:{:.3f} yaw_before:{:.3f} yaw_after:{:.3f} kp:{:`
  - `[QuadTerrainYawOdom] inactive cmd_x:{:.3f} cmd_y:{:.3f} cmd_yaw:{:.3f} fading_comp:{:.3f}`
  - `[QuadTerrainYawOdom] start yaw_ref:{:.3f} cmd_x:{:.3f} cmd_y:{:.3f}`
- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **ReadObservations**
  - `before x = {}, reset raw_x to {} due to deadband`
- **PredictActions**
  - `[ACRLController] Inference failed in PredictActions`

### `libmc_runner_rl_quad_mimic.so` · `QuadMimicRLController`

- **ExitCheck**
  - `QuadMimicRLController exit: trajectory finished, {} -> {}`
  - `QuadMimicRLController exit check, exit_active_: {}, default_xyzrpy_: {}, x_cmd_: {}, y_cmd_: {}, z_cmd_: {}, roll_cmd_: {}, pitch_cmd_: {}, yaw_cmd_: `
- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **Init**
  - `Read param failed: {}`
- **_ZN4aima2mc6runner6common6detail19CollectTrajectoriesIZNS2_19CollectTrajectoriesERKN2mc3ctx13RunnerContextESt17basic_string_viewIcSt11char_traitsIcEENS5_4data10MotionTypeEEUlRKNSE_13MotionCommandEE_EESt6vectorISt4pairINSt7__cxx1112basic_stringIcSC_SaIcEEESP_ESaISQ_EES9_SD_T_**
  - `[{}] Collected {} trajectories for preload`
  - `[{}] motion_catalog empty, skip trajectory preload`
  - `[{}] trajectory file not found: name={}, path={}`
- **PredictActions**
  - `[ACRLController] Inference failed in PredictActions`

### `libmc_runner_rl_quad_recovery.so` · `QD1_Quad_RecoveryRLController`

- **ReadObservations**
  - `[RecoveryRL] ExitCheck: norm={:.3f} < threshold={:.3f}, stable for {:.3f}s, exit`
- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **Init**
  - `Read param failed: {}`
- **PredictActions**
  - `[ACRLController] Inference failed in PredictActions`

### `libmc_runner_rl_quad_step.so` · `QD1_QUAD_StepRLController`

- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **ExitCheck**
  - `ExitCheck stage1: settled OK, freeze CPG to stand, wait feet down. target={} step={} elapsed={:.2f}s |omega|={:.3f}`
  - `ExitCheck initially stable, quick quit quad_step, target={} step={}`
  - `ExitCheck stage1 blocking: step={} elapsed={:.2f}s |omega|={:.3f}(ok={}) min_step_done={}`
- **Init**
  - `Failed to load urdf file: {}`
  - `[ACRLController] Model '{}' is PRESET type`
  - `Read param failed: {}`
- **PredictActions**
  - `[ACRLController] Inference failed in PredictActions`

### `libmc_runner_rl_quad_to_bi.so` · `QD1_Quad2Bi_TfRLController`

- **AfterExit**
  - `Start write gravity record file: {}`
- **ExitCheck**
  - `QD1_Quad2Bi_TfRLController::ExitCheck exit, current_time {}`
- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **Init**
  - `[ACRLController] No inference source available (session and predictor are both null)`
- **Init**
  - `[{}] transform gravity record enabled: output_dir={}, frame_count={}`
  - `[{}] load gravity guard failed: {}, guard disabled`
  - `[{}] gravity guard enabled but path empty/not found, guard disabled`
- **AfterExit**
  - `[ACRLController] Releasing session reference: {}`

### `libmc_runner_rl_quad_to_bi_frontflip.so` · `QD1_QUAD2BI_Frontflip_RLController`

- **AfterExit**
  - `Start write gravity record file: {}`
- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **Init**
  - `{}' is PRESET type`
  - `act_logfile_ path: {}`
  - `obs_logfile_ path: {}`
- **Init**
  - `[{}] transform gravity record enabled: output_dir={}, frame_count={}`
  - `[{}] load gravity guard failed: {}, guard disabled`
  - `[{}] gravity guard enabled but path empty/not found, guard disabled`
- **_ZN3rfl7parsing16NamedTupleParserINS_4yaml6ReaderENS2_6WriterELb0ELb0ENS_10ProcessorsIJEEEJNS_5FieldIXtlNS_8internal13StringLiteralILm8EEEtlSt5arrayIcLm8EEtlA8_cLc100ELc111ELc102ELc95ELc112ELc111ELc115EEEEEPfEENS7_IXtlSA_tlSC_tlSD_Lc100ELc111ELc102ELc95ELc118ELc101ELc108EEEEESE_EENS7_IXtlSA_tlSC_tlSD_Lc108ELc105ELc110ELc95ELc118ELc101ELc108EEEEESE_EENS7_IXtlSA_tlSC_tlSD_Lc97ELc110ELc103ELc95ELc118ELc101ELc108EEEEESE_EEEE11read_objectERKS3_RKNS3_15YAMLInputObjectEPNS_10NamedTupleIJSF_SG_SH_SI_EEE**
  - `}, threshold_deg={}, count_threshold={}`
- **_ZN3rfl7parsing16NamedTupleParserINS_4yaml6ReaderENS2_6WriterELb0ELb0ENS_10ProcessorsIJEEEJNS_5FieldIXtlNS_8internal13StringLiteralILm10EEEtlSt5arrayIcLm10EEtlA10_cLc105ELc109ELc117ELc95ELc111ELc109ELc101ELc103ELc97EEEEEPiEENS7_IXtlSA_tlSC_tlSD_Lc105ELc109ELc117ELc95ELc101ELc117ELc108ELc101ELc114EEEEESE_EENS7_IXtlNS9_ILm4EEEtlSB_IcLm4EEtlA4_cLc112ELc111ELc115EEEEESE_EENS7_IXtlSH_tlSI_tlSJ_Lc118ELc101ELc108EEEEESE_EENS7_IXtlNS9_ILm7EEEtlSB_IcLm7EEtlA7_cLc97ELc99ELc116ELc105ELc111ELc110EEEEESE_EENS7_IXtlNS9_ILm6EEEtlSB_IcLm6EEtlA6_cLc112ELc104ELc97ELc115ELc101EEEEESE_EEEE11read_objectERKS3_RKNS3_15YAMLInputObjectEPNS_10NamedTupleIJSF_SG_SK_SL_SP_ST_EEE**
  - `}, threshold_deg={}, count_threshold={}`

### `libmc_runner_rl_quad_to_bi_rotate.so` · `QD1_Quad2Bi_Rotate_RLController`

- **AfterExit**
  - `Start write gravity record file: {}`
- **ExitCheck**
  - `QD1_Quad2Bi_Rotate_RLController::ExitCheck exit, current_time {}`
- **WriteActions**
  - `action_mapping_index_ not contains joint_name: {}`
- **Init**
  - `[{}] transform gravity record enabled: output_dir={}, frame_count={}`
  - `[{}] load gravity guard failed: {}, guard disabled`
  - `[{}] gravity guard enabled but path empty/not found, guard disabled`
- **AfterExit**
  - `[ACRLController] Releasing session reference: {}`
- **PredictActions**
  - `[ACRLController] Inference failed in PredictActions`

### `libmc_runner_rl_whole_body_controller.so` · `WBC_RLController`

- **PreRunOnce**
  - `cpg_.q_: {}`
- **AfterExit**
  - `[ACRLController] Releasing session reference: {}`
- **PredictActions**
  - `[ACRLController] Inference failed in PredictActions`

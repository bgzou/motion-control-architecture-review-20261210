# 摔倒恢复（Fall Recovery / 起身）全部资产索引 · 2026-12-02

> 目的：把「倒地起身 / 摔倒恢复」这条线的**代码、权重、训练、仿真评测、证据、文档、真机数据、服务器路径**一次性列清，
> 让任何人（或后续 agent）不用翻会话记录就能定位并复跑。
>
> 工作规则以 [`AGENTS.md`](../../AGENTS.md) 为准（髋符号、训练合同对齐、真机红线、验收分层）。
> 本文所有 SHA / 数字均来自 2026-12-02 实际文件的复核（自检命令见 §10.4）。

---

## 0. 一分钟现状

| 项 | 状态 |
|---|---|
| **当前交付** | 起身 **v1.4 部署包** `AS2W_GETUP_HYBRID_v1.4_DEPLOY_20261202.zip`（10/10 自检 PASS，含权重/ONNX） |
| **当前最好权重** | `4090-hip015-600/model_599.pt`（ONNX `d9c3479f…`，与 ckpt 对拍 2.03e-06） |
| **控制器** | `righting`（策略翻正）→ `kick`（单侧蹬地，左右+前后腿组交替，≤4 次）→ `tidy`（收拢腿，**hip 不转**）→ `rise`（官方 PD 起身）→ `hold` |
| **仿真验收（MuJoCo）** | 真实跌倒位姿 **8/8**；任意姿态 50 例 **29/50 = 58% gate、33/50 = 66% 物理**；奇异 4 例 **3/4 gate、4/4 物理（含仰面 180°）** |
| **真机** | v1.2 曾在 2026-12-01 上机（失败，原因已定位）；**v1.4 从未上真机** |
| **未达成** | 「任意姿态 100% 起身」未达成；剩余 8/50 翻不动（overturned），已试 9 项调参 + 4 次重训全部无效（见 §11.3） |

---

## 1. 交付包（`04-部署/交付包/`）

| 路径 | 说明 | 自检 | 外档 SHA256 |
|---|---|---|---|
| `AS2W_FALLRECOVERY_DUAL_DEPLOY_20261130/` | **v1.1 双策略交付**（random_getup + push_retry，9/9 PASS，48 文件，目录形式交付） | 9/9 | 无 zip |
| `AS2W_FALLRECOVERY_DUAL_DEPLOY_v1.2_20261201/` | **v1.2 双策略交付源目录**（原 v1.1 + 真机实测报告/失败记录） | **9/9** | — |
| `AS2W_FALLRECOVERY_DUAL_DEPLOY_v1.2_20261201.zip` | v1.2 打包 | — | `5580dd4bac2d59a94a0e1cbf81d061eb3674c31e5086fa986c7bb0a459f085c5` |
| `AS2W_GETUP_HYBRID_DEPLOY_20261201/` | **v1.4 起身包源目录**（当前最新；已升级为 v1.4 内容，10/10 PASS） | **10/10** | — |
| `AS2W_GETUP_HYBRID_v1.4_DEPLOY_20261202.zip` | **v1.4 起身包正式交付**（推荐使用） | 10/10（解压复验） | `9ea5440220ff776f07a579c0676852c36f64ae87b1285a483b6b15bc0e0dc87c` |
| `AS2W_GETUP_HYBRID_DEPLOY_20261201.zip` | ⚠️ **历史**：v1.3（固定 1.2 s 切换、无自适应/无 kick）打包，勿用 | 10/10（旧） | `c70c0d121635c4cea27fd88343cefdfdf24c9b919b5fc075f53b693bc3afb02f` |
| `AS2W_GETUP_OFFICIALPD_DEPLOY_20261201.zip` | ⚠️ **历史/被替代**：纯脚本 `officialpd`（不加载策略），仅用于对照官方时序 | — | `b965195f8a95df898abb45e352305ed480a340d74ceee7d52d8891b325a77268` |

### 1.1 v1.4 包内结构（`AS2W_GETUP_HYBRID_DEPLOY_20261201/`）

```
README_FIRST.md            包总览 / 上车步骤
CHANGELOG_v1.4.md          v1.4 变更与验收数字（真实 8/8、任意 58%/66%、奇异 4/4 物理）
manifest.yaml              文件清单 + 权重 SHA + 验收数字 + 未验证项
SHA256SUMS.txt             43 文件校验（不含自身）
V3.2_COMPLIANCE.md         对照 §2.5 十二项打包自检
verify_offline.py          10 项离线自检（SHA/ONNX/ckpt 对拍/控制器行为/回放/清单）
runtime/
  contract.py              状态机常量（ADAPT_*/RESCUE_*/KICK_*/TIDY/RISE/增益/限位）
  action.py                GetupController：righting→kick→tidy→rise→hold
  observation.py           42 维观测（gyro3+gravity3+q−default12+dq12+prev_action12）
  policy_runtime.py        ONNX 推理封装
  __init__.py
model/random_getup/
  model_599.pt             ckpt SHA 5aa74d3135621062bdad57b0cc9c3f7e10ae535518973af90ac1bb8e4df3037e
  policy.onnx              ONNX SHA d9c3479f703fb0db4180566a50f4c15db001051a031d0391cfe9c316a907494c
  onnx-parity.json         ckpt↔onnx max|Δ|=2.03e-06
docs/                      action_contract / observation_contract / gate_criteria_and_blindspots /
                           training_sim_asset / runtime_flags / gate / field_evidence /
                           not_applicable / verification_scope
source/                    reference_chain.py（RefController 参考实现）
                           test_chain.py（runtime vs reference max|Δ|=0 + 行为断言）
                           as2w_recovery_control.py（staged_target 等原语）
                           eval_free_pose.py（MuJoCo 评测全套，可直接复跑）
                           launch_command.txt / KEY_SCRIPTS.md
replay/                    chain_tape.npz（趴姿/仰面 2 场景 × 300 拍）
                           make_chain_tape.py / verify_chain_replay.py（0 误差）
                           tape_policy_random_getup.npz / README.md
simulation/results/        fin_real__diag.json / fin_free50__diag.json / fin_singular__diag.json
                           kga_free50__diag.json / kga_singular__diag.json / kga_real__diag.json
simulation/videos/         getup_officialpd3.mp4 / opd_timeline.png（历史对照）
```

> ⚠️ **注意**：`simulation/videos/` 里放的是 historical officialpd 视频；**v1.4 的最新演示视频在 §6.3 的 `videos_v14/`**，
> 未再打包进 zip（zip 保持 43 文件基线，便于 SHA 稳定）。

---

## 2. 权重与策略资产

### 2.1 权威权重（本地/服务器同一文件）

| 权重 | SHA256 | 用途 | 状态 |
|---|---|---|---|
| `model_159.pt` | `bcfd82be4e920b34ab8cd931d7d4422909745602fdec764e09a3efdf4cc3c4cf` | v1.1/v1.2 的 `random_getup` 交付权重（v1.4 之前的唯一交付权重） | 交付 v1.1/v1.2 |
| `4090-hip015-600/model_599.pt` | `5aa74d3135621062bdad57b0cc9c3f7e10ae535518973af90ac1bb8e4df3037e` | **当前最好**：v1.2 实测权重 + v1.4 控制器 | **交付 v1.4** |
| `4090-hip015-600/policy.onnx`（包内） | `d9c3479f703fb0db4180566a50f4c15db001051a031d0391cfe9c316a907494c` | 部署推理 | 交付 v1.4 |

服务器路径（4090）：
```
/root/gpufree-data/as2w-runs/model_159.pt
/root/gpufree-data/as2w-runs/4090-hip015-600/model_599.pt
```

### 2.2 训练 run 目录（全部在 4090 `/root/gpufree-data/as2w-runs/`）

| run | 说明 | 结论 |
|---|---|---|
| `4090-hip015-600/` | hip∓0.15 链（v1.2 链），600 iter，**产出 model_599** | ✅ 当前最好 |
| `4090-hipfirst-600/` `4090-hipfirst-kp200-600/` `4090-hipfirst-v4-600/` | hip-first 链变体 | 实验，未采用 |
| `4090-hip015-kp200-600/` | hip015 + 200/4 增益 | 实验，未采用 |
| `4090-twostage-600/` | 两段式（gather→extend） | 实验，未采用 |
| `4090-hybrid-free10-600/` `4090-hybrid-mild-600/` | hybrid 链 + 加强 free-joint 课程 | ❌ 负结果（任意 11/50、12/50） |
| `4090-hip015-freeinv-600/` | 原生 hip015 链 + free-joint 1.0/难度1.2 | ❌ 负结果（任意 21/50） |
| `4090-dr-friction-800/` | **Isaac Lab 域随机化（重点地面摩擦）**，800 iter | ❌ 负结果（任意 15/50，但真实位姿在 μ0.2/1.1 均 8/8） |
| `4090-supcur-800/` | 仰面课程 | 早期负结果 |
| `model_159.pt`（单文件） | v1.1/v1.2 交付权重 | 交付 v1.1/v1.2 |

> **结论性提醒**：除 `4090-hip015-600` 外，其余 run 均为实验产物，**不得作为当前交付权重**；
> 4 次"续训"全部导致任意姿态退化，原因见 §11.3。

---

## 3. 控制器 / 动作链代码

### 3.1 v1.4（当前，随包交付）

| 文件 | 作用 |
|---|---|
| `runtime/action.py::GetupController` | 5 状态机；策略目标 = 实测 + `0.35×0.42×entry×action`；切换 `up≥0.85 且 h≤0.35 连续 0.2 s`；倒置 `up<−0.20 持续 1.5 s 且 t≥2 s` → kick；≤4 次；tidy 1.3 s；rise 1.5 s |
| `runtime/contract.py` | 全部常量（`KICK_AMP=0.70`、`KICK_TUCK=(1.15,−2.55)`、`KICK_PUSH=(0.30,−2.55)`、`KICK_HOLD=(1.30,−2.20)`、`TIDY_DUR=1.3`、`RISE_DUR=1.5`、`HIP_STAND=∓0.15`、`THIGH_GATHER=1.53`、`CALF_GATHER=−2.40`、`LEG_KP/KD=200/4`、`WHEEL_KP/KD=0/2`） |
| `source/reference_chain.py::RefController` | 与 runtime 同逻辑的独立参考实现（对拍用） |
| `source/test_chain.py` | 三个断言：趴姿→tidy(hip 冻结)→官方站姿；仰面→触发 kick；runtime vs reference `max|Δ|=0` |
| `replay/verify_chain_replay.py` | 回放带对拍（2 场景 × 300 拍，`0.00e+00`） |

### 3.2 v1.2（历史，双策略）

`AS2W_FALLRECOVERY_DUAL_DEPLOY_v1.2_20261201/runtime/`：
`action.py`、`fsm.py`、`contract.py`、`observation.py`、`policy_runtime.py`；
回放：`replay/make_tape.py` + `replay/verify_replay.py`；
文档：`docs/action_contract.md`、`docs/entry_exit.md`、`docs/known_failures.md`、
`docs/FIELD_ANALYSIS_getup1201_20261201.md`、`docs/FIELD_TRIAL_getup1130_20261130.md`。

### 3.3 CPRO C++ 侧（v1.2 补丁，**未在本会话编译验证**）

`06-分析与根因/起身动作顺序-官方对比-20261130/v1.2-patch/`

| 文件 | 作用 |
|---|---|
| `v1.2_preopen_order.patch` | 把 pre-open 顺序改为"趴姿整理（不转 hip）+ gather"，供 C++ 侧套用 |
| `as2w_publish_v12.cpp` | 打补丁后的发布源码快照（278 KB） |
| `test_preopen_order.py` | 顺序单测（Python 侧） |
| `action_v12_python_ref.py` | v1.2 动作链 Python 参考实现 |

> 工具链不在本会话，**未编译、未跑 CTest**。上机前必须按 `AGENTS.md §2.6` 重编译 + 审计。

### 3.4 服务器侧评测控制器

```
/root/as2w/fall-recovery-20261127/sim/eval_free_pose.py     # 评测全家桶（含 v1.4 状态机 + rescue kick + 判据）
/root/as2w/fall-recovery-20261127/sim/selfright_controller.py
```

---

## 4. 训练资产（4090）

### 4.1 训练入口与代码

| 路径 | 说明 |
|---|---|
| `/root/as2w/fall-recovery-20261127/src/train_getup_roll.py` | **主训练脚本**（28 KB）；参数含 `--init-checkpoint`、`--free-joint-frac`、`--free-difficulty`、`--staged-rise`、`--rise-gain/--rise-kd`、`--predictive-guard`、`--packet-loss`、`--overturn-grace-s`、`--w-righting`、`--w-roll-up` |
| 同目录 `train_getup_free.py` / `train_getup_hard.py` / `train_getup_impact.py` / `train_getup_right.py` / `train_getup_supcur.py` / `train_as2w_isaac_getup_*.py` | 历史课程变体 |
| `/root/gpufree-data/Rob2Nav/training/as2w-backup/as2w-current/code/as2w_isaac_flat_env_all.py` | Isaac Lab 环境（FlatEnvironment，场景/动作/观测定义） |
| `.../code/as2w_isaac_robust_env.py` | **域随机化配置**：`robust_config`（profile expanded：轮材料摩擦、base 质量 ±5%、CoM ±1cm、增益 ±10%）+ **本轮新增 `randomize_ground_material`（地面 μs 0.15–1.25 / μd 0.10–1.10 / rest 0–0.25，每 reset 随机）**；原文件备份 `as2w_isaac_robust_env.py.bak` |
| `.../code/as2w_recovery_control.py` | `staged_target` / `latch_handoff` / `recovery_roll_brace` / `stand_integral`（训练/仿真共用的动作链原语） |
| `.../code/as2w_recovery_v2_ext.py` | `sample_free_joint` / `righting_reward` / `command_safety_torch` 等 |
| `.../code/as2w_training_safety.py` | `apply_safety` / `knee_surface_violation` / `stance_violation` |

### 4.2 训练合同（必须与部署一致，`AGENTS.md §1.2`）

```
obs 42 = gyro3 + proj_gravity3 + (q−default)12 + dq12 + prev_action12
act 12 = 腿位置增量 × 0.35（clip ±2）
控制 50 Hz（dt 0.02）
腿 kp200 / kd4；轮 kp0 / kd2（纯阻尼）
默认姿态 hip 0 / thigh 0.8 / calf −1.6；官方站姿 hip ∓0.15 / thigh 0.60 / calf −1.20
链：训练用 hip015（策略原生）；部署/评测用 hybrid（策略+收拢腿+PD 段）
```

### 4.3 训练集 / 课程 bank（服务器 `/root/as2w/fall-recovery-20261127/banks/`）

| 文件 | 用途 |
|---|---|
| `real-fall-bank-v3.json` | 真实跌倒位姿 bank（评测 8 例来源） |
| `singular-bank-20261201.json` | 4 个奇异姿态（仰面 180°/侧折/头朝下/关节贴限位） |
| `field-bank-20261201.json` | 2026-12-01 真机实测姿态 |
| `getup-training-union-deep.json` / `-mixed-settled-281104.json` / `-settled-281104.json` | 训练侧姿态 bank |
| `holdout_free_so3_20261128.json` / `holdout_free_d*.json` / `holdout_free_joint.json` | 任意姿态 holdout（uniform SO(3)、不同难度） |
| `probe_tilt_sweep_left.json` / `tilt_sweep_wide.json` / `hard32-fail.json` | 诊断用 |

本地副本（草稿区，**可清空**）：`_workbench-temp/real-fall-bank-3.json`、`field-bank-20261201.json`、`singular-bank-20261201.json`。

### 4.4 启动脚本样例

| 脚本 | 作用 |
|---|---|
| `_workbench-temp/launch_dr_train.sh` | **DR 摩擦训练**启动脚本（800 iter，hip015 链，free-joint 0.5/难度1.0，seed 20261210） |
| `_workbench-temp/launch_hip015_freeinv.sh` | 原生链仰面加权续训（负结果，留作复现） |
| `_workbench-temp/run_*.sh`（多个） | 评测/调参批跑脚本（kick 幅度、腿组、stuck 触发等） |

> `_workbench-temp/` 是**草稿区**，按 AGENTS §6.1 可随时清空；有复用价值的已提炼到本文与 §6/§7 的正式目录。

---

## 5. 仿真验证资产（MuJoCo）

### 5.1 模型

| 路径 | 说明 |
|---|---|
| `03-仿真sim2sim/仿真证据/sim2sim_Isaac_MuJoCo_对比_20261126/模型文件/as2w_flat.xml` | **评测用 MuJoCo 模型**（本地副本） |
| 服务器：`/root/gpufree-data/Rob2Nav/training/as2w-backup/as2w-current/assets/…/as2w_flat.xml` | 评测实际加载（SHA `bd86aae1d8047a7be67aef8340c1303950f136af5fb5506dfeb451a1c94d0ce2`） |
| 物理参数 | 物理步长 0.00125 × 16 substep；地面摩擦 pitch `.62 .005 .0001`（固定；`AS2W_FRICTION` 可覆盖用于摩擦实验） |

### 5.2 评测入口

| 路径 | 说明 |
|---|---|
| 服务器 `/root/as2w/fall-recovery-20261127/sim/eval_free_pose.py` | **实际评测脚本**（含 v1.4 状态机、rescue、判据、录制） |
| 本地 `_workbench-temp/eval_two_stage.py` + `build_free_pose.py` | 源稿与拼装器（生成 `eval_free_pose.py`） |
| 包内 `source/eval_free_pose.py` | v1.4 包内快照（可直接复跑） |

**评测开关（环境变量）速查**：
`AS2W_CHAIN_ORDER`（legacy/hip_first/hip015/twostage/officialpd/hybrid）、`AS2W_ADAPTIVE`、
`AS2W_ADAPT_SWITCH_H`、`AS2W_ADAPT_TIMEOUT`、`AS2W_STANCE_MIN_H`、`AS2W_STANCE_SETTLE_DQ`、
`AS2W_GUARD_GRACE_S`、`AS2W_RESCUE`、`AS2W_RESCUE_UP/HOLD/AFTER/MAX/SECOND`、`AS2W_KICK_LEGS`、
`AS2W_LEG_KP/KD`、`AS2W_WHEEL_KP/KD`、`AS2W_FRICTION`、`AS2W_RECORD_DIR`（视频）、`AS2W_REC_*`（机位/分辨率）。

### 5.3 证据目录 `03-仿真sim2sim/仿真证据/two-stage-getup-20261130/`

- 约 100 个 `*diagnostic.json` / `*__diag.json`（97 个 `*diagnostic.json` + 4 个 `*__diag.json`）+ 11 组 `videos_*` 目录；
- 每份 diag 的 `rows[]` 含：`ts_passed`、`first_failure`、`stage_end`、`kick_cycles`、`last_height_m`、`end_up`、`max_effort_fraction_of_guard` 等；
- **关键证据（v1.4 相关）**：

| 文件 | 内容 |
|---|---|
| `fin_real__diag.json` / `fin_free50__diag.json` / `fin_singular__diag.json` | 判据修正后：真实 8/8、任意 27/50、奇异 3/4 |
| `kga_free50__diag.json` / `kga_singular__diag.json` / `kga_real__diag.json` | **v1.4 alt kick**：任意 29/50、奇异 3/4、真实 8/8 |
| `dr_*__diag.json`（服务器 evidence2） | DR 模型对照（任意 15/50，未采用） |

### 5.4 视频组（11 组，均在本目录下）

| 目录 | 权重/配置 | 内容 | 出片 |
|---|---|---|---|
| `videos_v14/` | **model_599 + v1.4 全套** | **任意姿态 4 例（旧版失败→v1.4 成功）+ 仰面 180°（kick 6 次）** | 2026-12-02 10:4x |
| `videos_best_rescue/` | model_599 + hybrid + 自适应 + rescue 单 kick(MAX=2) | 任意 4 例 + 奇异 | 2026-12-02 02:2x |
| `videos_upside_down/` | model_599 + rescue 双 kick | 仰面 180° 首次成功 | 2026-12-02 02:4x |
| `videos_singular/` | model_599 + hybrid（固定 1.2 s） | 奇异 4 例（0/4 gate） | 2026-12-01 |
| `videos_v12/` | model_599 + hip015 + gather pre-open | 3 例真实位姿 | 2026-12-01 |
| `videos_v12_free/` | model_599 + hip015 无 pre-open | 任意 4 例成功 | 2026-12-01 |
| `videos_v12_tidy/` | model_599 + 整理三相 pre-open | 3 例 | 2026-12-01 |
| `videos_officialpd/` | 纯脚本官方 PD（策略不参与） | 对照 | 2026-12-01 |
| `videos_twostage/` | `4090-twostage-600/model_599.pt`（另一权重） | 两段式 | 2026-11-30 |
| `videos/` `videos_best/` | **model_159**（旧权重） | 早期 3 例 | 2026-11-30 |

> `videos_v14/README.md` 写明：任意 12 例 **8/12**（旧控制器 4/12）、奇异 **3/4**、t01 有回归。

---

## 6. 分析 / 根因文档（`06-分析与根因/起身动作顺序-官方对比-20261130/`）

### 6.1 核心文档

| 文件 | 内容 |
|---|---|
| `SEQUENCE_ORDER-官方vs我方-20261130.md` | 官方 stand_up 与我们的动作顺序对比（P0 折腿→P1/P2 hip→P3 同伸→hold；腿 200/4） |
| `RETRO-方向错误复盘-20261201.md` | 复盘：hip 外张同时伸 calf 导致髋外翻力矩（用户指出的顺序错误） |
| `FIX_hip_first_chain-20261201.md` | hip-first 链修复方案与三个变体 |
| `ORDER_FIX_THREE_VARIANTS-20261201.md` | `hip_first` / `hip015` / `twostage` 对比结论（hip015 最优） |
| `v1.2_KEY_FINDING_preopen_not_enough.md` | 真机：85/3.2 下 pre-open 不收敛（err 0.2534 → Passive，0 帧策略） |
| `v1.2_preopen_DESIGN_FINAL.md` | 最终 pre-open 设计（趴姿整理、hip 不动） |
| `v1.2_preopen_patch_proposal.md` | C++ 补丁提案（含斜率/时序/失败判据） |
| `v1.2_FIELD_VERIFICATION_PLAN.md` | 真机验证计划（分级、急停、回滚） |
| `FIELD_ANALYSIS_20261201_getup1201.md` | 12-01 真机两次尝试分析（85/3.2 不收敛；200/4 收敛后 4 帧触发 joint_angle 保护） |
| `v1.2_CANDIDATE_VERIFIED-20261201.md` | v1.2 候选验证记录 |
| **`PROGRESS_arbitrary_getup_20261201.md`** | **19 节完整进展 + 全部负结果清单（最重要的一篇）** |

### 6.2 脚本与数据

| 文件 | 作用 |
|---|---|
| `parse_official_getup.py` / `official_sequence.py` / `official_start_detail.py` / `compare_sequence2.py` | 解析官方日志、生成官方时序、对比 |
| `official_standup.npz`（10.4 MB） | 官方 stand_up 原始轨迹 |
| `traj_legacy_t00.json` / `traj_hipfirst_t00.json` / `preopen_traj_legacy_t00.json` / `preopen_traj_official_t00.json` | 各链逐拍轨迹 |
| `sequence_metrics.json` | 时序对比指标 |
| 图：`chain_order_compare.png`、`preopen_order_compare.png`、`sequence_compare.png`、`sim_traj_legacy_vs_hipfirst.png`、`two_stage_plan.png` | 顺序/轨迹对比 |

### 6.3 真机相关（`05-实机数据与现场/`）

| 路径 | 内容 |
|---|---|
| `现场日志/高速日志/ANALYSIS-20261201-1956-f12真机首次试跑.md` | 12-01 f12 真机首次试跑分析 |
| `现场日志/高速日志/log/20261201-195605_laptop_console.log` | 现场控制台日志 |
| `现场日志/高速日志/log/as2w-f12-bare-slew-20261201.zip` | 原始日志包 |
| `现场日志/CPRO部署测试-训练协作/Getup1199_FieldBringup_20261116.zip` | 11-16 起身上机 bringup 记录 |
| `现场日志/CPRO部署测试-训练协作/FixedStand_kp55_kd2_real_robot_20261114.zip` | 11-14 站立实测 |
| v1.2 包内 `docs/FIELD_ANALYSIS_getup1201_20261201.md`、`docs/FIELD_TRIAL_getup1130_20261130.md` | 交付版现场记录 |

**12-01 真机结论（简版）**：构建 `getup1201`（ONNX `d9c3479f` + hip015 链 + gather pre-open）。
第 1 次（85/3.2）pre-open 不收敛 → Passive、0 帧策略；第 2 次（200/4）收敛（hip err 0.1046）→ 4 帧后
`joint_angle_outside_guard`（FL_calf q=−2.7599 接近硬限位）→ 保护停机。
真实趴姿：hip≈[0.59,−0.58,0.59,−0.57]、thigh 1.05、calf −2.76。

---

## 7. 交接 / 状态文档（`00-项目总览/状态与交接/`）

| 文件 | 说明 |
|---|---|
| `AS2W-摔倒恢复双策略交付-20261130.md` | v1.1 双策略交付说明（random_getup + push_retry） |
| `AS2W-任意姿态起身-接续-20261201.md` | 任意姿态起身的接续说明 |
| `AS2W-任意姿态起身-最终结论-20261201.md` | 2026-12-01 版结论（含能力真值与边界） |
| `AS2W-多能力-单策略合并-进展-20261201.md` | 多能力合并进展（含起身章节） |
| `ROADMAP-四能力交付与功能叠加-20261201.md` | 四能力交付路线（起身是其一） |
| `CORE_MEMORY-核心记忆.md` | 跨会话核心记忆（含起身关键结论） |
| `HIP-STATESIGN-FIX-20261201.md` | 髋符号修正（起身命令同样受影响，必读） |
| `00_当前状态-阻塞点-待决策.md` | 全局阻塞点与待决策 |
| `../../AGENTS.md` | 强制工作规则 |

---

## 8. 服务器路径速查（4090）

```
ssh -p 30343 root@183.147.142.40          # 本会话实际使用端口（AGENTS 写 31236，以实测为准）
密码：见 AGENTS.md / 会话记录（勿写入公开文档）

/root/as2w/preflight/isaac-python         # ★ 唯一正确 python 入口
/root/as2w/fall-recovery-20261127/
    sim/eval_free_pose.py                 # 评测
    src/train_getup_roll.py               # 训练
    banks/*.json                          # 姿态 bank
    evidence2/<tag>/mujoco-recovery-diagnostic.json   # 158 个证据目录
    evidence2/video_*/                    # 视频原始帧
/root/gpufree-data/as2w-runs/             # 权重与 run
    model_159.pt / 4090-hip015-600/model_599.pt / 4090-dr-friction-800/model_799.pt
/root/gpufree-data/Rob2Nav/training/as2w-backup/as2w-current/
    code/                                 # Isaac Lab 环境与 DR
    assets/                               # MuJoCo/Isaac 资产
    runs/r290-three-skills/supported-getup-poses.json
```

---

## 9. 复跑命令（v1.4，直接可用）

### 9.1 包自检（本地，任一包目录）
```powershell
cd X:\Items\as2w-ultra\04-部署\交付包\AS2W_GETUP_HYBRID_DEPLOY_20261201
python verify_offline.py          # → 10/10 PASS
python source\test_chain.py       # → ALL CONTROLLER TESTS PASSED
python replay\verify_chain_replay.py  # → REPLAY PASS
```

### 9.2 服务器评测（任意 50 例 + 奇异 + 真实）
```bash
cd /root/as2w/fall-recovery-20261127
P=/root/as2w/fall-recovery-20261127
S=/root/gpufree-data/Rob2Nav/training/as2w-backup/as2w-current
export AS2W_CHAIN_ORDER=hybrid AS2W_ADAPTIVE=1 AS2W_ADAPT_SWITCH_H=0.35 AS2W_ADAPT_TIMEOUT=12
export AS2W_STANCE_MIN_H=0.40 AS2W_STANCE_SETTLE_DQ=1.0 AS2W_GUARD_GRACE_S=1.5
export AS2W_RESCUE=1 AS2W_RESCUE_UP=-0.20 AS2W_RESCUE_HOLD=1.5 AS2W_RESCUE_AFTER=2.0
export AS2W_RESCUE_MAX=4 AS2W_RESCUE_SECOND=kick AS2W_KICK_LEGS=alt
export AS2W_LEG_KP=200 AS2W_LEG_KD=4 AS2W_WHEEL_KP=0 AS2W_WHEEL_KD=2
/root/as2w/preflight/isaac-python sim/eval_free_pose.py \
  "$S/assets" /root/gpufree-data/as2w-runs/4090-hip015-600/model_599.pt \
  "$S/runs/r290-three-skills/supported-getup-poses.json" evidence2/rerun_free50 \
  --seed 7297 --low-support-handoff --predictive-guard --packet-loss 0.02 \
  --free-poses 50 --family free
```
- 奇异 4 例：把 `--free-poses 50 --family free` 换成 `--extra-bank "$P/banks/singular-bank-20261201.json" --family real`
- 真实 8 例：`--extra-bank "$P/banks/real-fall-bank-v3.json" --family real`
- 摩擦实验：加 `AS2W_FRICTION=0.20` 或 `1.10`

### 9.3 训练（DR 摩擦版）
```bash
bash /root/as2w/_wbench/launch_dr_train.sh     # 800 iter，hip015 链，DR 全开（脚本见 §4.4）
```

---

## 10. 资产关系（一条线看懂）

```
① 训练（4090 Isaac Lab）
   train_getup_roll.py + as2w_isaac_flat_env_all.py + as2w_isaac_robust_env.py(DR)
   + banks/*.json（真实跌倒/侧倒/任意姿态课程）
        │  ckpt：4090-hip015-600/model_599.pt
        ▼
② 导出/对拍
   model/parent|random_getup/policy.onnx（d9c3479f…，ckpt 对拍 2.03e-06）
        │
        ▼
③ 控制器（部署侧）
   runtime/action.py::GetupController（righting→kick→tidy→rise→hold）
   + runtime/contract.py 常量 + observation/policy_runtime
        │
        ▼
④ 仿真验收（4090 MuJoCo）
   sim/eval_free_pose.py + assets/as2w_flat.xml + banks/*.json
   → evidence2/<tag>/mujoco-recovery-diagnostic.json（+ 视频）
        │
        ▼
⑤ 证据固化
   本地 03-仿真sim2sim/仿真证据/two-stage-getup-20261130/（diag.json + videos_*）
   分析 06-分析与根因/起身动作顺序-官方对比-20261130/（时序/复盘/负结果）
        │
        ▼
⑥ 交付包
   AS2W_GETUP_HYBRID_v1.4_DEPLOY_20261202.zip（runtime + model + replay + docs + verify）
        │
        ▼
⑦ 真机（待做）
   编译 CPRO（v1.2-patch 顺序补丁）→ 离线审计 → 力矩评估 → 单次低风险验证
```

---

## 11. 关键不变量与能力边界（引用前必看）

### 11.1 合同
- 观测 42 / 动作 12 / `action_scale=0.35` / 50 Hz / 腿 **200/4** / 轮 **0/2**；
- 目标全程 clip `(lo+0.06, hi−0.06)`；
- 训练链 `hip015`，部署链 `hybrid` —— **这是当前最大隐患来源**（见 §11.3）。

### 11.2 能力真值（不得夸大）
| 场景 | 结果 |
|---|---|
| 真实跌倒位姿 8 例 | **8/8** |
| 任意姿态（uniform SO(3)）50 例 | **29/50 = 58% gate、33/50 = 66% 物理站立** |
| 奇异姿态 4 例 | **3/4 gate、4/4 物理**（含仰面 180°、关节贴限位） |
| 真机 | **v1.4 未验证**；v1.2 上机失败（原因已定位，见 §6.3） |

### 11.3 负结果清单（避免重复投入）
| # | 尝试 | 结果 |
|---|---|---|
| 1 | hybrid 链续训 free-joint 1.0/难度1.2 | 任意 11/50 ❌ |
| 2 | hybrid 链续训 0.7/1.0 | 任意 12/50 ❌ |
| 3 | 原生 hip015 续训 1.0/1.2 | 任意 21/50 ❌ |
| 4 | DR（地面摩擦 0.15–1.25 等）续训 800 | 任意 15/50 ❌（但真实位姿 μ0.2/0.62/1.1 全 8/8） |
| 5 | kick 幅度 0.90 | 23/50 ❌ |
| 6 | kick 前收腿 prep 0.4 s | 23/50 ❌ |
| 7 | 更早触发（HOLD 1.0 / AFTER 1.5） | 15–16/50 ❌ |
| 8 | 第二原语 rock（hip 摆动） | 15/50 ❌ |
| 9 | 极端关节整体回中 | 更差 ❌ |
| 10 | portfolio：卡住后切 hip015 链重试 | 27/50（持平）❌ |
| 11 | stuck 触发（3 s 内 up 峰值<0.5 即救） | 24/50 ❌ |
| 12 | MAX=6 / HOLD=2.0 | 29/50 / 28/50 ❌ |
| ✅ | **MAX 2→4** | 54%→56% |
| ✅ | **kick 前后腿组交替（alt）** | 56%→58% |

**结论**：参数/原语已挖尽；四次续训全部退化，指向 **训练链（hip015）与部署链（hybrid）不一致**。
后续若重训，必须让训练也走 hybrid 链，或从零训练专用"翻正策略"。

### 11.4 未验证项（上车前必查）
1. v1.4 **未上真机**；
2. kick 原语力矩已达命令限幅（`max_effort_fraction_of_guard=0.611`），真实力矩峰值需台架评估；
3. 地面摩擦扫描仅做了 μ∈{0.20,0.62,1.10} 三点 × 8 例；
4. CPRO C++ 补丁未编译、未跑 CTest；
5. 电机侧力矩/速率限、腿间机械干涉、轮被动阻力未建模。

---

## 12. 维护约定

1. **只读/权威**：`X:\Items\as2w` 原备份不动；本资料库按 `AGENTS.md §6` 目录职责放置。
2. **草稿**：`_workbench-temp/` 可随时清空；有价值内容必须先提炼成 md 再清。
3. **服务器 evidence2 有 158 个目录**：只有关键证据（fin_/kga_/dr_/video_）复制到本地，其余按需取。
4. **SHA**：交付包改动后必须重算 `SHA256SUMS.txt` 与外档 `.sha256`，并解压复验。
5. **引用**：任何"仿真通过"结论必须同时写场景（bank+seed）、配置（链/增益/开关）、判据版本
   （v1.4 的 stance-settle + guard-grace 判据），否则视为未验收。
6. **本次文档生成时间**：2026-12-02 13:5x；对应代码/包状态见各目录 `LastWriteTime`。

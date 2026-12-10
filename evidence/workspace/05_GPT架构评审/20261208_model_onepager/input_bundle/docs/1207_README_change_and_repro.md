# 1207 四合一归档（踏步行走 + 起身行走 + 落地 + 四足站定）——策略1 换 V9-14000、起身稳定后 1 s 衔接滑行

> **用途**：复现 2026-12-07 的四合一配置：策略1 由 b14000 换成 **risev914000（V9-14000，53 obs，带航向补偿）**，起身完成后 **1 s** 自动切回 glide-26000 滑行；策略2/3/4 与状态机拓扑不变。
> **归档日期**：2026-12-07　**归档人**：DSH agent（lead）　**纪律**：本归档只读（除新增说明外不改）。
> **基座**：`交付包/1207_平地行走`（= 1203 归档源码 + 策略4 fsall16_kd1）。
> **状态**：离线 x86/ARM64 CTest **8/8**、offline audit **rc=0**、CPRO 安装完成、只读 DryRun **FIELD_RC=0**。**真机运动尚未进行。**

---

## 1. 一句话说明

一个二进制、一条会话、四个策略；相对 1203 revE 只有 **3 处改动**：

```
策略1 起身   b14000(V6.6, 57 obs)  ->  risev914000(V9-14000, 53 obs, BY-LEG + Pol2Cfg,
                                        前轮动作 mask 12/13, 内建 glide_command 航向补偿环)
策略1 包线   零命令                 ->  0.8 / 0 / 0.8（交付侧硬校验 0.30 -> 0.80）
衔接延时     起身稳定后 2 s          ->  起身稳定后 1 s 切 glide-26000
```

策略2 滑行（glide-26000）、策略3 落地（19a.10-31800）、策略4 踏步（fsall16_kd1，1.6/0.6/1.6）逐字节不变；
A/B/start/Y/X 按键链、保护表、门限、900 s 会话兜底全部不变。

## 2. 版本表（复现前先对 SHA）

| 项 | 值 |
|---|---|
| 交付名 / CPRO deploy 名 | `v66glideland_fsall16` |
| **ARM64 二进制** | `01_部署件/as2w_v66glideland_fsall16_factory_publish`<br>**`1f2b661951529aa9…`**（3 313 400 B，2026-12-07 轮 kd 修正后） |
| 回滚二进制（1207 原版，策略1=b14000） | `04_回滚件/as2w_四合一_b14000起身_20261207`（3 288 016 B） |
| 源码整包 | `01_部署件/cpp_deploy-as2w_1207rise914.tar.gz`（16 808 646 B，339 文件） |
| 构建目标/宏 | `AS2W_V66GLIDELAND_FSALL16=ON` → 派生 `AS2W_POLICY_V66GLIDELAND` + `AS2W_POLICY_FLATSTEP_COEXIST`（**绝不定义** `AS2W_POLICY_FLATSTEP`）<br>另加 `AS2W_B14000_ZERO_B_TRIAL=1 AS2W_ENABLE_POLICY_ZERO_B_TRIAL=1 AS2W_FACTORY_STAND_CONTRACT=1` |
| 策略1 | `models_risev914000/deploy.yaml` `ff9d1f7d…`（**0.8/0/0.8**）、`policy.onnx` `c3e841cb…` |
| 策略2 | `models_glide/`（glide_26000，`d6d9cc4c…` / `227a4138…`） |
| 策略3 | `models_land/`（19a.10-31800，`8a063e3f…` / `b64f4626…`，腿 40/1） |
| 策略4 | `models_fsall16_kd1/`（`0a2af185…` / `b894f79d…`，腿 55/2、轮 0/1.0、包线 1.6/0.6/1.6） |
| A 磁带 / 电机映射 | `models_factorystand/stand_trajectory_official.csv` `c1977317…` / `config/r152_measured.map` `80a48659…` |
| 会话/试验脚本 | `tools/run_v66glideland_fsall16_field_session.sh` `c8849f5b…`、`…_trial.sh` |

## 3. 变更与合同偏差（全部需知情）

| 项 | 1203 revE | 本版 | 说明 |
|---|---|---|---|
| 策略1 权重 | b14000 | **risev914000** | 53 obs / 16 act、BY-LEG + `Pol2Cfg`、前轮动作 mask 12/13 |
| 策略1 包线 | 0（非零即 disarm） | **0.8 / 0 / 0.8** | 交付原件只允许 ≤0.30；本版把交付侧 `load_config` 上限改到 **0.80**（**交付合同变更**） |
| 衔接延时 | 2 s | **1 s** | `kAutoGlideSeconds = 1.f`（含 audit 断言同步） |
| **策略1 轮 kd** | 0.5（FSM 写死覆盖） | **1.0（跟随 `active_policy::WheelKd`）** | 交付合同就是 1.0；旧覆盖来自 1203 b14000 的历史值 |
| 策略2 轮 kd | 字面量 .5f | `glide_policy::WheelKd`（值不变 0.5） | 只换成跟随合同，行为不变 |
| 策略1 命令 | 状态机恒喂 `{}` | 同 | 包线虽开到 0.8，**运行期仍是零指令**；`glide_command` 环会自行进入 heading-hold |
| 审计断言 | 按 b14000 写 | 3 条改为本版合同 | ① 腿目标 `clamp(0.25a+bias, URDF)`；② 命令通道双向（包线内必须 active、越界/vy 必须 disarm，探测值 .81）；③ 起身改为"有界包线"而非"零命令" |
| 策略4 轮速保护 | 15/20 rad/s | **30/40 rad/s** | 1.6 m/s 需要 ~21 rad/s；**仅踏步表**放宽（基础表 `kFieldSafety` 15/20 未动），审计 pin 同步 |
| 策略4 vy 上限 | CLI 校验 .45 | **.60** | 与模型合同一致（`vy_limit > .60f` 才报错） |

## 4. 四个策略增益总表

| 策略 | 状态 | 键 | 腿 kp/kd | 轮 kp/kd | 包线 |
|---|---|---|---|---|---|
| 1 双足起身 | `PolicyRise` | B | 40/1 | 0/1.0 | 0.8 / 0 / 0.8（运行期零命令） |
| 2 双足滑行 | `PolicyWalk` | 自动 1 s | 25/0.8 | 0/0.5 | vx 0.30–0.50 / wz 0.5 |
| 3 落地 | `PolicyLand` | Y | 40/1 | 0/1 | ≤10 s |
| 4 平地踏步 | `FlatstepWalk` | start | 55/2 | 0/1.0 | 1.6 / 0.6 / 1.6，轮速 warn30/hard40 |

## 5. 复现步骤

```bash
# CPRO
V=/root/as2w_deploy_vendor/v66rise914_fsall16
mkdir -p "$V" && cd "$V" && tar -xzf cpp_deploy-as2w_1207rise914.tar.gz
cmake -S tree -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON \
  -DAS2W_V66GLIDELAND_FSALL16=ON -DONNXRUNTIME_ROOT=/root/ort122 \
  -DCMAKE_PREFIX_PATH=/root/unitree_sdk2_install
cmake --build build --parallel 12          # 全量，否则 ctest 1-7 会 Not Run
ctest --test-dir build --output-on-failure # 期望 8/8
```
audit 与 Supreme 见 `02_判定与对照/audit_canonical.txt`。

## 6. 上机阶梯（真机未做，需逐级同意）

`A 站定 → B（起身，1.0–1.2 s 到后仰）→ 稳定 1 s → 自动切 glide → Y 落地 → start 踏步`

- B 之后**手不要碰杆**，滑行是全自动衔接；
- 踏步首场包线用 1.6/0.6/1.6 前，建议先 1/4 杆量；
- 异常一律 **X**（Ctrl+C 不是运动急停）。

## 7. 回滚

```
deploy.txt 第 1 行:  v66glideland_fsall16      （本版，策略1=risev914000）
             ->  v66glideland_flatstep_factory （1203 revE；二进制/模型在 04_回滚件 与 canonical build-v66glideland-flatstep-factory）
             ->  用 04_回滚件/as2w_四合一_b14000起身_20261207 覆盖
                 build-v66glideland-fsall16/…/as2w_v66glideland_fsall16_factory_publish
                 + 把 models_risev914000 换回 models_b14000 的 yaml（deploy.txt 不变）
```

## 8. 未决/风险

1. **真机运动未做**——本归档只到 dry-run（`FIELD_RC=0`）。
2. 策略1 包线 0.8 与交付原件 0.30 不一致（交付合同变更，已在上表登记）。
3. 策略4 轮速保护放宽到 30/40、vy 上限放宽到 0.6，均为部署侧改动，需知情。
4. `risev914000` 的 `glide_command` 环在起身段会自行 heading-hold（喂给模型的 `wz` 可能非零，量级 ≤0.2 rad/s），与"零命令"不完全等价。
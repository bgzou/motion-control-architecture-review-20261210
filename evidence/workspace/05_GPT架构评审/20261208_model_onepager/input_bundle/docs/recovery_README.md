# 摔倒恢复（Fall Recovery / Getup）服务器全量归档 · 2026-12-02

> **入口文档。** 与同目录《[摔倒恢复-全部资产索引-20261202.md](<摔倒恢复-全部资产索引-20261202.md>)》配合使用：
> 索引回答「每个文件是干什么的、哪些数字可信」；本文回答「从服务器哪个路径来、归档到哪、怎么复跑、为什么有些东西不在」。

---

## 1. 一句话

把训练服务器 `183.147.142.40:30343` 上「摔倒恢复 / 起身」这条线的**训练、sim2sim 评测、部署导出、环境入口**四类文件全部取回，
共 **2480 个文件 / 636.3 MB**，按生命周期分四层归档，并逐文件做 SHA256 校验（**2480/2480 通过**）。

归档时点：**2026-12-02 15:2x（服务器时间）**。此后服务器上新增的 run / 证据不在本归档内。

---

## 2. 来源 → 归档 映射（12 个来源源目录）

| 归档位置 | 服务器源路径 | 文件数 | 大小 |
|---|---|---|---|
| `01-训练/src-训练脚本/` | `/root/as2w/fall-recovery-20261127/src` | 14 | 0.3 MB |
| `01-训练/banks-姿态与课程/` | `/root/as2w/fall-recovery-20261127/banks` | 22 | 1.2 MB |
| `01-训练/wbench-跑批脚本/` | `/root/as2w/_wbench`（**减去** `v12export`） | 73 | 0.4 MB |
| `01-训练/runs-训练运行/` | `/root/gpufree-data/as2w-runs`（**减去** `planar_*`、`as2w-step-g3`） | 395 | 317 MB |
| `01-训练/isaac-current-训练根/as2w-current/` | `/root/gpufree-data/Rob2Nav/training/as2w-backup/as2w-current`（`code/` `assets/` `runs/` 三级原样保留） | 1145 | 117.7 MB |
| `01-训练/isaac-usd资产/` | `/root/as2w/assets` | 9 | 11.2 MB |
| `02-评测与sim2sim/sim-评测入口/` | `/root/as2w/fall-recovery-20261127/sim` | 2 | 0.1 MB |
| `02-评测与sim2sim/evidence2-评测证据/` | `/root/as2w/fall-recovery-20261127/evidence2` | 739 | 127.4 MB |
| `02-评测与sim2sim/sim-辅助图像与日志/` | `/root/as2w/fall-recovery-20261127/_wbench` | 14 | 0.4 MB |
| `02-评测与sim2sim/eval-migrate-评测迁移包/` | `/root/gpufree-data/as2w-eval-migrate` | 62 | 60.0 MB |
| `03-部署/onnx-导出与对拍/` | `/root/as2w/_wbench/v12export` | 4 | 0.5 MB |
| `04-环境/preflight-isaac-python入口/` | `/root/as2w/preflight` | 1 | 0.003 MB |

每个归档目录内都有 `_来源-SOURCE.txt`，写明**该目录的源路径、文件数、大小、内容说明**，可脱离本文独立阅读。

---

## 3. 目录结构

```
摔倒恢复20261202/
├─ README-归档说明.md                          ← 本文
├─ 摔倒恢复-全部资产索引-20261202.md            ← 原有索引，未改动
├─ 00-清单与校验/
│   ├─ MANIFEST.tsv                            ← 2480 行：相对路径 / 字节数 / SHA256（制表符分隔）
│   ├─ SHA256SUMS.txt                          ← 标准 sha256sum 格式，可 `sha256sum -c`
│   └─ 服务器来源与排除说明.md                  ← 审计记录：完整来源/排除理由/校验过程
├─ 01-训练/
│   ├─ src-训练脚本/              14   train_getup_roll.py 及 5 个课程变体 + recovery 模块
│   ├─ banks-姿态与课程/          22   real-fall / singular / field / holdout_free_* 等 bank
│   ├─ wbench-跑批脚本/           73   launch_*.sh / run_*.sh / record_*.sh / make_*.sh
│   ├─ runs-训练运行/            395   15 个 4090 run + 日志 + 3 个散权重
│   │   ├─ 4090-hip015-600/            ★ 当前最好：model_0 … model_599 全量 ckpt
│   │   ├─ 4090-hip015-600.log
│   │   ├─ 4090-hip015-kp200-600/  …  其余 13 个实验 run（负结果也保留）
│   │   ├─ smoke4090/
│   │   └─ model_159.pt / model_325.pt / model_825.pt + 50 余个评测日志
│   ├─ isaac-current-训练根/
│   │   └─ as2w-current/              ← 三级结构与服务器一致
│   │       ├─ code/          213     Isaac Lab 环境 / 域随机化 / recovery_control / training_safety
│   │       ├─ assets/         52     MuJoCo as2w_flat.xml、official-model URDF+STL、fall-recovery-contract.json
│   │       └─ runs/r290-three-skills/  880   早期起身评测（含 onnx-diagnostic/getup-* 的 policy.onnx）
│   └─ isaac-usd资产/             9   as2w.usda + payloads（Isaac 场景资产）
├─ 02-评测与sim2sim/
│   ├─ sim-评测入口/              2   eval_free_pose.py(1253 行) + selfright_controller.py(345 行)
│   ├─ evidence2-评测证据/      739   158 个评测目录 + 16 组 video_* 原始帧
│   ├─ sim-辅助图像与日志/       14   拼图 png + rec_*.sh/log
│   └─ eval-migrate-评测迁移包/  62   自包含包：eval_free_pose.py + model_159.pt + runtime/ + assets/
├─ 03-部署/
│   └─ onnx-导出与对拍/           4   out/policy.onnx（d9c3479f…）、onnx-parity.json、导出脚本、回放带
└─ 04-环境/
    └─ preflight-isaac-python入口/ 1   /root/as2w/preflight/isaac-python
```

---

## 4. 与《全部资产索引》的对应关系

| 索引章节 | 归档落点 |
|---|---|
| §2.1 权威权重（`model_159.pt`、`4090-hip015-600/model_599.pt`、包内 `policy.onnx`） | `01-训练/runs-训练运行/` + `03-部署/onnx-导出与对拍/out/policy.onnx` |
| §2.2 训练 run 目录（16 个 run） | `01-训练/runs-训练运行/`（15 个 run + `smoke4090`） |
| §3.4 服务器侧评测控制器 | `02-评测与sim2sim/sim-评测入口/` |
| §4.1 训练入口与代码 | `01-训练/src-训练脚本/` + `01-训练/isaac-current-训练根/as2w-current/code/` |
| §4.2 训练合同（obs42/act12/200-4/0-2） | 同上 `as2w_recovery_control.py`、`as2w_isaac_flat_env_all.py`、`as2w_isaac_robust_env.py` |
| §4.3 训练集 / 课程 bank | `01-训练/banks-姿态与课程/` |
| §4.4 启动脚本样例（`launch_dr_train.sh` 等） | `01-训练/wbench-跑批脚本/` |
| §5.1 MuJoCo 模型 / 物理参数 | `01-训练/isaac-current-训练根/as2w-current/assets/local-step-diagnostic/as2w_flat.xml` |
| §5.2 评测入口 + 环境变量开关 | `02-评测与sim2sim/sim-评测入口/eval_free_pose.py` |
| §5.3 证据目录（`fin_*` / `kga_*` / `dr_*`） | `02-评测与sim2sim/evidence2-评测证据/<tag>/mujoco-recovery-diagnostic.json` |
| §5.4 视频组 | `02-评测与sim2sim/evidence2-评测证据/video_*/` |
| §8 服务器路径速查 | 全部已落地（见 §2 映射表） |

> **索引里描述、但不在本服务器上、因此不在本归档的物品**（只列出来免得白找）：
> - §1 交付包 `AS2W_GETUP_HYBRID_v1.4_DEPLOY_20261202.zip`、`AS2W_FALLRECOVERY_DUAL_DEPLOY_v1.2_*.zip` 等 → 在本机仓库 `04-部署/交付包/`；
> - §3.3 CPRO C++ 侧 `v1.2-patch/`（`as2w_publish_v12.cpp`、`v1.2_preopen_order.patch`）→ 在本机 `06-分析与根因/起身动作顺序-官方对比-20261130/v1.2-patch/`；
> - §6 分析/根因文档、§7 交接文档 → 本机 `06-分析与根因/`、`00-项目总览/状态与交接/`。
>
> 本归档**只含服务器侧文件**；上述本机产物请按索引路径就地取用。

---

## 5. 关键 SHA256（已与索引逐条核对一致）

| 归档内路径 | SHA256 | 索引出处 |
|---|---|---|
| `01-训练/runs-训练运行/4090-hip015-600/model_599.pt` | `5aa74d3135621062bdad57b0cc9c3f7e10ae535518973af90ac1bb8e4df3037e` | §2.1 ✅ |
| `01-训练/runs-训练运行/model_159.pt` | `bcfd82be4e920b34ab8cd931d7d4422909745602fdec764e09a3efdf4cc3c4cf` | §2.1 ✅ |
| `03-部署/onnx-导出与对拍/out/policy.onnx` | `d9c3479f703fb0db4180566a50f4c15db001051a031d0391cfe9c316a907494c` | §2.1 ✅（与 v1.4 包内同一 ONNX） |
| `01-训练/isaac-current-训练根/as2w-current/assets/local-step-diagnostic/as2w_flat.xml` | `bd86aae1d8047a7be67aef8340c1303950f136af5fb5506dfeb451a1c94d0ce2` | §5.1 ✅ |
| `02-评测与sim2sim/sim-评测入口/eval_free_pose.py` | `6712ce9047a93140ad99aac2d7cf2cc0dfd66425e36debc1d150e90159ba491c` | 索引未给 SHA，本次记录（服务器现版 1253 行；`eval-migrate` 内另有一份迁移时版本，SHA 不同，属正常） |
| `02-评测与sim2sim/eval-migrate-评测迁移包/model_159.pt` | `bcfd82be…`（同上） | §2.1 ✅ |

---

## 6. 从归档直接复跑

以下命令在**服务器或任意 Linux 机器**上执行，把 `ROOT` 指向归档解压位置即可（不再是原始 `/root/...` 绝对路径）。

```bash
ROOT=/path/to/摔倒恢复20261202
S="$ROOT/01-训练/isaac-current-训练根/as2w-current"
P="$ROOT/02-评测与sim2sim"

export AS2W_CHAIN_ORDER=hybrid AS2W_ADAPTIVE=1 AS2W_ADAPT_SWITCH_H=0.35 AS2W_ADAPT_TIMEOUT=12
export AS2W_STANCE_MIN_H=0.40 AS2W_STANCE_SETTLE_DQ=1.0 AS2W_GUARD_GRACE_S=1.5
export AS2W_RESCUE=1 AS2W_RESCUE_UP=-0.20 AS2W_RESCUE_HOLD=1.5 AS2W_RESCUE_AFTER=2.0
export AS2W_RESCUE_MAX=4 AS2W_RESCUE_SECOND=kick AS2W_KICK_LEGS=alt
export AS2W_LEG_KP=200 AS2W_LEG_KD=4 AS2W_WHEEL_KP=0 AS2W_WHEEL_KD=2

# ① 任意姿态 50 例（v1.4 合同 → 期望 29/50 gate）
/root/as2w/preflight/isaac-python "$P/sim-评测入口/eval_free_pose.py" \
  "$S/assets" "$ROOT/01-训练/runs-训练运行/4090-hip015-600/model_599.pt" \
  "$S/runs/r290-three-skills/supported-getup-poses.json" /tmp/rerun_free50 \
  --seed 7297 --low-support-handoff --predictive-guard --packet-loss 0.02 \
  --free-poses 50 --family free

# ② 奇异 4 例
/root/as2w/preflight/isaac-python "$P/sim-评测入口/eval_free_pose.py" \
  "$S/assets" "$ROOT/01-训练/runs-训练运行/4090-hip015-600/model_599.pt" \
  "$S/runs/r290-three-skills/supported-getup-poses.json" /tmp/rerun_singular \
  --seed 7297 --low-support-handoff --predictive-guard --packet-loss 0.02 \
  --extra-bank "$ROOT/01-训练/banks-姿态与课程/singular-bank-20261201.json" --family real

# ③ 真实跌倒 8 例（把 --extra-bank 换成 real-fall-bank-v3.json）
# ④ 摩擦实验：再加 AS2W_FRICTION=0.20 或 1.10
```

> 复跑前先看索引 §11.1 的合同与 §11.4 的未验证项：`训练链 hip015 / 部署链 hybrid 不一致` 是当前最大隐患来源，
> 任何"仿真通过"结论必须写清 **bank + seed + 链/增益/开关 + 判据版本**。

**重新导出 ONNX**（得到 `d9c3479f…` 那只）：

```bash
cd "$ROOT/03-部署/onnx-导出与对拍"
/root/as2w/preflight/isaac-python export_recovery_onnx.py \
  --checkpoint "$ROOT/01-训练/runs-训练运行/4090-hip015-600/model_599.pt" \
  --out out/ --observations tape_policy_random_getup.npz
```

> 参数名是 `--checkpoint`（不是 `--ckpt`），`--observations` 指向含 `obs` 列的 npz；不给则用随机输入并在
> `onnx-parity.json` 里标 `diagnostic_random_input`。脚本自带对拍，误差 >1e-4 直接失败退出。

**关于 ONNX 的分布（容易被误解，特意写清）**

归档内共 **60 个 `.onnx`**：**45 个是服务器原有文件** + **15 个是 2026-12-02 归档时补导的派生件**（单独存放，见下）。

| 类别 | 数量 | 位置 / 说明 |
|---|---|---|
| 当前交付 ONNX（服务器原有） | **1** | `03-部署/onnx-导出与对拍/out/policy.onnx` = `d9c3479f…`，由 `4090-hip015-600/model_599.pt` 导出 |
| 早期起身 ONNX（服务器原有，R290 时代） | **13** | `01-训练/isaac-current-训练根/as2w-current/runs/r290-three-skills/onnx-diagnostic/getup-*/policy.onnx` |
| 同目录其它能力线 ONNX（服务器原有） | 31 | `rolling-*`(10) / `stepping-*`(20) / `stairs-*`(1)，随 `as2w-current` 整树收入，**不是起身线** |
| **补导派生件（本机生成，非服务器文件）** | **15** | `03-部署/onnx-导出与对拍/各训练run导出/<run>/` — 15 个 run 各一只，见该目录 `README-补导说明.md` |

**为什么 4090 那 15 个 run 原本只有 1 只**：服务器上 ONNX 是「交付前单独导出一次」的产物，不是训练常规输出。
`4090-hip015-600` 有 25 个 ckpt（`model_0`…`model_599`），只有 `model_599` 导出过；其余 14 个 run
（各 13–33 个 ckpt：hip015-kp200 / hip015-freeinv / hipfirst×3 / twostage / supcur / impact / hardmix /
hybrid×2 / dr-friction / drsmoke / smoke）**在服务器上一个 ONNX 都没有**——这是原始状态，不是归档漏了。

**补导件的处理方式**：为便于横向对比/复现各 run 的部署格式，已按用户要求在 2026-12-02 归档时**补导**了
15 个 run 的**最终 ckpt**，全部放在 `03-部署/onnx-导出与对拍/各训练run导出/`，并**与原始快照严格隔离**：

- 不写入 `00-清单与校验/MANIFEST.tsv`（该清单仍然只记 2480 个服务器文件，保持"归档 = 服务器快照"的语义）；
- 该目录自带 `README-补导说明.md` 说明来源与生成方式、`SUMMARY.tsv`（ckpt / SHA / 对拍误差）、
  `DERIVED-SHA256SUMS.txt`（该目录 32 个文件的校验）；
- 每个 run 目录内仍是标准三件套形态：`policy.onnx` + `onnx-parity.json`；
- **自校验证据**：用同一链路重导 `4090-hip015-600/model_599.pt` 得到 `d9c3479f703f…`，与服务器原样交付的那只**逐字节相同**，
  说明补导链路是确定性的、可信的。

> ⚠️ 补导件只在归档内做过 ONNX↔ckpt 对拍，**没有任何仿真/真机验收**；除 `4090-hip015-600` 外，其余多数 run
> 在索引 §11.3 里是**负结果**，不能因为"有 ONNX"就当作可用策略。

单只现导（想导别的 ckpt 时）：

```bash
/root/as2w/preflight/isaac-python export_recovery_onnx.py \
  --checkpoint "$ROOT/01-训练/runs-训练运行/4090-twostage-600/model_599.pt" \
  --out /tmp/twostage_onnx \
  --observations "$ROOT/03-部署/onnx-导出与对拍/tape_policy_random_getup.npz"
```

**继续训练**：入口 `01-训练/src-训练脚本/train_getup_roll.py`，配套 `01-训练/wbench-跑批脚本/launch_*.sh`；
环境代码在 `01-训练/isaac-current-训练根/as2w-current/code/`（`AS2W_CHAIN_ORDER`、`--free-joint-frac`、`--init-checkpoint` 等参数见索引 §4.1）。

---

## 7. 归档时做过的规整（只改名/分层，**未改任何文件内容**）

| 动作 | 说明 |
|---|---|
| 剔除字节码与环境 | `__pycache__/`、`*.pyc`、`.git/`、`.ipynb_checkpoints/`、venv/site-packages 均不入档 |
| 目录分层与重命名 | 12 个源目录 → 4 个一级分类、12 个语义化子目录名（如 `src` → `src-训练脚本`），内容原样 |
| `v12export` 移位 | 原 `/root/as2w/_wbench/v12export` 内容整体放到 `03-部署/onnx-导出与对拍/`；`wbench-跑批脚本/` 中不再保留副本（同一份文件，未复制两份） |
| 1 个文件名修复 | 服务器上存在 `friction_sweep.log\r\r`（文件名含两个 CR，0 字节，某脚本 CRLF 写名所致，Windows 无法创建），归档为 `friction_sweep.log%0D%0D`，**内容与 SHA 不变**（空文件） |
| 未合并/未裁剪 | `evidence2` **158 个目录全量**收（索引建议只挑关键证据，这里按「全相关文件」要求全收）；`eval-migrate/assets` 与 `as2w-current/assets` 逐字节相同但**两份都留**，以保持 `eval-migrate` 可独立运行 |
| 补导派生件**单独隔离** | 2026-12-02 按用户要求补导 15 个 run 的 ONNX，全部放 `03-部署/onnx-导出与对拍/各训练run导出/`，**不混入原始快照、不写入 MANIFEST**；该目录自带 `README-补导说明.md` + `SUMMARY.tsv` + `DERIVED-SHA256SUMS.txt` |

---

## 8. 校验方法与结论

1. 服务器端生成 `MANIFEST.tsv`（2480 行 = 相对路径 / 字节数 / SHA256），与打包时的排除规则**同源**；
2. 逐个 tar 包取回后解包到目标结构；
3. 本地逐文件重算 SHA256 并对齐字节数，与 `MANIFEST.tsv` 比对。

结果：**2480 / 2480 全部一致（0 缺失、0 大小不符、0 SHA 不符），合计 636.3 MB**。
并用**两套独立工具**各验一遍（PowerShell `Get-FileHash` 与 Git Bash `sha256sum -c`），都是 2480/2480。

复核命令（任选其一，在归档根目录执行）：

```bash
# ① Git Bash / WSL / Linux
cd "/d/Projects/Athena/运动控制/Collie/策略训练归档/摔倒恢复20261202"
sha256sum -c "00-清单与校验/SHA256SUMS.txt" | grep -v ': OK$'   # 无输出 = 全部通过
```

```powershell
# ② Windows PowerShell（本机原生）
cd "<LOCAL_ROOT>\策略训练归档\摔倒恢复20261202"
$bad = 0
foreach ($ln in Get-Content "00-清单与校验\MANIFEST.tsv" -Encoding UTF8) {
  if (-not $ln) { continue }
  $p = $ln.Split("`t"); $f = Join-Path $PWD ($p[0] -replace '/','\')
  if (-not (Test-Path -LiteralPath $f)) { "MISSING $($p[0])"; $bad++ }
  elseif ((Get-Item -LiteralPath $f).Length -ne [int64]$p[1]) { "SIZE $($p[0])"; $bad++ }
  elseif ((Get-FileHash -LiteralPath $f -Algorithm SHA256).Hash.ToLower() -ne $p[2]) { "SHA $($p[0])"; $bad++ }
}
"mismatch: $bad"      # 期望 0
```

> 两个清单文件均为 **UTF-8（无 BOM）、`SHA256SUMS.txt` 用 LF 换行**，可直接在 Linux 上使用。
> `MANIFEST.tsv`、`SHA256SUMS.txt`、本文、索引、12 个 `_来源-SOURCE.txt` 是归档自身的元数据，不在清单内（清单只记服务器文件）。
>
> **补导派生件**（`03-部署/onnx-导出与对拍/各训练run导出/`，33 个文件：15 onnx + 15 parity + 3 说明/清单）也**不在** `MANIFEST.tsv` 内——它们服务器上本来没有。
> 该目录用自己的 `DERIVED-SHA256SUMS.txt` 校验（31 个文件，已验通过）：
> ```bash
> cd "03-部署/onnx-导出与对拍/各训练run导出" && sha256sum -c DERIVED-SHA256SUMS.txt
> ```
> 所以「不在 MANIFEST 里」不等于缺文件：原始快照 2480 件 + 元数据 + 派生件 33 件，三者互不混淆。

---

## 9. 刻意未归档（服务器上存在但与起身线无关 / 属重复快照）

详见 `00-清单与校验/服务器来源与排除说明.md`（含逐条证据）。摘要：

- `/root/gpufree-data/as2w-migrate-small/` — 旧迁移包，**逐字节核对确认全部重复或更旧**：其 `as2w-current-runs` 与 `as2w-current/runs` 完全一致（880 文件 SHA 全同）；`code/` 是旧版（其中 `as2w_isaac_robust_env.py` 等同现版 `.bak`，`as2w_recovery_control.py` SHA 更旧）；`src/` 少 2 个文件且 `train_getup_roll.py` 为旧版；`banks/` 是 17/22 子集。
- `as2w-runs/planar_v2_*`、`planar_v3_*`、`as2w-step-g3`、`v2_video_stage_20261125` — planar/行走线（`run.json` 的 `resume` 指向 `/root/planar_v2_parents/…`）。
- `/root/as2w/retrain-planar-v2-20261124`、`-v3`、`/root/official_walk.npz`、`/root/as2w_rise63_replay` — 行走 / RISE63 线。
- `/root/as2w/mujoco-sim2sim-20261121` — 只有一个悬空符号链接，无实体文件。
- `as2w-bank-20261127`、`as2w-bank-video-20261127`、`as2w-flips`、`as2w-fast-20261127`、`as2w-limit-20261127`、`as2w-robotlab`、`as2w-strict-work`、`as2w-v70-20261201`、`as2w-cpro` — 其他能力线（站立 bank / 翻转特技 / 限速 / 楼梯 / robotlab / CPRO 低层阶段实验）。

如后续需要其中某一块，可按 `00-清单与校验/服务器来源与排除说明.md` 里的绝对路径原样再取。

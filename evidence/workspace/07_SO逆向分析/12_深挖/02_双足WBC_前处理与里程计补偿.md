# 深挖 02 · 双足 WBC：前处理、里程计积分与固定偏置（指令级）

**对象**：`libmc_runner_rl_bi_loco_wbc.so`（`rl_bi_loco_wbc` / 300），SHA256 `3a00a908…`
**证据**：`11_函数清单/bi_wbc_*.asm.md`、`*.cf.md`、`_dossier.json`
**日期**：2026-12-09　**置信度**：【指令】=反汇编可见；【配置】=YAML；【推断】；【未知】

---

## 1. 函数画像

| 函数 | 地址 | 大小 | 指令 | 分支 | 命名调用 | 字符串 |
|---|---|---:|---:|---:|---:|---|
| `ReadObservations` | `0xb8030` | 5056 | 1264 | **133** | 37 | 3 |
| `WriteActions` | `0xb69c0` | 3108 | 777 | 71 | 27 | 3 |
| `ExitCheck` | `0xb5730` | 1452 | 363 | 24 | 16 | 4 |
| `CalculateDelta` | `0xb1260` | 524 | 131 | 11 | 13 | 1 |
| `PreRunOnce` | `0xb5ce0` | 496 | 124 | 4 | 11 | 1 |
| `Init` | `0xb96b0` | 5140 | — | — | — | — |

`ReadObservations` 分支 133 个，是本批函数里最多的——**门控 + 两路积分 + 偏置 + 观测装配全挤在一个函数里**。

---

## 2. 里程计积分：`CalculateDelta` 的指令级实现

### 2.1 编码器速度：`v_encoder = −R/2 × (dq_RL + dq_RR)` —— 逐指令确认，连负号都找到了

```asm
0xb12b4  fmov   d2, #0.50000000      ; 0.5
0xb12c0  ldr    d0, [x1, #0x30]      ; dq（一个轮关节，JointState 偏移 0x30）
0xb12d4  fadd   d0, d0, d3           ; dq_RL + dq_RR
0xb12d8  ldr    d1, [x2, #0xe0]      ; wheel_radius（option 偏移 0xe0）
0xb12dc  fnmul  d0, d0, d2           ; ← **fnmul = 取负的乘法**：-(sum × 0.5)
0xb12e0  fmul   d0, d0, d1           ; × wheel_radius
0xb12e4  str    d0, [x21, #0x4548]   ; 存为 v_encoder
```

【指令】这条链与 [外部逆向文档](../../03_参考库/外部逆向-MC偏置-20261116/t1pro_biped_wbc_mc_bias.md) 的 `v_encoder = −0.035 × (dq_RL + dq_RR)` **完全一致**；负号不是笔误，而是 `fnmul`（negated multiply）产生的。
【指令】`wheel_radius` 在 option 结构偏移 **`0xe0`**（float/double）。

### 2.2 两个积分器：`X` 与 `S`

```asm
0xb132c  ldr    x0, [x19, #0x68]
0xb1330  ldr    d3, [x21, #0x4548]   ; d3 = v_encoder
0xb1334  ldr    d2, [x21, #0x4538]   ; d2 = X
0xb1338  ldr    s0, [x0, #0x24]      ; s0 = 某个 float（dt 或增益，见 §2.3）
0xb133c  ldr    d1, [x21, #0x4540]   ; d1 = S
0xb1344  fcvt   d0, s0               ; float → double
0xb1348  str    d8, [x21, #0x4550]   ; 保存上一拍的 d8
0xb134c  fmadd  d2, d3, d0, d2       ; X ← v_encoder × k + X      （fmadd）
0xb1350  fmadd  d0, d0, d8, d1       ; S ← k × d8 + S            （fmadd）
0xb1354  str    d2, [x21, #0x4538]   ; 存回 X
0xb1358  str    d0, [x21, #0x4540]   ; 存回 S
```

| 状态 | `this` 偏移 | 语义 | 更新式（指令级） |
|---|---|---|---|
| `v_encoder` | **`0x4548`** | 编码器换算速度 | `−0.5 × (dq_RL + dq_RR) × R` |
| `X` | **`0x4538`** | 前后累计 | `X += v_encoder × k` |
| `S` | **`0x4540`** | 转向累计 | `S += k × d8` |
| 上一拍量 | **`0x4550`** | 保存 `d8` | — |

**两条 `fmadd` 说明积分都是"一次乘加"**，没有额外分支——所以**没有内建的限幅**：`±10`/`±2` 的钳位不在这里，应在 `ReadObservations` 使用前完成（下一步验证点）。

> ⚠️ **重要限定**：`0x4538~0x4550` 位于 **`ACRLController` 基类布局**内（与 `quad_to_bi_rotate` 共用同一区间）。在变形控制器里，`0x4540` 被当作"参考 yaw"做减法（见 [深挖 07](07_变身形相位机与机型差异.md) §2）。因此本节把它们标为 `X`/`S` 是**基于 `fmadd` 累加形状的推断**，不是铁证；子类可能对同一槽位赋予不同语义。引用时请标【推断】。

### 2.3 一个与既有文档**不一致**的点（已用伪代码定论）

既有文档说："转向累计 `S ← S + (r_yaw − omega)`，**没有再乘 dt**"。

【伪代码】`CalculateDelta` 反编译原文（[`14_反编译/bi_wbc_CalcDelta.c`](../14_反编译/bi_wbc_CalcDelta.c)）：

```c
fVar4 = *(float *)(*(long *)(this + 0x68) + 0x24);   // k
*(double *)(this + 0x14550) = dVar5;                 // 保存上一拍的量
*(double *)(this + 0x14538) =                        // X（前后累计）
     *(double *)(this + 0x14538) + (double)fVar4 * *(double *)(this + 0x14548);
*(double *)(this + 0x14540) =                        // S（转向累计）
     *(double *)(this + 0x14540) + dVar5 * (double)fVar4;
```

**论证 `k = dt`**：`X` 的量纲是米，`v_encoder` 是 m/s，只有 `k = 秒（dt）` 才成立；两处用**同一个 k**，故 `S += dt × 误差`。

⇒ **结论：S 乘了 dt**，与既有文档不一致。因此该补偿是**频率无关**的（等效增益 0.05 s⁻¹），不是"100 Hz 下等效 5 s⁻¹"。
⇒ 地址（`this` 绝对偏移，Ghidra 口径）：`X=0x14538`、`S=0x14540`、`v_encoder=0x14548`、上一拍量 `0x14550`；`k` 在 `*(this+0x68)+0x24`。

> 之前基于 capstone 的偏移 `0x4538/0x4540/0x4548/0x4550` 是相对 `this+0x10000` 的寄存器基址，两者一致。

### 2.4 `CalculateDelta` 还遍历了所有关节

```asm
0xb1384  add  x19, x19, #0x40     ; 步长 0x40 = 64 字节
0xb1388  cmp  x20, x19
0xb138c  b.ne 0xb1368
```

【指令】以 **64 字节** 步长遍历一个容器 → 这是 `JointStateArray` 的元素尺寸，说明 `CalculateDelta` 除了两轮之外还扫了全部 14 个关节（可能为了取 `dq` 或时间戳）。

---

## 3. `ReadObservations`：门控 + 补偿 + 偏置

【指令】本函数内被引用的 `this` 偏移（节选）：`0x4538`、`0x4540`、`0x4548`、`0x4550`（即 §2 的四个状态量）、`0x4430`、`0x4438`、`0x568`~`0x589`、`0x160`、`0x1b0`。
【指令】引用字符串仅 3 条：`FOOT`、`BIPED_RECORD_UPPER`、`SecurityData: data is null` → **补偿/偏置本身不打印日志**，这与"本批真机日志抓不到 WBC 逐帧 MC"完全吻合。

【配置】`bi_wbc_run.yaml`：`odom_enable_x 0.3`、`odom_enable_yaw 0.2`、`odom_kp_x 0.05`、`odom_kd_x −0.00`、`max_vel_x 0.005`、`coef 0.5`、`max_delta_x 10`、`max_delta_yaw 2.0`、`odom_kp_yaw 0.05`、`max_vel_yaw 0.5`、`bias_vx −0.02`、`bias_dyaw −0.018`。

【推断】133 个分支的分布（按语义）：门控 2 组 × 2 轴、补偿 2 轴（含边界计算 `max_vel_x + coef×|X|` 需要比较）、偏置 2 个加法、观测装配（7 段）、以及 `SecurityData` 空指针检查。**其中"边界随 |X| 增长"必然包含至少一次 `fabs` + `fmadd` + 两次 `fmin/fmax`**——这是本函数最长的一段。

【未知】没有伪代码，无法逐条给出 133 个分支的归属；但**入口顺序**可由 `CalculateDelta` 的调用位置推断：`CalculateDelta` → `ReadObservations`（先更新状态，再读状态做门控）。

---

## 4. `ExitCheck`：站定门控（与配置一一对应）

【指令】引用的字符串（4 条）包含：
```text
QD1_BI_WBCRLController exit wait target steps={} (vx={:.3f}, yaw={:.3f}, min={}, max={})
```
【配置】`exit_wait_step 20`、`exit_wait_stop_step_min 20`、`exit_wait_stop_step 100`。
【指令】1452 B / 363 条 / 24 分支 → 比四足行走的 `ExitCheck`（944 B / 236 条）大约 1.5 倍，多出来的部分就是"按速度插值目标步数"。

【推断】`steps = clamp(min + (max−min) × max(|vx|/vx_max, |yaw|/yaw_max), min, max)`：需要 2 次除法、1 次 `fmax`、1 次 `fmadd`、2 次 `fmin/fmax` → 与 24 个分支的量级吻合。

---

## 5. `PreRunOnce`：只有 496 B / 124 条 / **4 个分支**

【指令】分支极少、无字符串。
【推断】它只做"重置 4 个状态量 + 读一次配置"，**不重建滤波器**——与四足行走的 `PreRunOnce`（1936 B / 484 条 / 47 分支）形成鲜明对比。
【含义】双足进入时的"重建代价"远小于四足行走；这也解释了为什么切换文档里 `PreRunOnce` 的耗时主要记在行走族。

---

## 6. 对账

| 既有结论 | 本次证据 | 状态 |
|---|---|---|
| `v_encoder = −R/2 × (dq_RL+dq_RR)` | 指令级确认（含 `fnmul`） | ✅ 确认 |
| `X += v_encoder × dt` | `fmadd` 确认（系数 `k` 未定） | ✅ 确认 |
| `S += (r_yaw − omega)` 不乘 dt | 伪代码：`S += dVar5 × k`，而 `X += k × v_encoder` 要求 k=dt ⇒ **S 乘了 dt** | ❌ **已推翻**（见 §2.3） |
| 偏置在补偿之后加 | 本函数内偏置与补偿同处，无日志分隔 | ⏳ 未逐条解 |
| `max_vel_x 0.005` 只是基值 | 配置 + 计算形状推断 | ✅ 维持 |
| WBC 逐帧 MC 无日志 | 本函数仅 3 条字符串，均非 MC 日志 | ✅ 确认 |

---

## 7. 下一步（按价值排序）

| # | 目标 | 方法 |
|---|---|---|
| 1 | 定 `k` 的身份（dt 还是增益） | 反汇编 `Init`（5140 B）找 `+0x24` 的写入源 |
| 2 | 确认 `±10` / `±2` 钳位的位置 | 在 `ReadObservations` 里搜 `fmin/fmax` 与 `option` 常量 |
| 3 | 偏置 `−0.02 / −0.018` 的加法位置 | 搜 `ReadObservations` 里的 `fadd` 紧跟 `option` 读取 |
| 4 | `0x4430/0x4438` 是什么 | 对照 `PreRunOnce` 的 4 个分支 |

---

*生成：2026-12-09。清单复跑：`python 07_SO逆向分析/scripts/func_listing.py <lib> --symbol CalculateDelta --md out.md`。*

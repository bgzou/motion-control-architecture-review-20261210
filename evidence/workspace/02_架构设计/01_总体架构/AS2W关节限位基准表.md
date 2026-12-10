# AS2W 关节限位基准表

**版本**：V1.0　**状态**：基线（数据表 + 图，可复核）　**日期**：2026-12-03
**读者**：运控 / 安全 / 仿真 / 标定；Collie 轮足 `RobotDescription` 的设计与评审者
**范围**：只回答"AS2W 的 URDF 规定的关节限位是多少、每个名字对应哪个关节、±q 朝哪边"。不含设备层/mc 层限位核对，不含动作可达性、增益与 Collie 取值。
**证据级别**：数值全部 [实证]（直接读 URDF）；未核对的部分明确标注。
**与其它文档的关系**：与 [T1 关节限位基准表](T1关节限位基准表.md) 同构，便于横向对照；T1 是 14 关节（前肢当手臂），AS2W 是 **16 关节四足轮式**（4 腿 × hip/thigh/calf/轮）。

---

## 0. 一句话回答

AS2W 的 URDF（`AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf`，robot name `AS2W`）共 17 个 joint：**16 个可动**（4 条腿 × `hip` / `thigh` / `calf` / `foot`），1 个 `fixed`（`JT128`，机身上的固定件）；**4 个 `foot` 是 `continuous` 驱动轮，URDF 不给位置限位**。

| 关节 | 限位（rad） | 限位（°） | effort / velocity |
|---|---|---|---|
| `*_hip`（4 个） | ±0.785 | **±45°** | 60 N·m / 25 rad·s⁻¹ |
| `FL/FR_thigh` | −2.0 … 3.492 | **−114.6° … 200.1°** | 60 / 25 |
| `RL/RR_thigh` | −1.3 … 4.19 | **−74.5° … 240.1°** | 60 / 25 |
| `*_calf`（4 个） | −2.7677 … −0.8133 | **−158.6° … −46.6°** | 90 / 16.67 |
| `*_foot`（4 个轮） | continuous（无限位） | — | 15 / 98.47 |

---

## 1. 口径

| 层级 | 文件 | 状态 |
|---|---|---|
| 模型/URDF | [as2w_description/as2w.urdf](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf) | **本文唯一依据**；服务器上 `~/mujica_repro/.../as2w_description/as2w.urdf` 与之 SHA256 一致（`05da6240…`） |
| 设备层 / mc 层 | `AS2-W_CPRO/` 下的部署配置 | **未核对**；引用前必须另做一次三方对照（照 T1 那张表的做法） |

URDF 本身没有 `<mujoco>` 段、也没有浮动基座：`base_link` 固定在世界（MuJoCo 会把它融进 world），`JT128` 是 `fixed` 固定件。

---

## 2. 逐关节表

编号顺序：`FL(1-4) → FR(5-8) → RL(9-12) → RR(13-16)`，每腿内 `hip → thigh → calf → foot`。

| # | 关节 | 链 | 轴 | lower (rad) | upper (rad) | lower (°) | upper (°) | 行程 (°) | effort (N·m) | velocity (rad/s) | URDF 行 |
|---:|---|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| 1 | `FL_hip` | 左前 | x | −0.785 | 0.785 | −44.98 | 44.98 | 89.95 | 60 | 25 | [L51](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf#L51) |
| 2 | `FL_thigh` | 左前 | y | −2.0 | 3.492 | −114.59 | 200.08 | 314.67 | 60 | 25 | [L80](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf#L80) |
| 3 | `FL_calf` | 左前 | y | −2.7677 | −0.8133 | −158.58 | −46.60 | 111.98 | 90 | 16.67 | [L109](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf#L109) |
| 4 | `FL_foot` | 左前 | y | —（continuous） | — | — | — | 无限位 | 15 | 98.47 | [L138](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf#L138) |
| 5 | `FR_hip` | 右前 | x | −0.785 | 0.785 | −44.98 | 44.98 | 89.95 | 60 | 25 | [L167](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf#L167) |
| 6 | `FR_thigh` | 右前 | y | −2.0 | 3.492 | −114.59 | 200.08 | 314.67 | 60 | 25 | [L196](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf#L196) |
| 7 | `FR_calf` | 右前 | y | −2.7677 | −0.8133 | −158.58 | −46.60 | 111.98 | 90 | 16.67 | [L225](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf#L225) |
| 8 | `FR_foot` | 右前 | y | —（continuous） | — | — | — | 无限位 | 15 | 98.47 | [L254](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf#L254) |
| 9 | `RL_hip` | 左后 | x | −0.785 | 0.785 | −44.98 | 44.98 | 89.95 | 60 | 25 | [L283](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf#L283) |
| 10 | `RL_thigh` | 左后 | y | −1.3 | 4.19 | −74.48 | 240.07 | 314.55 | 60 | 25 | [L312](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf#L312) |
| 11 | `RL_calf` | 左后 | y | −2.7677 | −0.8133 | −158.58 | −46.60 | 111.98 | 90 | 16.67 | [L341](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf#L341) |
| 12 | `RL_foot` | 左后 | y | —（continuous） | — | — | — | 无限位 | 15 | 98.47 | [L370](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf#L370) |
| 13 | `RR_hip` | 右后 | x | −0.785 | 0.785 | −44.98 | 44.98 | 89.95 | 60 | 25 | [L399](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf#L399) |
| 14 | `RR_thigh` | 右后 | y | −1.3 | 4.19 | −74.48 | 240.07 | 314.55 | 60 | 25 | [L428](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf#L428) |
| 15 | `RR_calf` | 右后 | y | −2.7677 | −0.8133 | −158.58 | −46.60 | 111.98 | 90 | 16.67 | [L457](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf#L457) |
| 16 | `RR_foot` | 右后 | y | —（continuous） | — | — | — | 无限位 | 15 | 98.47 | [L486](../../../AS2-W_CPRO/部署参考/unitree_ros/robots/as2w_description/as2w.urdf#L486) |

> 注意：**前腿与后腿的 thigh 限位不同**（`−2…3.492` vs `−1.3…4.19`），不是笔误，URDF 原文如此；`hip`/`calf` 四腿相同。

---

## 3. 零位关节名称图（MuJoCo 渲染，qpos = 0）

[![AS2W 零位关节名称图](../04_图表/AS2W零位关节名称图.png)](../04_图表/AS2W零位关节名称图.png)

分腿大图：[FL](../04_图表/AS2W零位关节名称图-FL.png) · [FR](../04_图表/AS2W零位关节名称图-FR.png) · [RL](../04_图表/AS2W零位关节名称图-RL.png) · [RR](../04_图表/AS2W零位关节名称图-RR.png)

方向已用 MuJoCo 正解核对：对 4 个 `hip` + 4 个 `calf` 各加 +0.15 rad 扰动，末端（thigh / 轮）位移与"轴 × 半径"同向，**cos = 0.9972**（脚本 `06_工具脚本/as2w_render/verify_as2w_dirs.py`）。

**怎么读**（与 T1 图同款）

| 图元 | 含义 |
|---|---|
| 橙色肢体 | 该面板标注的整条腿（其余腿灰色） |
| 白色圆圈 | 关节锚点（关节轴穿过它） |
| 红/绿短线 | 关节轴：红 = x（hip roll），绿 = y（thigh / calf / 轮） |
| 同色圆弧 | **正负方向**：箭头端 = **+q**，尾端 `×` = **−q**，右手定则绕该轴 |
| 弧的粗细 | **粗 = 落在 URDF 限位内**；细而淡 = 越限段 |
| `[#n]` | 与本文 §2 表格行号一致 |

**四点提醒**

1. **`qpos = 0` 不是站立位**：`calf` 限位是 −158.6°…−46.6°，零位 0° 已经越限 46.6°，所以零位图里小腿几乎与大腿拉直、轮子贴地——这是 URDF 零位，不是实际站立姿态。
2. 因此 `calf` 的弧大部分是**细的（越限）**，只有 −50°…−46.6° 一小段粗；真正可动方向是 **−q**（往 −46.6° 以里弯）。
3. `thigh` 的四条腿**不是同一段限位**（前 −114.6°…200.1°，后 −74.5°…240.1°）；弧的粗细就是按各自限位画的。
4. 四个 `foot` 是 `continuous` 轮：**URDF 不限位**，图上画整圈；但"不限位"不等于"能一直转"——线缆/绕线约束只能由设备层给（本文未核对）。

---

## 4. 复核方法

```powershell
[xml]$x = Get-Content '<LOCAL_ROOT>\AS2-W_CPRO\部署参考\unitree_ros\robots\as2w_description\as2w.urdf' -Raw
$x.robot.joint | Select-Object name,type,
  @{n='lower';e={$_.limit.lower}},@{n='upper';e={$_.limit.upper}},
  @{n='effort';e={$_.limit.effort}},@{n='velocity';e={$_.limit.velocity}} | Format-Table -AutoSize
```

渲染脚本与复现步骤见 [06_工具脚本/as2w_render](../../06_工具脚本/as2w_render/README.md)（MuJoCo 3.17 + EGL，跑在 caolin 服务器）。

---

## 5. 尚未核对（引用前必看）

- **设备层软限位 / 电机零位 / 方向**：URDF 的 `q` 与电机码值不是一回事，AS2W 的 device 配置本文没查。
- **轮子转角上限**：URDF 是 `continuous`，实机受线缆限制，必须找设备层或标定数据。
- **`JT128`**：`fixed`，猜想是雷达/相机固定件，未核实。

以上三项建议按 T1 那张表的做法，补一份 `URDF / robot_model.yaml / device_manager` 三层对照。

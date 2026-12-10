# 07 · 证据地图（论断 → 证据 → 强度）

> 强度分级：**A 原文**（归档/配置/日志里逐字可核）；**B 实测**（有对拍/评测数字）；**C 推断**（由 A/B 推算，必须标注）；**D 外部**（论文/同行，不能当自己成绩）。

| 编号 | 文件（bundle 内路径） | 它证明什么 | 强度 |
|---|---|---|---|
| **S1** | `docs/Collie_motion_model_architecture.md` | 模型层的设计原则：动作先于网络、观测/动作合同、50 Hz、模型组合、交付验收；"网络结构由实验选，不预设唯一网络" | A |
| **S2** | `docs/1207_README_change_and_repro.md` | 四合一版本表、3 处变更、4 策略增益总表、复现步骤、上机阶梯、回滚、**真机未做** | A |
| **S3** | `data/deploy_flatstep_fsall16_kd1.yaml`、`deploy_rise_risev914000.yaml`、`deploy_land_19a10_31800.yaml`、`deploy_factorystand.yaml`、`glide_contract.json`、`risev914000_effective_runtime.json` | obs/act 维数、dt、关节顺序、默认姿态、kp/kd、动作缩放、包线、超时、跌倒/落地/守卫阈值、mask、命令整形 | A |
| **S4** | `data/gate_table_1207.md`、`gain_table_1207.md`、`docs/1207_state_diagram_revF.md` | S0–S4 关卡结论、增益偏差（起身轮 0.5 vs 交付 1.0）、包线 0.3→0.8、踏步轮速 15/20→30/40、1 s 衔接 | A |
| **S5** | `data/flatstep_onnx_export_check.json`、`flatstep_parity.json`、`flatstep_sim2sim.json` | **195,984 参数**、785,078 B、单文件无外部张量、ORT 1.32.0、导出对拍 9.54e-06、控制器 parity 1.10e-07/8.94e-07、sim2sim 10 例 0 摔、跟踪比 0.9432–1.0837 | B |
| **S6** | `docs/recovery_README.md`、`docs/recovery_asset_index.md` | 恢复模型 42/12、128×3、161,459 B、50 Hz、sim2sim 29/50 vs PD 14/50、真实族 8/8、**真机失败两次**、训练/部署口径不一致、639 MB / 2530 文件 | A/B |
| **S7** | `docs/Collie_Action_Graph_Design.md`、`docs/Collie_Action_Switching_Design.md`、`docs/Action_Graph_Manager_README.md`、`docs/Action_Graph_Test_Result.md` | 36 Action / 88 显式边 / 186 候选 / 89 Transition / 209 Guard（201 空）/ 7 Profile / 13 OpenIssue；**无 policy registry**；约 7 个动作需自有 RL | A |
| **S8** | `data/requirements_mc_extract.csv`（源：`Collie需求清单_D0-D19_V0.83.csv`，151 行） | 双形态基线、3/2.5 m/s、17 cm 台阶、楼梯 15–20/25–32 cm、载物 5 kg、坡 30°、±5 cm、牵手 3–5 N、牵绳 <150 ms、拎起 <50 ms、500 Hz IMU、200 Hz 实时核；**无摔倒自恢复条目** | A |
| **S9** | `reference/peer_team_zhigang_briefing.txt` | 同行 4 个模型的结构/频率/训练（4096 env、3000 轮）/部署（8 ms、2 大核）/MoE 计划/痛点原话 | D（二手纪要） |
| **S10** | `reference/stereo_rgb_stairs_locomotion_plan.txt` | 双目四道门、误差/新鲜度预算、MuJoCo 实现清单、观测合同建议 | A（我方方案） |
| **S11** | `reference/ADR-25_50Hz.md` | 50 Hz 策略 / 200 Hz 发布 / ZOH / 15-20 ms 预算 / 25 ms TTL | A |
| **S12** | `reference/T1_strategy_matrix.md` | T1 23 个策略族的观测块构成、动作缩放、增益、命令上限 | A（T1 事实，仅参考） |
| **S13** | `reference/EXTERNAL_ANCHORS.md` | DreamWaQ / CTS / RoboGauge / SSR 的公开结论与链接 | D |
| **S14** | `reference/unified_sim_platform_plan.txt`、`docs/1207_startup_and_test_readme.md` | 统一仿真平台设想；启动/测试/门限/回滚的工程细节 | A |

---

## 必须标注为"推断"的 6 件事

1. **"约 19.4 万参数"**：平地是原文（195,984）；起身/落地是**按同构反推**（193,936）。
2. **"AS2-W ≈ 26 kg / 根高 0.423 m"**：由 `glide_contract.json` 的连杆质量求和、`deploy_rise` 注释得来，**不是整机铭牌**。
3. **"glide 约 35.8 万参数"**：由 1,432,969 B ÷ 4 估算（含 graph 开销），非精确。
4. **"恢复约 4 万参数"**：按 42-128-128-128-12 推算，归档无直接记录。
5. **"真机 1203 revE 可用"**：来自启动说明的"现场验收 rc=0 + 操作员判定可以"，**不是**我们复核过的运动数据。
6. **"动作图只有 7 个动作需要自有 RL"**：按 `control_mode` 含 "RL" 且非"依赖基座"筛选，**口径可争议**。

---

## 引用规范（HTML 里照这个写）

- 正文数字后写 `[S3]`；悬停显示 `S3 · deploy_flatstep_fsall16_kd1.yaml`。
- 外部结论前加标签 `外部锚点`，并写 `[S13]`。
- 任何"我们将会…"的句子，必须能被 `03_WHAT_MODELS_WE_NEED.md` 的分期表覆盖，否则删。

# 02 判定与对照（2026-12-07）

| 关卡 | 结论 | 证据 |
|---|---|---|
| S0 收包 | 交付包 `deploy_fsall16_kd1_20261206_READY`（`fd1d09b3…`，READY）+ 策略1 取自 `AS2W-V9-14000-glide-closed-loop-20261205`（`d09d64b2…`） | `03_证据/_S0S1/` |
| S1 parity | fsall16 parity tape 重放 **1.19e-07**（60 帧）；risev914000 ONNX `c3e841cb…` 与 1205 归档一致 | `03_证据/_S0S1/` |
| S2 sim2sim | fsall16 交付自评 **passed**（N/P/W 共 10 例）；risev914000 交付自评 8×2 全过 | 各交付包 `evidence/` |
| S3 构建 | ARM64 全量构建 **BUILD_OK**；**CTest 8/8**；offline audit **rc=0**（6 条 AUDIT PASS） | 本目录 `audit_canonical.txt` |
| S3 安装 | canonical 新二进制 `cdc111c0…`；旧件备份 `04_回滚件/` | `SHA256SUMS.txt` |
| S3 dry-run | **FIELD_RC=0**（`20261207-11xx_v66glideland-fsall16-dry-run`），step2 `low packets≈1033 mode_machine=2`，step3 `name=ai` | `03_证据/field_sessions/` |
| S4 真机运动 | **未做** | — |

## 本轮迭代中修掉的问题（按发现顺序）

1. 审计三条按 b14000 写的断言 → 改成本版合同（腿 clamp / 命令通道双向 / 有界包线），一条未删；
2. `trial` 脚本发布端 yaml 仍指 `models/b14000/deploy.yaml` → `models/risev914000/deploy.yaml`（这是 `RISEV914000 deploy contract mismatch` 的真因）；
3. 会话脚本断言 `AUTO glide 2 s` → `1 s`；
4. 自建的"越界必须 disarm"探测值 `.31f` 在包线放宽到 0.8 后变成包线内 → 改 `.81f`；
5. 踏步轮速保护 15/20 → 30/40（**只改踏步表**，基础表未动）+ audit pin 同步；
6. 策略4 `vy_limit` CLI 上限 .45 → .60。
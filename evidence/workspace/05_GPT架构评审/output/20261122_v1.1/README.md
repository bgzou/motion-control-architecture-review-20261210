# GPT V1.1 定点修订归档 · 2026-11-22

> **状态：AI 生成的架构修订稿（V1.1-Review），软件合同/SIL 检查通过，但未做 Collie 实机、HAL 固件、RT WCET 或功能安全验证；不能作为上机安全批准。**
> 归档目的：保留原始交付包、全部替换稿/协议/测试、校验和与评审意见。

## 1. 来源与完整性

| 项 | 值 |
|---|---|
| 上传压缩包 | `source/Collie_MC_V1.1_定点修订_交付包.zip` |
| 压缩包大小 | 80476 bytes（约 78.6 KiB） |
| 压缩包 SHA256 | `a5ada3da9d72b54210074e4e53119ecfdb5ed9962bda2294536ac5e426611d58` |
| 解压目录 | `Collie_MC_V1.1_20261122/` |
| 生成时间 | 2026-11-22 12:54–13:09（文件内时间戳） |
| 评审依据 | `05_GPT架构评审/PROMPT_FOR_GPT_V1.1_REVISION.md` + V1.0 评审意见 |
| 文件名说明 | 压缩包内主稿文件名存在 GBK/UTF-8 编码错位；解压后已重命名为 `Collie_MC_V1.1_定点修订_PartA-E.md`，内容未改 |

## 2. 文件清单

| 文件 | bytes | 行数 | 字符数 | SHA256 |
|---|---:|---:|---:|---|
| `Collie_MC_V1.1_20261122/Collie_MC_V1.1_定点修订_PartA-E.md` | 78923 | 882 | 52911 | `84557debe81865f311c4e8899a3568f1967071723f5b0a23fce32c99a822df0e` |
| `Collie_MC_V1.1_20261122/HAL_CONTRACT.md` | 23059 | 288 | 14962 | `4f0fbca0127582e2d87f938d7fe7cf8334b0126b12dedf23d65477681f1ad650` |
| `Collie_MC_V1.1_20261122/README.md` | 2109 | 34 | 1237 | `27b425290a01da8f57aee3c569346b725eed4bbe08912409984f04cc1a89f887` |
| `Collie_MC_V1.1_20261122/SCHEMA_CANON.md` | 19309 | 174 | 13561 | `923ddc5e5d5f43bdd42f28e7b32e9075e2b32f68fbb763476b94ee80e048e8b0` |
| `Collie_MC_V1.1_20261122/examples/action_graph.yaml` | 358 | 25 | 358 | `f59499b32baa116db5d5ae219aea41aa11b6de0419641a21a405aca3866710b6` |
| `Collie_MC_V1.1_20261122/examples/demo16_actionspec.csv` | 1662 | 18 | 1662 | `9265d029b9f6e9ec81178c65b98037578b4a7a935b433359474d9942db30feab` |
| `Collie_MC_V1.1_20261122/examples/demo16_golden.placeholder` | 60 | 2 | 60 | `4e4af856556200490cd22c20f494411c7958a11f0be7c52dc2ab0dc01e34ed3d` |
| `Collie_MC_V1.1_20261122/examples/demo16_model.placeholder` | 73 | 2 | 73 | `c15fdb090e288b789244f49ab8286367228c0716cddf19fdddb16803fd4754e0` |
| `Collie_MC_V1.1_20261122/examples/demo16_obsspec.csv` | 2785 | 18 | 2785 | `fdc6971b6311a7ac33c35e84030724ca6f7804f6a30382fa05d2d6e7bd3c1683` |
| `Collie_MC_V1.1_20261122/examples/demo16_runner_manifest.yaml` | 1757 | 85 | 1757 | `2f87bb94af17540e969ca728549ec1b63363564b7f027c275e4d09aa307ba566` |
| `Collie_MC_V1.1_20261122/proto/collie_mc_v11.proto` | 6693 | 53 | 6693 | `b548157a9fb85bcd606515852521d4534907e3c5ac18706e63096f7c6d464467` |
| `Collie_MC_V1.1_20261122/safety_limits.yaml` | 344 | 11 | 344 | `2202741402498907884f60014c5d9f67eb3e7d090d1b3f2379e07cdf73e1dd80` |
| `Collie_MC_V1.1_20261122/schemas/action_graph.schema.json` | 1466 | 72 | 1466 | `7774e004a71d610beae3a699aced79122beb60e69697c57b8de4a4e90bfe7b75` |
| `Collie_MC_V1.1_20261122/schemas/action_spec.row.schema.json` | 1450 | 92 | 1450 | `5f06ee9bacbcf99ddcb9e65f638e9d498c1a538baf76a2df3656aaeb4afd5ed3` |
| `Collie_MC_V1.1_20261122/schemas/obs_spec.row.schema.json` | 2151 | 125 | 2151 | `927b3f77d4c08e5c7ff90ea873d08763f96578ab747b741bc44c2f92c35b85e0` |
| `Collie_MC_V1.1_20261122/schemas/runner_manifest.schema.json` | 9085 | 433 | 9085 | `a2dbb87928c165038e1cfcacee5339c1aab01d027079259ff4578c443e7bd275` |
| `Collie_MC_V1.1_20261122/schemas/safety_limits.schema.json` | 1956 | 88 | 1956 | `35f12587334c69cc407351114713ace5817d03e5209bac78c07c88d53cf0c3f3` |
| `Collie_MC_V1.1_20261122/tests/check_doc_contracts.py` | 2797 | 58 | 2789 | `3a6da5670e3f384c67603146726a4b7cc364d5879dff4a8f328e269235262edd` |
| `Collie_MC_V1.1_20261122/tests/check_examples.py` | 10218 | 179 | 10218 | `9318282522620752f8318da509285b092f32c840823225ca231a8a62f23d5e04` |
| `Collie_MC_V1.1_20261122/tests/generate_examples.py` | 10527 | 46 | 10527 | `377f197dcdab5129890d8cfd275bf5ba0e2d6e84eb6b0526c45796d0240e1d60` |
| `Collie_MC_V1.1_20261122/tests/hal_contract_sil.py` | 5934 | 103 | 5934 | `a9cad0c4b2aac0d9ed30eac8c70a05d870c29d16e1dca438d6f27d2b5f49dcf3` |
| `Collie_MC_V1.1_20261122/tests/init_and_lease_sil.py` | 6872 | 134 | 6872 | `58e8234bfb985620f172167bc2456f058f33f9bc889e3297e82323e052d30fd5` |

## 3. 怎么读

1. 先读 `Collie_MC_V1.1_20261122/README.md`：交付范围、自测命令、签收状态。
2. 主修订稿 `Collie_MC_V1.1_定点修订_PartA-E.md`：Part A 变更总览 → Part B 九项替换 → Part C 一致性矩阵 → Part D 待定 → Part E 自评。
3. `HAL_CONTRACT.md`：D6.8 唯一 writer、Epoch 两阶段、PREPARE_MODE、watchdog、HAL-01..08。
4. `SCHEMA_CANON.md`：字段/单位/容量/双层资产状态；`proto/` + `schemas/` + `examples/` 是机器校验源。
5. `tests/`：36 个 SIL/合同测试；运行方式见包内 README。
6. 评审意见看 [REVIEW_V1.1.md](REVIEW_V1.1.md)：91/100、剩余 P0/P1、下一步建议。

## 4. 归档边界

- 本目录是**评审材料**，不是 `02_架构设计/` 的基线；未合并进 V1.0 前不进入主文档引用链。
- 原始压缩包在 `source/`，不修改；解压文件也不修改，评审以 `REVIEW_V1.1.md` 为准。
- 本包是 V1.0→V1.1 的**变更单**，不是完整 V1.1 全文；合并后的 `V1.1_Full` 仍需单独生成。
- 36/36 是 SIL/合同测试，不是系统测试；`100/200 Hz`、`30/15 ms`、`128 MiB` 等仍为建议/待验证值。

# GPT 生成物归档 · 2026-11-22

> **状态：AI 生成的架构设计评审稿（V1.0-Review），尚未经 Collie 硬件/软件/安全团队签发，不能作为实机安全批准或代码冻结基线。**
> 归档目的：保留原始输入、生成结果、校验和与评审意见，便于后续逐条闭环。

## 1. 来源与完整性

| 项 | 值 |
|---|---|
| 上传压缩包 | `source/Collie_MC_Architecture_6Parts.zip` |
| 压缩包大小 | 171812 bytes（约 167.8 KiB） |
| 压缩包 SHA256 | `4620cc6ec0d390a41d8b283718ab71945d5c880d08c0605495f93a6c13a3e469` |
| 解压时间 | 2026-11-22（本地） |
| 生成模型 | 网页版 GPT（用户上传的 `Collie_MC_Architecture_6Parts.zip`） |
| 生成时间 | 2026-11-22 10:01–10:13（文件内时间戳） |
| 评审依据 | `05_GPT架构评审/PROMPT_FOR_GPT.md` + GitHub 输入包 `motion-runner-arch-review-20261122` |

## 2. 文件清单

| 文件 | 大小 (bytes) | 行数 | 字符数 | SHA256 |
|---|---:|---:|---:|---|
| `Collie_MC_Full_Architecture_D0-D16.md` | 193643 | 2777 | 123724 | `b529232d8c47956d4384f7bbd12286cd378398c6937c4d4702345d6768d2d917` |
| `Part1_D0-D2_执行摘要_架构总览_领域模型.md` | 29318 | 422 | 18014 | `da5fd9ec8bcd12150e060295c8a3d8173d198fe48a615379a8d75b051c918176` |
| `Part2_D3-D4_Runner框架_PolicyManager.md` | 37119 | 580 | 25747 | `09c83a2369d86b38f2f0e9a9994ffe47056fab8d1f8053c7dbec3ab33e310973` |
| `Part3_D5-D6_每拍链路_上下游接口.md` | 28179 | 383 | 18681 | `6f66ac5ea898cbd593415ef56c01cda04e4f23d5c95ae00b7aeab6d930717339` |
| `Part4_D7-D8_安全_并发实时.md` | 26840 | 357 | 14651 | `548dc270654f16897180765af20ba55993612f0c70f9097730e9083950cd9c72` |
| `Part5_D9-D12_配置资产_观测回放_测试_网络安全.md` | 42406 | 696 | 30166 | `0e069dc677ac6a971f0de44d3d69f1324b6000f911532fe4a24303374bf0e8f2` |
| `Part6_D13-D16_ADR_风险_路线图_评审清单_自评分.md` | 29528 | 320 | 16330 | `cd8bc47844b0a710fc0ecbb5dd3cf0195ffa614a0cc9042cf954090b7a027883` |

> `MANIFEST.csv` 与 `SHA256SUMS.txt` 还包含 `README.md`、`REVIEW.md` 和 `source/Collie_MC_Architecture_6Parts.zip` 的校验和；上表只列 GPT 生成的 7 份正文。

## 3. 怎么读

1. 先读 GPT 自带的 `README.md`（六部分索引、设计主线、输入资料）。
2. 按 `Part1` → `Part6` 顺序读；每部分末尾有完成度与待补。
3. 需要全文检索时用 `Collie_MC_Full_Architecture_D0-D16.md`；它与六部分同源，是拼接版。
4. 评审意见看 [REVIEW.md](REVIEW.md)；结论、问题分级、建议动作都在那里。
5. 下一步的 V1.1 修订任务书在 [../../PROMPT_FOR_GPT_V1.1_REVISION.md](../../PROMPT_FOR_GPT_V1.1_REVISION.md)（即 `05_GPT架构评审/PROMPT_FOR_GPT_V1.1_REVISION.md`）。

## 4. 归档边界

- 本目录是**评审材料**，不是 `02_架构设计/` 的基线文档；未评审通过前，不进入主文档引用链。
- 原始压缩包保留在 `source/`，不修改；解压出的文件也不修改，评审以 `REVIEW.md` 为准。
- 如果后续 GPT 迭代出新版本，按 `output/YYYYMMDD_<主题>/` 新建目录，不覆盖本目录。
- 本目录中的 `100/200 Hz`、`30 ms Lease`、`15 ms watchdog`、WCET 等均为 GPT 建议值，不是 Collie 实测值。

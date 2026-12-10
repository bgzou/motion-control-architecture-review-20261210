# 03 参考库

本目录是**参考与证据**，不是我们的设计结论。引用时请注明具体文件与章节。

## 1. qiliang T1Pro 报告库（目录名 `qiliang_T1Pro报告库`，独立 git 仓库）

来源：`https://github.com/liqiliang9090/myrobot.git`，本地 HEAD `e92c32f`。
**注意**：这是独立 git 仓库，内部结构不要拆、不要直接改；需要修订请在它自己的仓库提交。

### 1.1 特性设计说明书（`docs/design/quadruped-feature-spec/`）

| 文件 | 内容 |
|---|---|
| [README.md](qiliang_T1Pro报告库/docs/design/quadruped-feature-spec/README.md) | 主控文档：文档编号、章节模板、编号体系、证据来源规范 |
| [architecture-design.md](qiliang_T1Pro报告库/docs/design/quadruped-feature-spec/architecture-design.md) | **第 3 章 系统总体架构**：大脑 / 小脑 / 平台三子系统职责划分、边界判据、场景协同（157 KB） |
| [task-engine-and-state-machine.md](qiliang_T1Pro报告库/docs/design/quadruped-feature-spec/task-engine-and-state-machine.md) | 第 5 章 特性域 A：task 调度框架与状态机管理（159 KB） |
| [sensor-preprocessing-and-perception.md](qiliang_T1Pro报告库/docs/design/quadruped-feature-spec/sensor-preprocessing-and-perception.md) | 第 6 章 特性域 B：传感器预处理与通用感知（75 KB） |
| [security-module-architecture.md](qiliang_T1Pro报告库/docs/design/quadruped-feature-spec/security-module-architecture.md) | 第 12 章 特性域 H：安全与合规——安全模块架构（54 KB） |

### 1.2 可视化版本（`docs/design/ppt/`）

| 文件 | 用途 |
|---|---|
| [architecture-design.html](qiliang_T1Pro报告库/docs/design/ppt/architecture-design.html) | **第 3 章的独立 HTML 渲染版**（192 KB），图表与表格完整，适合通读/评审 |
| [task-engine-and-state-machine.html](qiliang_T1Pro报告库/docs/design/ppt/task-engine-and-state-machine.html) | 第 5 章的 HTML 渲染版（196 KB） |
| `3.8-巴展场景业务流分析和模块间接口.pptx` | 场景 A 业务流与模块接口汇报稿 |
| `subsystem-responsibilities-3.6-mermaid.pptx` | 3.6 节职责划分图 |
| `图3-7_场景A关键业务路径流程图.emmx`、`图3-8_场景A完整业务时序图.emmx` | 可编辑思维导图源 |

### 1.3 T1 Pro 逆向（`docs/primebot/`）

| 文件 | 内容 |
|---|---|
| [t1-pro-orin-rk-analysis.md](qiliang_T1Pro报告库/docs/primebot/t1-pro-orin-rk-analysis.md) | 双 SoC（Orin / RK3588）硬件、OS、启动链、进程与线程模型（219 KB） |
| [t1-pro-developer-sdk-analysis.md](qiliang_T1Pro报告库/docs/primebot/t1-pro-developer-sdk-analysis.md) | 官方 SDK 接口、示例、版本与限制（108 KB） |
| [quadruped-software-architecture.md](qiliang_T1Pro报告库/docs/primebot/quadruped-software-architecture.md) | 四足软件总体架构（79 KB） |
| [t1-pro-30min-talk.md](qiliang_T1Pro报告库/docs/primebot/t1-pro-30min-talk.md) | 30 分钟讲清楚的 T1 架构摘要 |
| [embodied-ai-analysis.md](qiliang_T1Pro报告库/docs/primebot/embodied-ai-analysis.md) | 具身智能相关分析 |
| [on_device_measured_data/](qiliang_T1Pro报告库/docs/primebot/on_device_measured_data/) | 板端实测：CPU/内存/进程/延迟日志（20 个文件） |
| [sdk_t1-v1.0.0.0/接口说明.md](qiliang_T1Pro报告库/docs/primebot/sdk_t1-v1.0.0.0/接口说明.md) | SDK 接口全表（523 KB）；同目录还有快速入门、声明、示例 |

> `docs/primebot/sdk_t1-v1.0.0.0/examples/opencv/` 是 SDK 附带的 OpenCV 源码树，体量大、与运控架构无关，**不要作为设计输入**。

## 2. 历史分析报告（`历史分析报告/`）

| 目录 | 内容 |
|---|---|
| [raw/notes/原始取证笔记.md](历史分析报告/raw/notes/原始取证笔记.md) | 2026-11 早期真机取证笔记，多份 Runner 文档引用 |
| `raw/site35/` | 35 号站点实验报告（跟随、避障、运镜、拍摄等 HTML） |
| `raw/site200/` | 200 号站点报告（task-engine、runtime、SDK、IMU/odom、joint-IK、TOF 等） |
| `text/site35/`、`text/site200/` | 上述 HTML 的文本化版本，便于检索与喂给模型 |

这些是**早期分析产物**，结论可能已被 `02_架构设计/` 的主文档修正；引用前先看日期与主文档版本。

## 3. 外部逆向：MC 命令补偿与偏置（`外部逆向-MC偏置-20261116/`）

同事于 2026-11-16 完成的两份 SO 级逆向分析（原厂 `.so` 反汇编 + Unicorn 有界执行 + 真机日志匹配），2026-12-07 原样归档，字节校验已核对。

| 文件 | 对象 | 一句话 |
|---|---|---|
| [t1pro_quadruped_default_mc_bias.md](外部逆向-MC偏置-20261116/t1pro_quadruped_default_mc_bias.md) | 四足 `QUADRUPED_LOCOMOTION_DEFAULT` | 常规行走即带航向保持 PD 补偿（锁 `yaw_ref` → PD → ±0.4 → 5 rad/s² → 叠加）；无固定加性偏置，`1.1` 是乘法倍率 |
| [t1pro_biped_wbc_mc_bias.md](外部逆向-MC偏置-20261116/t1pro_biped_wbc_mc_bias.md) | 双足 `BIPED_LOCOMOTION_WBC` | 前后 `X` / 转向 `S` 两套积分补偿 + 固定偏置（−0.02 m/s、−0.018 rad/s）+ 1 s 冷却 |

- 目录说明：[外部逆向-MC偏置-20261116/README.md](外部逆向-MC偏置-20261116/README.md)（含原文 `<LOCAL_ROOT>/...` 路径不可达的说明）。
- 本项目对它的参数级对账与全族扩展：[T1 命令链与 MC 补偿偏置详解](../02_架构设计/02_Runner与策略/T1命令链与MC补偿偏置详解.md)（34 项字段核对全部吻合；其余 runner 的常数差异见该文 §7）。
- **本地无法复现**：本项目没有 T1 的 `libmc_runner_*.so`，也没有 `[QuadWalkYawOdom]`/`[WithOdom]` 日志；引用时标【外部逆向】，不要当本地实测。

## 4. roboto_origin-main（外部开源参考）

- 路径：`roboto_origin-main/`，约 2.1 GB。
- 用途：评估可复用的推理节点、驱动、观测管理、配置组织；不是 Collie 的代码基线。
- 关键文件（多份文档引用）：
  - `modules/roboparty_deploy/src/inference/src/inference_node.cpp`
  - `modules/roboparty_deploy/src/inference/src/obs_manager.cpp`
  - `modules/roboparty_deploy/src/inference/include/robot_interface.hpp`
  - `modules/roboparty_deploy/src/inference/robots/rpo/configs/default.yaml`
- 注意：其默认 RPO 配置是 23 关节，T1 `qd1_t2d0` 是 14 关节；不要把两者混用。
- 该目录不纳入本项目版本管理，也不上传 GitHub。

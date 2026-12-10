# Collie MC V2 · Stage 1–3 交付归档

> **归档对象**：`Collie_MC_V2_Stage1-3_All_Deliverables.zip`（2026-11-23 17:34，181,458 bytes）  
> **原始 zip**：`source/Collie_MC_V2_Stage1-3_All_Deliverables.zip`  
> **解压目录**：`deliverables/`（18 个 Markdown 文件）  
> **审阅意见**：[REVIEW_V2_STAGE1-3.md](REVIEW_V2_STAGE1-3.md)  
> **自审指南**：[REVIEW_GUIDE.md](REVIEW_GUIDE.md)（90 分钟/半天路线、八个必答问题、红旗清单）  
> **可填审阅表**：[REVIEW_SHEET_V2_STAGE1-3.csv](REVIEW_SHEET_V2_STAGE1-3.csv)  
> **怎么讲**：[PRESENTATION_GUIDE.md](PRESENTATION_GUIDE.md)（5 个故事、12 页、30/60/90 分钟）

## 1. 内容清单

```text
00_OUTLINE_AND_MAP.md                       Stage 1 前版（保留对照）
00_OUTLINE_AND_MAP_v2.md                    Stage 1 修订版
01_OVERVIEW.md                              Stage 2 全貌篇（GPT 原始版）
02_MODULES/04_gateway.md
02_MODULES/05_policy_manager.md
02_MODULES/06_action_graph_bundle.md
02_MODULES/07_registry_manifest_loader.md   Stage 2 样板
02_MODULES/08_worker_runner.md
02_MODULES/09_observation_builder.md
02_MODULES/10_inference_backend_action_codec.md
02_MODULES/11_rt_snapshot.md                Stage 2 样板
02_MODULES/12_velocity_arbiter.md
02_MODULES/13_switch_coordinator_epoch.md
02_MODULES/14_joint_mux_guard_mode_transition.md
02_MODULES/15_safety_kernel_lease.md
02_MODULES/16_hal_device_hal.md
02_MODULES/17_status_events_blackbox_replay.md
03_INTERFACES.md                            E01–E14 / I01–I30 + crosswalk + 字段表
```

## 2. 归档时已知的两处“桌面修订”

zip 里是 GPT 原始输出；我在审阅时对以下两份做了小修，放在 `edits/`：

- `edits/01_OVERVIEW.fixed.md`：静态图补 `mc_gateway` 边界，区分 `C0→GW→PM` 与 `C0→GW→RT`；
- `edits/11_rt_snapshot.fixed.md`：`GA` 标签从“适配/PolicyManager”改为“Adapters + PolicyManager”。

`deliverables/01_OVERVIEW.md` 和 `deliverables/02_MODULES/11_rt_snapshot.md` 仍是 GPT 原始版本，便于对照。

## 3. 归档状态

- 原始 zip：未改动；
- 解压文件：未改动；
- 审阅结论：**Stage 1/2 通过；Stage 3 需先做“接口方向 + 小节编号”修订，再进 Stage 4**；
- 不能上机：P0、50 Hz WCET、HAL watchdog、双足/Q2B 资产均未闭环。

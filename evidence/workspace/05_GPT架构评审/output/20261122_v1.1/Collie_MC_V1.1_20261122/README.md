# Collie MC V1.1 定点修订交付包

本包是 **V1.0→V1.1 增量修订**，不复制 D0–D16 未改动章节，也不改 Gateway/Worker/RT/Safety/HAL 总体进程架构。

## 按顺序阅读

1. **`Collie_MC_V1.1_定点修订_PartA-E.md`**：主修订稿，严格按 Part A 变更总览、Part B 九项逐项替换、Part C 一致性矩阵、Part D 待定/评审、Part E 自评组织。
2. **`HAL_CONTRACT.md`**：新增 D6.8 的完整可移交合同，含命令/ACK/拒收、独占 writer、Epoch/Mode 异步准备、设备 watchdog、时序和 HAL-01..08 注入。
3. **`SCHEMA_CANON.md`**：V1.1 唯一字段与配置说明，含完整 16 关节结构示例引用、128 MiB 容量计算及跨文档替换索引。
4. `proto/collie_mc_v11.proto`：消息语义唯一源；RT 固定容量 IPC 要通过生成适配，不在 5 ms tick 里动态序列化。
5. `schemas/*.schema.json`、`examples/*.yaml/*.csv`：配置机器验证和不可部署的演示夹具。
6. `tests/*.py`：纯软件合同/一致性测试，不是硬件安全认证。

## 自测（Python 3，依赖 PyYAML 与 jsonschema）

```bash
python tests/check_examples.py
python tests/hal_contract_sil.py
python tests/init_and_lease_sil.py
python tests/check_doc_contracts.py
```

测试数量：12 + 9 + 11 + 4 = **36**。它们检查结构一致性与 SIL 状态语义，不验证真实 MC RT 5ms 抢占、HAL 独立设备时钟、驱动器扭矩/温度或 Q2B/B2Q 物理安全。

## 应用到 V1.0

以主修订稿 Part A.1 为逐节目录，按 Part B 替换受影响章节；D6 新增 D6.8，并在 D1、D5、D7、D8、D11 引用；字段和示例以 `SCHEMA_CANON.md` / `proto` / `schemas` 为准。**旧 V1.0 作为历史存档保留，不参与 V1.1 的代码/Schema 生成。**

## 当前签收状态

- **软件编码接口**：可以开始模块实现，P0 要求和 SIL 合同已明确。
- **真实 RT/HAL/电机试验**：未执行，不能据此上机。
- **Collie 机型拓扑、动态平衡、ModeTransition 物理包络、硬件看门狗、功能安全适用性和签发密钥**：待各责任方交付证据。

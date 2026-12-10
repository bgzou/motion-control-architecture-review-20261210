FILE: 03_PART_ENRICHMENT/Part4_D7-D8.md
# V1.2 Part 4 可融合讲解补丁

> 只增加解释、读图说明与审阅注记；不改 V1.1 原始决策。每个块独立可粘贴，锚点指向 `v1.1/Full_D0-D16.md` 原始标题。应用时不要将 `FILE:` 行插入原文。


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: # Collie 运控服务软件架构 V1.1 — Part 4（D7–D8） -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P4-OVERVIEW-01 -->

#### [V1.2-解释] 本 Part 在全局的位置：任何一步失败，谁还能保护

```mermaid
flowchart TB
 P["PlatformSafety：系统许可"] --> S["mc_safety：SafetyLease"] --> R["mc_rt：OutputGuard"] --> H["HAL watchdog/driver"] --> E["硬件急停/电气链"]
 W["Worker 可能故障"] -.->|"失效候选"| R
```

| 解释盒 | 为什么／是什么 | 不是什么 | Running Example | 误解 |
|---|---|---|---|---|
| INIT/UNKNOWN | 未确认支撑先禁正常保持 | 不是“自动姿态锁定” | 开机不执行 SAFE_HOLD | disabled 也可能跌倒，必须分析 |
| SafetyLease | 让安全核失活后正常输出失去许可 | 不是 30ms 的物理急停保证 | 跟随遇 IMU 故障撤租 | 软件和硬件截止不同 |
| OutputGuard | 拒绝非法目标和超期候选 | 不是防所有接触事故的算法 | NaN 拒绝，不继续正常转轮 | 有限值不代表动力学可行 |
| HAL watchdog | RT 死后设备自保的合同 | 不是 Supervisor 重启脚本 | kill RT 不保持最后命令 | 需要设备 HIL/示波器证据 |
| WCET | 控制线程最坏耗时的要求 | 不是 p99 延迟 | 5ms RT 预算 2.1ms【建议】 | 24h无超期≠数学证明 |

**小故事**：B2Q 中急停，硬件链不等 Worker/RT；Safety 锁存、RT 停常规候选、HAL 自保。复位返回 INIT/UNKNOWN 而不是继续旧 phase。

**怎么读 D7/D8**：D7 的“检测/反应/残余风险”三列必须连读；D8 的“周期/超时/核”都属于【目标建议】，不是已测。任何没有批准的保护姿态都不能称 SAFE_HOLD。

<!-- END_BLOCK: P4-OVERVIEW-01 -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ### D7.4 安全状态机、锁存与恢复 -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P4-D7.4-INIT-SAFETY -->

#### [V1.2-图] 起点为何必须是 INIT，而不是 SAFE_HOLD

```mermaid
stateDiagram-v2
 [*] --> INIT
 INIT --> DAMPING: 支撑未知/标定未就绪（设备保护）
 INIT --> SAFE_HOLD: 支撑+姿态+反馈可信
 INIT --> NORMAL: 显式启动许可+全部准入
 NORMAL --> ESTOP: 严重故障/硬件急停
 ESTOP --> INIT: 物理复位+维护授权+自检
 SAFE_HOLD --> DAMPING: 支撑丢失
```

**未知不能“保持”**：未知支撑下发送位置保持可能把错误的力矩压到地面。`INIT/UNKNOWN` 阻断 Q2B/B2Q/Balance/Recovery/Overlay/正常移动。`DAMPING` 也不是 universally safe：设备无已验证阻尼时需要其批准的 `HAL_SAFE_OUTPUT`，并明确倾倒风险。

<!-- END_BLOCK: P4-D7.4-INIT-SAFETY -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ### D8.1 线程与 CPU -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P4-D8.1-THREAD-REALITY -->

#### [V1.2-解释] 优先级、专核、截止之间的区别

`HAL / RT / Safety` 分开实时资源，Worker 单独有计算预算，Gateway 不设为硬实时；这是**建议部署**。核 H0/R0/S0/W0/N0 是抽象角色而非已知 CPU 核号，FIFO95/90/92 是预案，并不证明 Safety 一定不会被 IRQ/热节流影响。

| 异常 | 理论上的软件行为 | 需要的实际证据 |
|---|---|---|
| Worker 推理超 8ms | 候选无效，RT 不等待 | 目标平台候选时间戳/丢弃统计 |
| Safety 被抢占 30ms | Lease 不续，RT 禁正常候选 | 满载+IRQ+热节流的续租抖动试验 |
| RT 被杀 | HAL 在签发的超时窗内保护 | 硬件时戳、驱动状态、电流/使能波形 |

“0 次可解释外 Deadline miss”是测试目标，不是把 p99 当 WCET。

<!-- END_BLOCK: P4-D8.1-THREAD-REALITY -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ## D8. 并发、实时性与内存 -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P4-D7-QUIZ -->

#### [V1.2-解释] D7 读完自测

1. 软 SafetyLease 可以替代物理急停吗？
2. 动态双足失稳时 SAFE_HOLD 一定安全吗？
3. Kill RT 时谁能独立保护？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P4-D7-QUIZ -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: # Collie 运控服务软件架构 V1.1 — Part 5（D9–D12） -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P4-D8-QUIZ -->

#### [V1.2-解释] D8 读完自测

1. 2.1/5ms 与 7.6/10ms 能相加吗？
2. Safety 独核是测过的硬件事实吗？
3. 黑匣子能否在 RT 同步写盘？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P4-D8-QUIZ -->


完成度：100%（Part 4 解释盒、关系图、小故事、表格读法、对应 D 节自测与定位补丁已提供）。未完成/假设：没有修改 V1.1 决策；Collie 实机资产/硬件/时序仍待签收。

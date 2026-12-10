FILE: 03_PART_ENRICHMENT/Part1_D0-D2.md
# V1.2 Part 1 可融合讲解补丁

> 只增加解释、读图说明与审阅注记；不改 V1.1 原始决策。每个块独立可粘贴，锚点指向 `v1.1/Full_D0-D16.md` 原始标题。应用时不要将 `FILE:` 行插入原文。


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: # Collie 运控服务软件架构 V1.1 — Part 1（D0–D2） -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P1-OVERVIEW-01 -->

#### [V1.2-解释] 本 Part 在全局的位置：先定“谁管什么”

```mermaid
flowchart LR
 A["Task/Nav/Safety：意图"] --> B["Gateway：编排"] --> C["Worker：Runner"] --> D["RT：唯一关节出口"] --> E["HAL：设备"]
 B -.-> T["本 Part D0–D2\n决策/进程/责任区/状态"]
```

**四个解释盒（为什么／是什么／不是什么／故事中怎样／误解）**：

| 概念 | 为什么有它、是什么 | 不是什么 | Running Example | 易错点 |
|---|---|---|---|---|
| Behavior/Action | 把“跟我走”业务与具体控制实现分开 | 不是直接调用 ONNX | 跟随对应 quad_drive | 不能把 Behavior 当 Runner 类 |
| 四进程 | 把网络、推理、RT、安全独立调度 | 不是四个控制器同时发电机 | Worker 计算，RT 唯一发布 | 进程数量≠逻辑模块数量 |
| 五个责任区 | 明确谁拥有身份、编排、候选、关节、安全 | 不是五个微服务 | “站起来”跨五个区交接 | 上下文≠线程 |
| INIT/UNKNOWN | 上电支撑未知时不输出位置保持 | 不是 SAFE_HOLD 的别名 | 开机先 HAL_SAFE，确认后站立 | 不能用上一拍位置推测安全 |

**小故事**：上电以后 `Form=UNKNOWN`，即使 Task 发来站立请求，Gateway 可以记录请求，但 PolicyManager 必须等待入场准入，RT 不允许未知支撑下的保持。反馈/形态确认后，才能按 ActionGraph 准备站立 Action。

**怎么读 D0/D1/D2 的表**：先看 D0 的“决策/代价”，它回答为何这样做；D1.2 看“进程/周期/断链”，它回答放在哪；D2.1 看“唯一负责/不能做”，它回答谁有权。100/200 Hz 是【建议】而非 Collie 实测；双足和 HAL 能力是【待定】。

<!-- END_BLOCK: P1-OVERVIEW-01 -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ### D1.3 逻辑模块 -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P1-D1.3-MODULE-MAP -->

#### [V1.2-解释] D1.3 “逻辑模块”应该怎样映射到机器上

**模块**回答“某段代码负责什么”；**进程**回答“故障隔离在哪里”；**线程**回答“什么时候运行”。下表不增加进程：

| 模块 | 进程/线程 | 输入→输出 | 不能做 |
|---|---|---|---|
| MotionApiAdapter / PolicyManager / ActionGraph | `mc_gateway` / rpc & orchestration | 已鉴权 ActionRequest→准备事务 | 等 RT 返回/发关节 |
| Registry / ManifestValidator | Gateway + Worker loader | 静态资产→可预加载 Runner | 实时热加载 |
| ObsBuilder / Runner / Inference / Codec | `mc_runner_worker` / 100 Hz step | Snapshot+Ref→Candidate | 写 HAL |
| Snapshot / VelocityArbiter / SwitchCoordinator | `mc_rt` / 200 Hz | HAL反馈+最新速度/事务→有效状态+Epoch | 同步等待Worker |
| JointMux / ModeTransition / OutputGuard | `mc_rt` / 200 Hz | 候选→唯一合法 JointTarget→HalCommand | 直接改业务 Graph |
| SafetyKernel | `mc_safety` / 100 Hz | 反馈健康/平台限制→SafetyLease | 第二正常 writer |
| HAL 接收/设备适配 | `device_hal` / 设备周期 | HalCommand→驱动+ACK | 选 Behavior |

**具体串联**：Task 的“站起来”先到 Gateway 取图和租约；Worker 准备候选；RT 在 5ms 拍决定提交；HAL 最后拒绝/接受。这个过程不是跨进程同步调用链；Worker 卡住，RT 不等。

`[V1.2-审阅注记]` V1.1 D1.2 的 100/200/1000 Hz 为设计目标，不能由这张模块映射表推断实际硬件能力。

<!-- END_BLOCK: P1-D1.3-MODULE-MAP -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ### D2.5 ControlLease（V1.1 合并） -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P1-D2.5-FOUR-KEYS -->

#### [V1.2-图] 四钥匙放在完整路径上

```mermaid
flowchart LR
 T["Task/Nav"] --> S["Session\n认人"] --> C["ControlLease\n占运动scope"] --> G["Gateway\n编排"] --> W["Worker\n算候选"] --> R["RT\n验SafetyLease"] --> H["HAL\n验writer lease"]
 M["mc_safety"] -.->|"短时许可"| R
```

**四个时效不可以合并**：会话失效阻断新的来源；ControlLease 失效触发获批制动/phase fallback；SafetyLease 失效禁正常关节候选；HAL writer 失效设备拒收，实际输出依赖硬件保护。遥控抢占导航必须撤旧租并确认停车，不能仅把 source priority 改成 90。

<!-- END_BLOCK: P1-D2.5-FOUR-KEYS -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ## D1. 架构总览 -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P1-D0-QUIZ -->

#### [V1.2-解释] D0 读完自测

1. Behavior 与 Runner 为什么分离？
2. 何谓“一个关节出口”？
3. 100/200Hz 是事实还是目标？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P1-D0-QUIZ -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ## D2. 领域模型 -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P1-D1-QUIZ -->

#### [V1.2-解释] D1 读完自测

1. 逻辑模块和进程是一回事吗？
2. 哪一条线在 Worker 挂死时不能阻塞？
3. HAL 怎样阻止第二个 writer？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P1-D1-QUIZ -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: # Collie 运控服务软件架构 V1.1 — Part 2（D3–D4） -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P1-D2-QUIZ -->

#### [V1.2-解释] D2 读完自测

1. 五个限界上下文如何走完站立请求？
2. Form=UNKNOWN 为什么不能 SAFE_HOLD？
3. 四种许可哪一种管资源独占？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P1-D2-QUIZ -->


完成度：100%（Part 1 解释盒、关系图、小故事、表格读法、对应 D 节自测与定位补丁已提供）。未完成/假设：没有修改 V1.1 决策；Collie 实机资产/硬件/时序仍待签收。

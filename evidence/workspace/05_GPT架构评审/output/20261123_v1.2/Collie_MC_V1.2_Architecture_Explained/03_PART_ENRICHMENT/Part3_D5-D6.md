FILE: 03_PART_ENRICHMENT/Part3_D5-D6.md
# V1.2 Part 3 可融合讲解补丁

> 只增加解释、读图说明与审阅注记；不改 V1.1 原始决策。每个块独立可粘贴，锚点指向 `v1.1/Full_D0-D16.md` 原始标题。应用时不要将 `FILE:` 行插入原文。


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: # Collie 运控服务软件架构 V1.1 — Part 3（D5–D6） -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P3-OVERVIEW-01 -->

#### [V1.2-解释] 本 Part 在全局的位置：用同一份反馈计算、合成、发令

```mermaid
flowchart LR
 H["HAL 反馈"] --> S["RT Snapshot"] --> O["Worker ObsSpec"] --> I["Inference/Runner"] --> C["ActionCodec"] --> M["RT JointMux/Guard"] --> H
```

| 解释盒 | 为什么／是什么 | 不是什么 | Running Example | 常见误解 |
|---|---|---|---|---|
| Snapshot | 一拍的不可变、带时效反馈 | 不是裸关节数组 | 跟随使用含 age/valid 的 joint+IMU | 数值为零不等于无效 |
| ObsSpec | 按训练定义对齐 tensor | 不是只写输入维度 | 四轮 ONNX 把速度/关节按索引排列 | 历史顺序错模型仍可能返回数 |
| ActionSpec | 将 raw 输出转关节参考 | 不是安全限位 | `sign` 转一次规范方向 | `direction` 不能在 Codec 再执行 |
| JointMux/Guard | 合成所有权并限幅 | 不是“哪个输出最新就用哪个” | 手势不能覆盖承重关节 | Guard 不保证动态站稳 |
| HAL 合同 | 设备端验 seq/epoch/权限/时限 | 不是一个 JointTarget 字段表 | 过期命令拒收不续狗 | 软件 PASS 不等于固件已实现 |

**小故事**：导航产生速度，但 Worker 只接收到有效参考和 Snapshot；在 100 Hz 给出候选。RT 200 Hz 独立检查年龄与安全许可；只有合法目标形成 HalCommand，HAL 才可能让轮转动。断流时旧速度 TTL 失效并进入已批准制动路径。

**怎么读 D5/D6**：D5.7 的 7.6/10 ms 与 2.1/5 ms 是分开的预算，不能相加当同一同步调用；D6 接口先看字段单位/时效，再看拒收。1 kHz 设备频率与时统/驱动能力为【待定】。

<!-- END_BLOCK: P3-OVERVIEW-01 -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ### D5.7 10 ms/200 Hz 预算 -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P3-D5.7-TIME-READ -->

#### [V1.2-解释] 10 ms 控制链不等于“推理后才运行 5 ms RT”

```text
Worker: |—— Obs 0.8 —— Model ≤5 —— Codec 0.5 —— 其余 ≤1.3 ——|（7.6 / 10ms【建议】）
RT:     |—— 2.1 / 5ms ——|      |—— 2.1 / 5ms ——|      |—— ... ——|
HAL:    |—— 目标设备循环约1ms【待定】——|...  不接受非法seq/epoch/deadline
```

RT 只读**已就绪且未过期**候选；Worker 在 RT 第一次取数时仍算着也不会被等待。超过 `deadline` 后丢弃候选，旧候选只能在获批 `max_hold_ns` 内使用并整形，之后走安全路径。2.1/7.6 ms 是各自线程预算，**不是 Collie 实测 WCET**。

<!-- END_BLOCK: P3-D5.7-TIME-READ -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ### D6.1 对外收敛 -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P3-D6.1-HAL-BRIDGE -->

#### [V1.2-解释] 从领域目标到设备合同差了什么

`JointTargetArray` 只是规范关节目标；`HalCommand` 除 joints，还必须有 `boot_id/writer_id/seq/action_epoch/deadline_ns/payload_crc/mode_plan_id`，设备用它确认**由谁、在什么版本、什么期限内**接管。`HalStatus` 带 `ack_event_seq/seq_ack/accepted/reject_reason/hal_state/active_epoch/watchdog_state`；拒收不能续狗。

| 看起来相似的字段 | 唯一使用场合 | 不得混用 |
|---|---|---|
| `RequestHeader.timeout_ms` | 外部 RPC 相对超时，Gateway 收到后一次换算 | 不能冒充内部 `deadline_ns` |
| `ScheduledAction.deadline_ns` | Gateway/RT 相容单调时钟的绝对截止 | 不跨不同主机单调时钟直接相减 |
| `BodyVelocityRef.ttl_ms` | 速度来源有效窗 | 不等于 SafetyLease 30 ms |
| `ActionEpoch` | 当前普通 Action 接管版本 | 不是 ControlLease seq |

唯一协议事实源：`proto/collie_mc_v11.proto`；唯一 HAL 行为合同：附录 A。

<!-- END_BLOCK: P3-D6.1-HAL-BRIDGE -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ## D6. 上下游字段级接口 -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P3-D5-QUIZ -->

#### [V1.2-解释] D5 读完自测

1. Snapshot 为什么需要每源时间戳？
2. sign 与 RobotDescription.direction 分别在哪执行？
3. RT 为什么不能等 7.6ms Worker 推理结束？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P3-D5-QUIZ -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: # Collie 运控服务软件架构 V1.1 — Part 4（D7–D8） -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P3-D6-QUIZ -->

#### [V1.2-解释] D6 读完自测

1. timeout_ms、deadline_ns、ttl_ms 有何区别？
2. HalCommand 比 JointTargetArray 多哪类字段？
3. 失 ACK 后为什么不能重发相同 seq？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P3-D6-QUIZ -->


完成度：100%（Part 3 解释盒、关系图、小故事、表格读法、对应 D 节自测与定位补丁已提供）。未完成/假设：没有修改 V1.1 决策；Collie 实机资产/硬件/时序仍待签收。

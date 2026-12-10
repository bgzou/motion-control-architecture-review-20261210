FILE: 03_PART_ENRICHMENT/Part6_D13-D16.md
# V1.2 Part 6 可融合讲解补丁

> 只增加解释、读图说明与审阅注记；不改 V1.1 原始决策。每个块独立可粘贴，锚点指向 `v1.1/Full_D0-D16.md` 原始标题。应用时不要将 `FILE:` 行插入原文。


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: # Collie 运控服务软件架构 V1.1 — Part 6（D13–D16） -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P6-OVERVIEW-01 -->

#### [V1.2-解释] 本 Part 在全局的位置：架构变成任务、证据、拍板

```mermaid
flowchart LR
 A["D13：做了什么决策"] --> B["D14：还有哪些风险"] --> C["D15：按哪些阶段交付"] --> D["D16：谁凭什么签收"]
```

| 解释盒 | 为什么／是什么 | 不是什么 | Running Example | 误解 |
|---|---|---|---|---|
| ADR | 记录做某选择的原因和代价 | 不是已完成验收 | 为什么只允许 RT 写 HAL | 决策通过≠实现通过 |
| 风险表 | 追踪未冻结事实和阻断级别 | 不是能删的备注 | 双足支撑未知→禁 Q2B | 不能以 T1 代 Collie |
| P0–P5 | 先影子/单动作，后切换/安全/形态/量产 | 不是任意团队都能12周完成 | 先验证 quad_stand 再开放 Q2B | 路线图不是安全批准 |
| 开放边 | 某个 from→to 的机型/版本/工况签收 | 不是一次跑通所有边 | QuadStop→Q2B 需逐phase试验 | 一条边开放不代表所有方向开放 |
| Checklist | 把“设计里写了”变成可复核证据 | 不是勾全绿的展示页 | HAL watchdog 要硬件测试证据 | 36 SIL 不能冒充 HIL |

**小故事**：项目经理想公开演示双足，先查 D13 的设计、D14 的资产和 HAL 风险、D15 的阶段门，再用 D16 第 11/17/20 条查 Q2B phase、时序、批准边。任何一项缺 HIL/本体签收，保持 DISABLED。

**怎么读 D13–D16**：ADR 负责说明为什么；风险表给责任/关闭办法；路线图给前置条件；Checklist 的“是”必须绑定可复核证据，不是基于主观信心。

<!-- END_BLOCK: P6-OVERVIEW-01 -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ## D15. 实施路线、人力、迁移与回滚 -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P6-D15-GATES -->

#### [V1.2-解释] 为什么路线图不能按“功能越多越好”排序

| 门 | 代表 Running Example 哪一段 | 退出证据 | 不过就怎样 |
|---|---|---|---|
| P0 影子 | 不接电机、仅算候选 | Schema/Golden/回放/0正常HAL写 | 不能切 writer |
| P1 单 Action | 有条件站立/行走 | 真实 HAL watchdog + HIL + 限能场景 | 不开放下一动作 |
| P2 切换/Overlay | 站立↔行走、普通切换 | 所有开放边正反例 + 旧 Epoch 0 接受 | 禁切换 |
| P3 安全联锁 | 急停、杀进程、失租 | 逐故障 HIL/硬件证据 | 停止真实运动 |
| P4 变形 | QuadStop→Q2B→Balance→B2Q | 每 phase 资产、净空、支撑、Fallback 签收 | 保持 DISABLED |
| P5 量产 | 现场 OTA/安全/追踪 | 发布签名和长期回归 | 仅内部试验 |

**关键风险**：V1.1 `can_exit` 的 pre-step READY 竞态必须先在编码/测试中解决，不能因已完成“路线图设计”而跳过。P0–P5 的估期是组织规划，不是实机开放许可。

<!-- END_BLOCK: P6-D15-GATES -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ## D14. 风险与未决 -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P6-D13-QUIZ -->

#### [V1.2-解释] D13 读完自测

1. ADR 是设计决策还是验收证据？
2. 哪条 ADR 保证 RT 是唯一正常写者？
3. 改变硬件平台时哪个 ADR 需要重审？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P6-D13-QUIZ -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ## D15. 实施路线、人力、迁移与回滚 -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P6-D14-QUIZ -->

#### [V1.2-解释] D14 读完自测

1. 双足支撑方式未冻结阻断什么？
2. 哪个风险必须由电气/HAL 签发？
3. 为什么不能用 T1 数据填写 Collie 限额？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P6-D14-QUIZ -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ## D16. 给非软件背景决策者的 20 项 Checklist -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P6-D15-QUIZ -->

#### [V1.2-解释] D15 读完自测

1. 影子双跑可以两个 writer 吗？
2. 哪些阶段需要真实 HIL？
3. 回滚为什么不能沿用旧 Epoch？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P6-D15-QUIZ -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ## V1.1 自评与残留 -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P6-D16-QUIZ -->

#### [V1.2-解释] D16 读完自测

1. Checklist 中“是”凭什么证据？
2. 软件 36 PASS 能给第3项填“是”吗？
3. 哪个未闭环 P0 必须带进编码？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P6-D16-QUIZ -->


完成度：100%（Part 6 解释盒、关系图、小故事、表格读法、对应 D 节自测与定位补丁已提供）。未完成/假设：没有修改 V1.1 决策；Collie 实机资产/硬件/时序仍待签收。

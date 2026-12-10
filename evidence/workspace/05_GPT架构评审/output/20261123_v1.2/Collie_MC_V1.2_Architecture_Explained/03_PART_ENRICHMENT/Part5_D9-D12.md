FILE: 03_PART_ENRICHMENT/Part5_D9-D12.md
# V1.2 Part 5 可融合讲解补丁

> 只增加解释、读图说明与审阅注记；不改 V1.1 原始决策。每个块独立可粘贴，锚点指向 `v1.1/Full_D0-D16.md` 原始标题。应用时不要将 `FILE:` 行插入原文。


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: # Collie 运控服务软件架构 V1.1 — Part 5（D9–D12） -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P5-OVERVIEW-01 -->

#### [V1.2-解释] 本 Part 在全局的位置：怎样让新动作能可靠发布、回放、拒绝

```mermaid
flowchart LR
 RD["RobotDescription"] --> SYS["Graph/Safety/System"] --> MF["Bundle/Manifest"] --> AS["model+ObsSpec+ActionSpec+Golden"] --> CI["Schema/Golden/签名"] --> RT["Worker候选→RT准入"]
 BB["黑匣子/Replay"] -.-> CI
```

| 解释盒 | 为什么／是什么 | 不是什么 | Running Example | 误解 |
|---|---|---|---|---|
| 四级配置 | 让本体、系统、Action、策略各有唯一权威 | 不是四个 YAML | quad_stop 需模型/规格/守卫/Golden/签名 | 只交 ONNX 不叫 Action |
| Release/asset_state | 区分“获准发布”和“运行时是否可用” | 不是一个枚举 | CANDIDATE 不能 ACTIVE | AVAILABLE 也不代表站稳 |
| Golden | 训练端到部署端的逐维期望向量 | 不是现场日志 | 16维演示数据可检查映射 | Golden PASS 不证明安全 |
| 黑匣子 | 故障前后带时钟的每拍记录 | 不是磁盘同步写日志 | Q2B 失败后重放时序 | 128MiB 非实测 |
| SIL/HIL/网安 | 区分软件合同、硬件证据、授权来源 | 不是 36 次真实系统测试 | 重放旧 seq 和资产篡改 | 有 CRC 不等于鉴权 |

**小故事**：准备部署 `quad_stop`，先验标定/系统图/Manifest/模型规格/Golden，然后发布签名；切换失败时黑匣子给出 Snapshot→候选→HAL 拒收的证据。示例 release=CANDIDATE，不允许把它当真实 Collie 资产运行。

**怎么读 D9–D12**：D9 按文件依赖先后读；D10 的 128 MiB/40s 先看记录速率预算；D11 按 Unit→SIL→HIL→实机签收读；D12 先看身份/信任边界再看攻击类型。

<!-- END_BLOCK: P5-OVERVIEW-01 -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ### D9.1 四级配置 -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P5-D9.1-FULL-ACTION-PACK -->

#### [V1.2-解释] 一份完整 `quad_stop` Action 包有哪些文件

```text
release/quad_stop-demo-CANDIDATE/
  robot/robot_description.yaml + calibration.yaml       [①本体：真实映射]
  system/action_graph.yaml + velocity_sources.yaml     [②系统：合法路径/来源]
  system/safety_limits.yaml + deployment.yaml           [②系统：限额/周期]
  bundles/quad_stop.yaml                                [③Action：Primary/owns]
  manifests/quad_stop.yaml                              [③Action：两维Runner/资产/guard]
  models/quad_stop.onnx.placeholder                      [④策略：不存在真实权重]
  specs/quad_stop_obs.csv + quad_stop_action.csv         [④策略：逐维映射]
  golden/quad_stop_fixture.json                          [④策略：期望向量]
  release_manifest.yaml                                 [签名/哈希/发布状态]
```

**引用顺序**：Release→RobotDescription/校准→System Graph/Safety→Bundle→RunnerManifest→模型+Obs/ActionSpec→Golden→验证→AVAILABLE。**本教学包 release=CANDIDATE、模型/哈希占位，不可部署**。四层不是四个文件，关节方向由 RobotDescription/HAL 适配一次，不能让策略重复定义。

| 字段 | 回答的问题 | 若错了怎样 |
|---|---|---|
| `runner.execution_kind/behavior_role/class_id` | 用哪类算候选？ | Registry 禁模糊回退 |
| `tensor_io+ObsSpec+ActionSpec` | 每一维读写什么？ | 模型错配禁运行 |
| `owns` + Bundle | 哪些关节归主/叠加？ | mask 冲突禁止激活 |
| `entry/exit/completion` | 何时进/何时可出/何时稳定？ | WAIT/REFUSE/超时保护 |
| `golden` + SHA + `release.status` | 是否能证明与发布资产一致？ | BROKEN/CANDIDATE 不运动 |

`[V1.2-审阅注记]` V1.1 评审指出 ModeTransitionPlan、Factory 矩阵、HAL capability 未全部机器化；本段没有虚构已经可校验的 schema。

<!-- END_BLOCK: P5-D9.1-FULL-ACTION-PACK -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ### D10.2 黑匣子容量（唯一 128 MiB） -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P5-D10.2-MEASURE -->

#### [V1.2-解释] 为什么 128 MiB 不等于无条件能回放

按 V1.1 预算，全活跃 Worker 合计 819200 B/s，RT 51200 B/s，总 870400 B/s≈0.8301 MiB/s；40 秒需要约 33.20 MiB，128 MiB 总环预留 16 MiB 后还有 112 MiB 记录区。**2.8 MiB/s** 是完整 30+10s 窗的准入上限，不是实测写速率。Overlay 增大 tensor 或样本时，必须重算实际编码带宽并检查“故障前窗口仍完整”，不能仅凭内存尺寸宣称回放可用。RT 不同步落盘。

<!-- END_BLOCK: P5-D10.2-MEASURE -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ### D11.1 测试金字塔与门槛 -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P5-D11.1-SIL-HIL -->

#### [V1.2-审阅注记] “36/36 通过”究竟证明了什么

V1.1 的 `check_examples` 12 项、`hal_contract_sil` 9 项、`init_and_lease_sil` 11 项、`check_doc_contracts` 4 项，共 36 项属于**SIL模型/合同、配置样例、文档一致性**。其中 FakeHal 只证明拒收分支模拟逻辑，不能证明电机总线独立超时。发布流程必须区分：Unit/Schema→Golden/Replay→故障注入→真实 HAL HIL→限能/封闭真机→每条边签收。

当前阻断编码/评审的重点 P0：`can_exit` 已封 READY 后在 `step` 中出故障或挂死，不能允许 RT 提交；生产路径应新增相应竞态注入，`0 次错误提交` 才能关闭 P0。

<!-- END_BLOCK: P5-D11.1-SIL-HIL -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ## D10. 可观测性、黑匣子与回放 -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P5-D9-QUIZ -->

#### [V1.2-解释] D9 读完自测

1. 四级配置各自拥有哪类事实？
2. CANDIDATE 能否 ACTIVE？
3. Manifest 缺真实 Golden/ModePlan 还能上线吗？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P5-D9-QUIZ -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ## D11. 测试、故障注入与签收 -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P5-D10-QUIZ -->

#### [V1.2-解释] D10 读完自测

1. Golden 与现场黑匣子为什么不能互相替代？
2. 为什么 128MiB 要按所有活跃模型重算？
3. 如何知道故障窗口没被覆盖？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P5-D10-QUIZ -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ## D12. 网络安全与供应链 -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P5-D11-QUIZ -->

#### [V1.2-解释] D11 读完自测

1. 36/36 是什么类型的测试？
2. HIL 的 HAL watchdog 测什么波形？
3. ActionGraph 每条边凭什么开放？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P5-D11-QUIZ -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: # Collie 运控服务软件架构 V1.1 — Part 6（D13–D16） -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P5-D12-QUIZ -->

#### [V1.2-解释] D12 读完自测

1. writer_id 为何不是身份凭据？
2. CRC 为什么不是签名？
3. OTA 激活中如何防旧 Epoch 自动恢复？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P5-D12-QUIZ -->


完成度：100%（Part 5 解释盒、关系图、小故事、表格读法、对应 D 节自测与定位补丁已提供）。未完成/假设：没有修改 V1.1 决策；Collie 实机资产/硬件/时序仍待签收。

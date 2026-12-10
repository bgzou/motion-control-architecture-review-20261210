FILE: 03_PART_ENRICHMENT/Part2_D3-D4.md
# V1.2 Part 2 可融合讲解补丁

> 只增加解释、读图说明与审阅注记；不改 V1.1 原始决策。每个块独立可粘贴，锚点指向 `v1.1/Full_D0-D16.md` 原始标题。应用时不要将 `FILE:` 行插入原文。


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: # Collie 运控服务软件架构 V1.1 — Part 2（D3–D4） -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P2-OVERVIEW-01 -->

#### [V1.2-解释] 本 Part 在全局的位置：选择动作，并只提交一次

```mermaid
flowchart LR
 G["Gateway：PolicyManager/Graph"] --> W["Worker：Runner/Manifest/候选"] --> R["RT：Epoch/JointMux"] --> H["HAL"]
 V["ControlLease/Session"] -.-> G
 S["SafetyLease"] -.-> R
```

| 解释盒 | 为什么／是什么 | 不是什么 | Running Example | 常见误解 |
|---|---|---|---|---|
| Runner | 不同算法共用 load/enter/step/exit 接口 | 不是一个进程或一个电机 writer | 四轮 ONNX 与 Q2B 使用不同 Runner | 类名不是工厂判据 |
| Manifest | 静态身份、输入输出和守卫合同 | 不是 ONNX 文件本身 | Q2B 无真实资产则 DISABLED | “有模型”不等于可加载 |
| ActionGraph | 合法动作间的有向边 | 不是安全状态图 | Drive→Stop→Q2B | Graph 通过不等于支撑通过 |
| Epoch | RT 本地切换的唯一版本号 | 不是直接给 Worker 切权限 | Q2B 提交后旧 Drive 候选失效 | PREPARE 不等于 COMMIT |
| ControlLease | 正常运动 scope 的独占权 | 不是 SafetyLease/设备 writer | Nav 失租先停车再换 RC | 有优先级不等于可同时授租 |

**小故事**：“变双足”到达 Gateway 时，系统先查 Session/ControlLease/合法边和资源，Worker 提前准备 Q2B，RT 每 5 ms 检查候选/退出判据/SafetyLease/HAL pending，全部满足才换 Epoch；目前 Q2B 未获真实批准，动作入口必须拒绝。

**怎么读 D3/D4**：D3.3 的两维表先按“怎么计算”找行、再按“要完成什么”找列；D4.4 先看“来源权限”，再看租约；D4.5 先分 PREPARE 与 COMMIT。`can_exit` pre-step READY 已知 P0 **未修**。

<!-- END_BLOCK: P2-OVERVIEW-01 -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ### D3.3 八类 Runner 与二维工厂（V1.1） -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P2-D3.3-EIGHT-MATRIX -->

#### [V1.2-解释] 八类 Runner 到底是哪八类、怎样唯一选

| 场景 | `(ExecutionKind,BehaviorRole)` | class | 什么时候用 / 为什么 | 不能误用作 |
|---|---|---|---|---|
| 经典四轮 | CLASSICAL,LOCOMOTION | WheelDriveRunner | 经典轮腿速度控制 | ONNX 通用承载 |
| RL 四轮 | ONNX,LOCOMOTION | RlLocomotionRunner | 动态速度策略 | 只因为“Wheel”改类 |
| Q2B/B2Q | ONNX/CLASSICAL/PLAYBACK,TRANSITION | TransitionRunner | phase/接触/退路 | 线性插值过渡 |
| 动态双足 | ONNX/BALANCE 或 CLASSICAL/BALANCE | BalanceRunner | 持续稳定控制 | 静态 Pose 替代 |
| 已确认静态站姿 | CLASSICAL,POSE | ClassicalPoseRunner | 有限姿态/增益控制 | 未知支撑保持 |
| 受限恢复 | ONNX/CLASSICAL,RECOVERY | RecoveryRunner | 安全批准+净空检查 | 用户任意翻身 |
| 轨迹播放 | PLAYBACK,POSE | PlaybackRunner | 已验时标轨迹 | 持续闭环平衡 |
| 手势 | CLASSICAL/PLAYBACK,OVERLAY | OverlayRunner | 仅不冲突 mask | 覆盖 Balance 的承重臂 |

**选择方法**：确定训练/经典/轨迹机制→确定行为角色→在 Registry 查 **唯一** class/backend 白名单→检查 Manifest/资产签发/owns_mask→实例化。二维格不等于 24 个可用实现；同一个 TransitionRunner 可以承载多种 backend。所有 Q2B/B2Q/Balance/Recovery 目前无 Collie 实证资产，仍禁用。

<!-- END_BLOCK: P2-D3.3-EIGHT-MATRIX -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ### D3.7 三条关键时序 -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P2-D3.7-ARROWS -->

#### [V1.2-解释] 三图该从哪条箭头读起

| 图 | 先看参与者 | 核心 1→2→3→4→5 | 必须补上的失败支路 |
|---|---|---|---|
| 正常单拍 | HAL/RT/Worker/Inference | 反馈→Snapshot→Obs/推理→候选→RT Guard/HAL | Worker 慢/NaN/旧 epoch→丢弃，不阻塞 RT |
| Q2B 切换 | Task/Policy/Worker/RT/HAL | 请求→Graph路径→目标预热→`PREPARE_EPOCH`→RT提交 | 任一 guard/ACK/Lease 失效→WAIT 或保护 |
| 急停/反馈过期 | EStop/Safety/RT/HAL | 硬件直接保护→Safety锁存→撤Lease→RT禁候选→设备保护 | RT自身死亡→HAL独立watchdog |

**读图六步**：①找触发者；②看横向参与者；③按纵轴读请求/异步回执；④把每条箭头翻译成具体结构；⑤记住 RT 仍每 5 ms 自己运行；⑥写明超时、拒绝、设备失联分支。100 Hz Worker 与 200 Hz RT 不同步等待；约 1 kHz 驱动是【待定】。

`[V1.2-审阅注记][P0-必须闭环]` V1.1 `D3.5` 在 `step()` 前封存 READY，之后 step 可能进入不可中断 phase/NaN/挂死；RT 即使校验 `valid_until` 仍可能错误提交。必须先补“已 READY→step 挂死50ms/NaN/phase变更→RT 0次提交/旧 Epoch 0次接受”的生产路径测试。推荐只在 `step` 成功完成后发布 READY 并绑定完成/phase/fault 序号；**本补丁仅标注，不修改 V1.1 行为**。

<!-- END_BLOCK: P2-D3.7-ARROWS -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ### D4.4 请求仲裁、来源与 ControlLease -->
<!-- MODE: insert-after -->
<!-- BLOCK_ID: P2-D4.4-LEASE-BOUNDARY -->

#### [V1.2-解释] “有优先级”为什么不等于“拿到方向盘”

| 情况 | Gateway 结果 | RT 行为 | 谁兜底 |
|---|---|---|---|
| Nav lease 有效、速度 seq/TTL 有效 | 允许同 scope 的当前 owner | 接纳有效速度参考 | Guard/HAL |
| 遥控请求抢占 | 先 REVOKE Nav、停车/稳定后授权 RC | 在切换窗口禁止两来源同时生效 | Safety/HAL |
| Nav 失联超 TTL | ControlLease 不续或过期 | 无新有效速度，按批准制动 | HAL/硬件 |
| SafetyLease 已过期 | 即使 ControlLease 有效也不能继续正常运动 | 拒绝正常候选 | HAL看门狗 |

ControlLease 的角色是资源仲裁，SafetyLease 是此刻运动许可，HAL writer lease 是对设备的独占写入；三个“Lease”不能合并。

<!-- END_BLOCK: P2-D4.4-LEASE-BOUNDARY -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: ## D4. PolicyManager、ActionGraph、ActionBundle -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P2-D3-QUIZ -->

#### [V1.2-解释] D3 读完自测

1. ONNX四轮 Action 对应哪一个 Runner 类？
2. can_exit 的 pre-step READY 为什么仍是 P0？
3. Runner 能在 step 中直接发电机吗？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P2-D3-QUIZ -->


<!-- TARGET: v1.1/Full_D0-D16.md -->
<!-- ANCHOR: # Collie 运控服务软件架构 V1.1 — Part 3（D5–D6） -->
<!-- MODE: insert-before -->
<!-- BLOCK_ID: P2-D4-QUIZ -->

#### [V1.2-解释] D4 读完自测

1. ActionGraph nodes 能放 ESTOP 吗？
2. ControlLease 被抢占时能立刻采用新速度吗？
3. 新 Epoch HAL 拒收能直接回旧 Runner 吗？

> 本节检查的是是否真正理解“输入→责任人→输出→失败兜底”，不是要求机械记忆字段。

<!-- END_BLOCK: P2-D4-QUIZ -->


完成度：100%（Part 2 解释盒、关系图、小故事、表格读法、对应 D 节自测与定位补丁已提供）。未完成/假设：没有修改 V1.1 决策；Collie 实机资产/硬件/时序仍待签收。

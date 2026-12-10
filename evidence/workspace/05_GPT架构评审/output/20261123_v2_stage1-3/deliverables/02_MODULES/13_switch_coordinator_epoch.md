# 第2篇 核心模块

# 第13章 SwitchCoordinator 与 ActionEpoch

> **本章位置**：R0t/R1d：RT 切换事务与唯一活动 Epoch。本章沿用已确认的 Stage 1 C/R/X 结点编号和接口 E/I 编号；产品接口不在此重新定义字段。

> **Reading Example**：上电 `INIT/UNKNOWN` 后，task_engine 经 E01 申请 `quad_stand`；成功受理不等于站稳。随后 Nav/RC 经 E03/E05 申请有效速度输入，而 Q2B/B2Q、Balance 仍未开放。以下只描述已批准的设计合同，不宣称 Collie 硬件通过。

## 13.1 一句话职责

**SwitchCoordinator 在每个 5 ms RT 拍边界独立验证可退出、目标准备、资源、安全和 HAL 预备条件，决定是否提交新的 ActionEpoch；ActionEpochStore 保存唯一活动代数。**异步准备可以由 Gateway 和 HAL 参与，但 RT 不阻塞等待任一方。

## 13.2 在总图的位置（“你在这里”裁图）

本图只截取第1篇同一张静态或运行面主图的有关主节点，保留 **C0/C1/C2/R0/R1** 代码和原有含义。黄色节点为本章焦点；一个 R0w/R0t 框里的多个逻辑模块不是多个线程。

```mermaid
flowchart LR
 subgraph RUN["运行面 R0：第1篇运行主图裁图"]
  WORK["R0 Worker + Runner"]
  RT["R0 mc_rt：Snapshot / Arbiter / Switch / Mux / Guard"]
  SAF["R0 SafetyKernel"]
  HAL["R0 HAL/device_hal"]
  WORK -->|I12/I13：非阻塞候选/退出| RT
  RT -->|I10/I11：快照/参考| WORK
  SAF -.->|authorizes：I14 SafetyLease| RT
  RT -->|I18：normal writer only| HAL
 end
 classDef focus fill:#fff2c1,stroke:#ba7a12,stroke-width:3px,color:#1b1b1b
 class RT focus
```

**读图三句**：横向表示相邻定义或运行主体的已批准关系；纵向表示一处主节点内部的逻辑职责。实线表示运行数据或定义面读/查，虚线表示引用、实例化或许可（不是同步调用）；旁路保护不参与普通 Action 切换。失败时本章只拒绝/失效自己的结果，后继 RT/HAL 仍按自身设备安全合同保护。

## 13.3 做什么／不做什么

| 本章逻辑模块 | 负责 | 明确不负责 |
| --- | --- | --- |
| SwitchCoordinator | 读 I09 PreparedSwitch、I13 SealedExitDecision、I14 SafetyLease、I19 HAL 只读状态；发送 I16 PREPARE 并在条件满足后提交。 | 不代替 Worker can_exit、不用同步 RPC 等 HAL ACK、不能让 Gateway 直接改 Epoch。 |
| ActionEpochStore | 以单调代数标记唯一活动 Runner/Bundle，拒绝任何旧 epoch 候选；新 epoch 的首个设备命令与 HAL pending_epoch 合同对应。 | 不是 Manifest 版本号、不是外部任务 ID，不允许跨重启复用旧 boot 的 epoch。 |


## 13.4 内部设计

### 13.4.1 状态与数据所有权

| 逻辑模块 | 本模块拥有的数据、只读引用与生命周期 |
| --- | --- |
| SwitchCoordinator | REQUESTED/PREPARING/WAIT_EXIT/ENTERING/TRANSITIONING/STABILIZING/RUNNING 的有界事务镜像与不可用原因。 |
| ActionEpochStore | boot 范围内当前 active_epoch、目标 prepared_epoch、runner/owns/mode_plan 的固定身份，RT 独占写。 |


### 13.4.2 正常运行路径（同一个“站起来”示例）

1. 从 `quad_stand` 切换 `quad_drive`：Gateway I09 交目标准备，Worker I12 产首个有效候选；RT 在旧 epoch 仍活动期间异步发 I16，并从 I19 读取准备成功的 tx_id。

2. RT 只有在旧 Runner 新鲜且合法的 I13 READY、支撑/系统门/SafetyLease 允许、目标候选和 HAL pending_epoch 全部通过时，才在拍边界提交新 epoch 并经 I18 发送第一条新 Epoch HalCommand。

3. HAL 对首个**有效且已准备**的新 epoch 命令接受时，内部 active_epoch 从旧跳新并永久拒旧命令；本地 RT 提交与 HAL 设备接受不是跨进程瞬时全局事务。

### 13.4.3 失败路径与隔离边界

1. **P0（未修）**：Worker 在 `step` 前发布 READY，随后挂死/NaN/phase 变化可让 RT 错切。25 ms 时效只放大风险；本章必须禁止声称切换安全性已验收。

2. 如果 PREPARE 阶段超时/目标未就绪，旧 epoch 可在其自身安全条件满足时继续；若已经提交新 epoch 后 I18 被拒收或 I19 ACK 不新鲜，不得普通回滚到旧 Runner，必须走已批准设备/本地保护。

3. 如果切换还涉及控制模式，I17 的准备要与目标 pending_epoch/tx_id 绑定；不能先切 epoch 再临时补一个 mode，也不能将准备事件当 HAL 模式切换已生效。

### 13.4.4 线程、周期与内存

| 职责 | 真实位置 | 周期/时效 | 内存及故障隔离 |
| --- | --- | --- | --- |
| SwitchCoordinator | mc_rt.control_publish | 200 Hz / 5 ms | 有界 PREPARE/READY 只读 mailbox，固定重试次数、无等待。 |
| ActionEpochStore | 同一 RT 5 ms 线程独占写 | 只有受控提交时增代数 | 原子固定状态写；Candidate 和 HAL 都带 epoch 身份。 |
| HAL 准备路径 | device_hal 设备进程 | 事件级、状态镜像 I19 | 异步预备；设备 watchdog 不依赖 PM 成功。 |

**时序证据等级**：Collie 50 Hz Worker/20 ms、15 ms 预算，200 Hz RT/5 ms、ZOH、25 ms 候选与退出决策年龄、100 Hz Safety/30 ms Lease、HAL 独立 watchdog 建议 15 ms，均是【设计/建议】。未提供 Collie 真机 WCET 或独立驱动器 HIL 波形；T1 100 Hz 只能作另外平台的对照。

## 13.5 上游接口（逐模块子表）

**13.5.1 SwitchCoordinator 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I09](../03_INTERFACES.md#i09) | PreparedSwitch/Bundle | PolicyManager → RT | RT控制邮箱 | 使用既有合同的输入/证据；事件、绝对deadline_ns。失败：Graph/mask/新候选不符不提交。 |
| [I13](../03_INTERFACES.md#i13) | SealedExitDecision | Worker → RT | 封存mailbox | 使用既有合同的输入/证据；50Hz，≤25ms；seq差≤4【现行Schema】。失败：P0未修；pre-step READY 不可作为无条件批准。 |
| [I14](../03_INTERFACES.md#i14) | SafetyLease | SafetyKernel → RT | 只读SHM+撤销标志 | 使用既有合同的输入/证据；Safety100Hz/Lease30ms【设计】。失败：失租禁正常输出。 |
| [I19](../03_INTERFACES.md#i19) | HalStatus/ACK | device_hal → RT/Safety | 只读状态镜像 | 使用既有合同的输入/证据；≥200Hz【设计】。失败：拒收/ACK过期/状态故障进入保护。 |

**13.5.3 ActionEpochStore 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I09](../03_INTERFACES.md#i09) | PreparedSwitch/Bundle | PolicyManager → RT | RT控制邮箱 | 使用既有合同的输入/证据；事件、绝对deadline_ns。失败：Graph/mask/新候选不符不提交。 |
| [I16](../03_INTERFACES.md#i16) | HalEpochPrepare | RT → HAL | 特权IPC/状态镜像 | 使用既有合同的输入/证据；切换前异步，不等待。失败：缺prepared回执不得切Epoch。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 13.6 下游接口（逐模块子表）

**13.6.1 SwitchCoordinator 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I16](../03_INTERFACES.md#i16) | HalEpochPrepare | RT → HAL | 特权IPC/状态镜像 | RT 异步发送 HAL epoch PREPARE；提交前只读 I19 ACK，不同步等待。；切换前异步，不等待。失败：缺prepared回执不得切Epoch。 |
| [I18](../03_INTERFACES.md#i18) | HalCommand | 唯一mc_rt → device_hal | 独占设备SHM | 只批准交接状态；I18 仍由 McRtControlLoop 唯一发送，不另写设备。；200Hz/5ms，watchdog建议15ms【待验】。失败：旧seq/epoch/CRC/权限/过期拒绝且不续狗。 |

**13.6.3 ActionEpochStore 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I12](../03_INTERFACES.md#i12) | Candidate/JointTargetArray | Worker → RT | SPSC ring/SHM | 不产生 Worker 候选；仅验证/失效 I12 的 Epoch 归属。；50Hz；tick+15ms deadline，hold≤25ms。失败：旧epoch/NaN/mask/过期丢弃。 |
| [I18](../03_INTERFACES.md#i18) | HalCommand | 唯一mc_rt → device_hal | 独占设备SHM | 为 McRtControlLoop 的 I18 提供活动 epoch 版本，不单独发 I18。；200Hz/5ms，watchdog建议15ms【待验】。失败：旧seq/epoch/CRC/权限/过期拒绝且不续狗。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 13.7 与 MC 框架的连接

| 框架切面 | 只引用既有 E/I ID | 本章遵守的合同 |
| --- | --- | --- |
| 策略准备 | I09/I12/I13 | PreparedSwitch、首候选、旧 Runner 退出判据必须一起验证。 |
| 设备两阶段 | I16/I17/I19/I18 | 准备非阻塞；成功提交后不普通回旧策略。 |
| 安全许可 | I14/I29 | 本地和全局门控不代替退出判据。 |

**接口事实源**：第3篇 `03_INTERFACES.md` 对所有 ID 的生产者、消费者、数据字段、单位、超时、拒绝和权威源作一次定义。模块表只给参与责任；不在模块章新增 RPC、消息或字段。不允许以“同章”“同进程”为理由绕过已经分配好的边界。

## 13.8 关键不变量、失败模式与审核阻断

| 不可破坏的不变量 | 典型故障注入 | 必须发生的结果 |
| --- | --- | --- |
| Epoch 只能由 RT 提交 | Gateway 调 I09 后自行把 epoch+1 | 旧/新候选错归属，测试拒绝。 |
| 未准备不得接管 | 缺 I16 设备 tx_id ACK 仍下发新 epoch | HAL 拒收且 RT 保护。 |
| 提交后不可普通反悔 | 新 epoch 第一帧被 HAL 拒收，RT 继续旧输出 | 应进入保护，不恢复旧 Action 继续写。 |
| I13 不阻塞、且 P0 待修 | pre-step READY→模型挂死仍被采用 | 目标必须0错提交；现行版本未达到。 |
| 退出判断与安全抢占不同 | REFUSE 阻止硬件急停 | 硬急停 I21 直接生效。 |

**P0 上机阻断仍有效**：当前 V1.3 的 `can_exit` 在 `step()` 前封存 `READY`，然后模型可能挂死、NaN 或推进到不可中断 phase；RT 仍可能使用 25 ms 内的旧判断提交新 Epoch。本章没有修改该代码或协议，故不能把“已设计保护”说成“切换已安全”。涉及转态/动态平衡/实机运行的批准必须先关闭 P0，并在真实设备上分别验证 HAL/Safety 保护。

## 13.9 配置、资产、测试与证据

| 测试切面 | 输入/注入 | 通过条件或不能声称 |
| --- | --- | --- |
| Epoch 竞争 | 晚到 Worker 候选、重复 I09、旧 boot/runner | 新 epoch 接受后 0 条旧 epoch normal 通过。 |
| 设备准备 | 错误 pending_epoch、tx_id 混用、准备超期 | 不提交/设备拒收，RT 保护正确。 |
| 提交后故障 | 首条 I18 失败、ACK 丢失、HAL 不 ACTIVE | 不普通回旧 Runner，锁存故障。 |
| P0 故障注入 | READY→step 50ms hang/NaN/phase 变化 | 必须 0 错误提交；修复前不准开放危险切换。 |
| 不同模式组合 | I16 与 I17 共用事务/未准备 | 交接失败不制造模式突变。 |

**验收级别**：Schema、CI、Golden 和 SIL 只能证明软件合同；驱动器独立 watchdog、实时截止、真实摩擦/支撑、急停停止方式需设备 HIL/实际签发证据。资产示例中任何非 Collie 16 关节夹具均不可用于真实关节发令。

## 13.10 常见误解：回到 Running Example

1. “PolicyManager 选好了 Action，Epoch 就自然改变。”——仅 RT 复核后提交。

2. “两阶段提交意味着 RT/HAL 全局同时成功。”——设备接受与 RT 本地提交分开，失败必须保护。

3. “READY 25 ms 有效就说明最近一步正确结束。”——pre-step READY 当前仍是 P0。

4. “REFUSE 表示机器人永远不能停。”——只是正常 Action 切换不可退出，硬急停不受其阻挡。

**本章收口**：读者应能在 `quad_stand` 请求中指出本章实际位置、上游及下游 E/I ID、失败导致哪个“正常运动不准入”结果，并能说明为何这仍不构成实机批准。

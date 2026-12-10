# 第2篇 核心模块

# 第12章 VelocityArbiter

> **本章位置**：R0t：mc_rt 内 VelocityArbiter，不是产品 source 表。本章沿用已确认的 Stage 1 C/R/X 结点编号和接口 E/I 编号；产品接口不在此重新定义字段。

> **Reading Example**：上电 `INIT/UNKNOWN` 后，task_engine 经 E01 申请 `quad_stand`；成功受理不等于站稳。随后 Nav/RC 经 E03/E05 申请有效速度输入，而 Q2B/B2Q、Balance 仍未开放。以下只描述已批准的设计合同，不宣称 Collie 硬件通过。

## 12.1 一句话职责

**VelocityArbiter 在 RT 200 Hz 拍内，把已经通过 Gateway Adapter 的连续速度变成唯一、可验证的新鲜 MotionReference。**它同时复核产品 I30 输入源权与内部 I05 资源权，但不亲自办理 E03 来源登记，也不取代 task_engine 的任务决策。

## 12.2 在总图的位置（“你在这里”裁图）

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

## 12.3 做什么／不做什么

| 本章逻辑模块 | 负责 | 明确不负责 |
| --- | --- | --- |
| VelocityArbiter | 消费 I02/I03、I05/I30/I29 的只读状态，执行 seq/TTL/frame/限速与来源有效性检查，产生 I11 给 Worker。 | 不管理 E03 产品 priority 表，不改变 I05 lease 授予，不直接发布 I18。 |


## 12.4 内部设计

### 12.4.1 状态与数据所有权

| 逻辑模块 | 本模块拥有的数据、只读引用与生命周期 |
| --- | --- |
| VelocityArbiter | 每个允许来源最新 seq/接收时刻/有效参考、有效来源镜像版本、速度限幅/整形状态、上次安全输出。 |


### 12.4.2 正常运行路径（同一个“站起来”示例）

1. 跟随由 task_engine/技能执行器先经 E03 声明产品 `follow` 输入源；E05 到 Gateway 变成 I02。VelocityArbiter 先看 I30 的有效持源，再确认 scope 中 I05 ControlLease 有效，且 I29 SystemGate、I14 安全许可不阻断。

2. 通过以上检查后，RT 形成当拍有效 MotionReference I11；Worker 50 Hz 只读取当前采样。较快的 E05 不代表模型随之提速；相同参考在几个 Worker tick 中保持需受单包 TTL 约束。

3. RC 是授权手柄/遥控器，走 E03/E05→I03，仍需资源 lease。高优先级只能决定来源选择，不能获得 SafetyLease 或 HAL writer。

### 12.4.3 失败路径与隔离边界

1. 产品源可能尚有 1000 ms 续租窗口，但最近一个 E05 速度帧已过短 TTL，此时必须按批准制动包络归零，不能等产品源 1 秒失效。

2. I05 500 ms/150 ms 内部 lease 失效、I30 DISABLED 或 SystemGate NOT_READY 时都必须拒收新的运动参考并触发停车/保护，不能取另一来源历史速度自动填充。

3. ROS/DDS 乱序、source 冒用、frame 转换时标失配或数值非有限时拒收并计数；任何时间戳跨板比较都需要已验证映射。

### 12.4.4 线程、周期与内存

| 职责 | 真实位置 | 周期/时效 | 内存及故障隔离 |
| --- | --- | --- | --- |
| VelocityArbiter | mc_rt.control_publish | 200 Hz / 5 ms | 固定 16-source 上界【建议】，每来源最新值；无动态队列。 |
| Source/Lease 管理 | mc_gateway 非实时（第4/5章） | E03/E05/I05 事件与续租 | RT 仅读 I05/I30 固定镜像，不等同步 ACK。 |

**时序证据等级**：Collie 50 Hz Worker/20 ms、15 ms 预算，200 Hz RT/5 ms、ZOH、25 ms 候选与退出决策年龄、100 Hz Safety/30 ms Lease、HAL 独立 watchdog 建议 15 ms，均是【设计/建议】。未提供 Collie 真机 WCET 或独立驱动器 HIL 波形；T1 100 Hz 只能作另外平台的对照。

## 12.5 上游接口（逐模块子表）

**12.5.1 VelocityArbiter 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I02](../03_INTERFACES.md#i02) | BodyVelocityRef — Nav/Follow | Gateway.VelocityAdapter → RT Arbiter | DDS Adapter→固定IPC | 使用既有合同的输入/证据；约10–50Hz；独立单包TTL。失败：source/seq/frame/lease/TTL错丢弃/制动。 |
| [I03](../03_INTERFACES.md#i03) | BodyVelocityRef — RC | Gateway.VelocityAdapter → RT Arbiter | 产品Adapter→固定IPC | 使用既有合同的输入/证据；约50Hz；独立短TTL。失败：高优先输入不等于安全权，失效制动。 |
| [I05](../03_INTERFACES.md#i05) | ControlLease（内部资源独占） | Gateway Arbiter → RT只读镜像 | 特权IPC/只读SHM | 使用既有合同的输入/证据；TTL500ms/续租≤150ms【设计】。失败：撤旧资源权/过期保护，不等同I30。 |
| [I30](../03_INTERFACES.md#i30) | InputSourceLeaseMirror（新增产品源表内部投影） | Gateway.InputSourceAdapter → RT Arbiter/ControlLeaseArbiter | 只读固定IPC | 使用既有合同的输入/证据；E03操作+有效velocity续源狗，默认1000ms。失败：失源移除当前优先级并要求I05撤权。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 12.6 下游接口（逐模块子表）

**12.6.1 VelocityArbiter 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I11](../03_INTERFACES.md#i11) | MotionReference | RT VelocityArbiter → Worker | 只读固定IPC | 对已验证 I02/I03 形成唯一 MotionReference；过期时不延续旧速度。；Worker每20ms取有效参考。失败：来源失联/时间过期停车。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 12.7 与 MC 框架的连接

| 框架切面 | 只引用既有 E/I ID | 本章遵守的合同 |
| --- | --- | --- |
| 产品/资源权限 | I30/I05/I29 | 产品源登记和内部资源租约分别验证；不再造授予者。 |
| 速度数据 | I02/I03/I11 | 实时仲裁后输出 Worker 可用参考。 |
| RT 保护 | I14/I18 | 无许可则不能有正常速度命令，即使曾接受过 E05。 |

**接口事实源**：第3篇 `03_INTERFACES.md` 对所有 ID 的生产者、消费者、数据字段、单位、超时、拒绝和权威源作一次定义。模块表只给参与责任；不在模块章新增 RPC、消息或字段。不允许以“同章”“同进程”为理由绕过已经分配好的边界。

## 12.8 关键不变量、失败模式与审核阻断

| 不可破坏的不变量 | 典型故障注入 | 必须发生的结果 |
| --- | --- | --- |
| 三个时效独立 | 把产品 1000ms 当 E05 TTL 或 I05 expiry | 停止正常参考，按短者先失效。 |
| 当前 owner 唯一 | 两个同 scope 有效来源同时参加合成 | 选择仅一条有效 MotionReference；来源切换需停车确认。 |
| 不会绕过系统门 | SystemState=NOT_READY 仍接受速度 | I29 禁入，I11 失效。 |
| 参考过期后不能自动重播旧速度 | 不断重复最近非零值 | ZOH 候选与速度指令 TTL 分别检查，安全制动。 |

**P0 上机阻断仍有效**：当前 V1.3 的 `can_exit` 在 `step()` 前封存 `READY`，然后模型可能挂死、NaN 或推进到不可中断 phase；RT 仍可能使用 25 ms 内的旧判断提交新 Epoch。本章没有修改该代码或协议，故不能把“已设计保护”说成“切换已安全”。涉及转态/动态平衡/实机运行的批准必须先关闭 P0，并在真实设备上分别验证 HAL/Safety 保护。

## 12.9 配置、资产、测试与证据

| 测试切面 | 输入/注入 | 通过条件或不能声称 |
| --- | --- | --- |
| 来源竞争 | RC/follow 高低/等优先、DELETE/ENABLE/失联 | E04/E06 当前源与 I30 相同，内部资源不双授。 |
| 六种时效 | 输入源1000、I05 500/150、单包TTL、候选25、安全30、HAL15 | 注入后按各自期限独立失效，不能互相替代。 |
| 参考控制 | 乱序、不同 frame、NaN、跨板时钟错误 | 丢非法 I02/I03，I11 明确无效并记录。 |
| 停车 | 速度中断/回源/接管 | 在批准 envelope 内减速，否则升级保护。 |

**验收级别**：Schema、CI、Golden 和 SIL 只能证明软件合同；驱动器独立 watchdog、实时截止、真实摩擦/支撑、急停停止方式需设备 HIL/实际签发证据。资产示例中任何非 Collie 16 关节夹具均不可用于真实关节发令。

## 12.10 常见误解：回到 Running Example

1. “谁的产品 priority 大，就有权绕过 MC 资源租约。”——仍须 I05 独占以及 I14 SafetyLease。

2. “1000 ms 输入源没超时，机器人就能保持运动。”——单包速度有效时间和内部租约先行判定。

3. “VelocityArbiter 是导航模块。”——Nav 负责路径/速度意图，RT 只做最后参考仲裁。

4. “RC 直接控制 HAL 才够实时。”——RC 必须经同一个 RT/Guard 唯一出口。

**本章收口**：读者应能在 `quad_stand` 请求中指出本章实际位置、上游及下游 E/I ID、失败导致哪个“正常运动不准入”结果，并能说明为何这仍不构成实机批准。

# 第2篇 核心模块

# 第16章 HAL 与 device_hal

> **本章位置**：R0h：设备唯一 normal writer 接收者和保护。本章沿用已确认的 Stage 1 C/R/X 结点编号和接口 E/I 编号；产品接口不在此重新定义字段。

> **Reading Example**：上电 `INIT/UNKNOWN` 后，task_engine 经 E01 申请 `quad_stand`；成功受理不等于站稳。随后 Nav/RC 经 E03/E05 申请有效速度输入，而 Q2B/B2Q、Balance 仍未开放。以下只描述已批准的设计合同，不宣称 Collie 硬件通过。

## 16.1 一句话职责

**HalContractServer 是 `device_hal` 对 RT 的设备命令、独占写权与 ACK 合同；DeviceBusDriver 负责已接受命令到驱动总线、设备反馈及独立故障保护。**HAL 不能把模型候选直接当执行器命令；所列设备看门狗和模式能力都尚待真实硬件签发。

## 16.2 在总图的位置（“你在这里”裁图）

本图只截取第1篇同一张静态或运行面主图的有关主节点，保留 **C0/C1/C2/R0/R1** 代码和原有含义。黄色节点为本章焦点；一个 R0w/R0t 框里的多个逻辑模块不是多个线程。

```mermaid
flowchart LR
 subgraph RUN["运行面 R0：第1篇运行主图裁图"]
  WORK["R0 Worker + Runner"]
  RT["R0 mc_rt：Snapshot / Arbiter / Switch / Mux / Guard"]
  HAL["R0 HAL/device_hal"]
  WORK -->|I12：候选| RT
  RT -->|I18：normal writer only| HAL
  HAL -->|I19/I20：状态/反馈| RT
 end
 classDef focus fill:#fff2c1,stroke:#ba7a12,stroke-width:3px,color:#1b1b1b
 class HAL focus
```

**读图三句**：横向表示相邻定义或运行主体的已批准关系；纵向表示一处主节点内部的逻辑职责。实线表示运行数据或定义面读/查，虚线表示引用、实例化或许可（不是同步调用）；旁路保护不参与普通 Action 切换。失败时本章只拒绝/失效自己的结果，后继 RT/HAL 仍按自身设备安全合同保护。

## 16.3 做什么／不做什么

| 本章逻辑模块 | 负责 | 明确不负责 |
| --- | --- | --- |
| HalContractServer | 验证 I15 writer 身份/撤权、I16 epoch PREPARE、I17 mode PREPARE、I18 命令，并以 I19 明确 ACK/拒收/设备态。 | 不接受 Worker/Gateway/ROS 直接发送普通关节命令，不让 writer_id/CRC 代替身份认证。 |
| DeviceBusDriver | 向设备传递合法目标、读 I20 反馈、实施与 HAL 看门狗相互独立的总线失联/驱动保护。 | 不运行神经网络、PolicyManager、Session 仲裁或产品任务。 |


## 16.4 内部设计

### 16.4.1 状态与数据所有权

| 逻辑模块 | 本模块拥有的数据、只读引用与生命周期 |
| --- | --- |
| HalContractServer | HAL_SAFE→REQUEST_OWNERSHIP→GRANTED→ACTIVE→REVOKING→HAL_SAFE，故障 HAL_FAULT；当前 writer/token/seq/epoch/pending/mode_plan/ack。 |
| DeviceBusDriver | 控制器/电机真实总线状态、最后一次有效命令时刻、驱动反馈与故障锁存。 |


### 16.4.2 正常运行路径（同一个“站起来”示例）

1. `quad_stand` 的 RT 在启动安全准入后通过 I15 从设备取得唯一 normal writer token；`mc_rt` 仍必须经过 I14/I29 等守卫才能发 I18。

2. 普通 I18 每 5 ms 交 HAL，HAL 验证 token、序号、epoch、deadline、CRC、joint_count、mode/limit 后才 ACK 接受，I19 让 RT 知道真实设备接收情况。

3. 遇到 Action 切换，I16 先设备端异步预备；若同时需要 mode 交接还须 I17。第一条合格新 epoch/mode 命令原子接受后，旧 epoch 永久失效。

### 16.4.3 失败路径与隔离边界

1. 当 RT 被 SIGKILL 或设备总线失联后，HAL/驱动应在硬件签发的独立期限执行已验证安全输出；15 ms 只是建议最大有效命令间隔，**不是已实测**。

2. CRC 不通过、seq 重放、epoch 错、token 假冒、非有限关节或 unsupported mode 都拒收且不喂看门狗；`seq_ack`/`ack_event_seq` 能区分拒收事件。

3. HAL 独立安全输出可能是受控阻尼或切断使能；对动态双足/支撑未知形态都不保证不跌倒。必须完成驱动/机械支撑 HIL 才能签发生效。

### 16.4.4 线程、周期与内存

| 职责 | 真实位置 | 周期/时效 | 内存及故障隔离 |
| --- | --- | --- | --- |
| HalContractServer | device_hal 受限设备进程/代理 | I18≥200 Hz 处理；I19 ≥200 Hz【设计】 | OS peer/token 权限隔离，状态镜像固定布局。 |
| DeviceBusDriver | device_hal.bus_loop/独立固件 | 设备 1 kHz【目标，待硬件】 | 驱动侧 watchdog 独立于 mc_rt 进程；线缆/总线断链需真实测试。 |
| 硬件急停 | 电气独立链 I21 | 异步 | 不依赖任何软件线程，也不等 SystemState Topic。 |

**时序证据等级**：Collie 50 Hz Worker/20 ms、15 ms 预算，200 Hz RT/5 ms、ZOH、25 ms 候选与退出决策年龄、100 Hz Safety/30 ms Lease、HAL 独立 watchdog 建议 15 ms，均是【设计/建议】。未提供 Collie 真机 WCET 或独立驱动器 HIL 波形；T1 100 Hz 只能作另外平台的对照。

## 16.5 上游接口（逐模块子表）

**16.5.1 HalContractServer 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I15](../03_INTERFACES.md#i15) | HAL writer ownership/revoke | RT → HAL | 特权IPC | 使用既有合同的输入/证据；启动/撤销事件。失败：非唯一OS/token拒绝。 |
| [I16](../03_INTERFACES.md#i16) | HalEpochPrepare | RT → HAL | 特权IPC/状态镜像 | 使用既有合同的输入/证据；切换前异步，不等待。失败：缺prepared回执不得切Epoch。 |
| [I17](../03_INTERFACES.md#i17) | HalModePrepare | RT → HAL | 特权IPC/状态镜像 | 使用既有合同的输入/证据；模式变更事件。失败：模式不支持/未预备拒绝。 |
| [I18](../03_INTERFACES.md#i18) | HalCommand | 唯一mc_rt → device_hal | 独占设备SHM | 使用既有合同的输入/证据；200Hz/5ms，watchdog建议15ms【待验】。失败：旧seq/epoch/CRC/权限/过期拒绝且不续狗。 |

**16.5.3 DeviceBusDriver 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I18](../03_INTERFACES.md#i18) | HalCommand | 唯一mc_rt → device_hal | 独占设备SHM | 使用既有合同的输入/证据；200Hz/5ms，watchdog建议15ms【待验】。失败：旧seq/epoch/CRC/权限/过期拒绝且不续狗。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 16.6 下游接口（逐模块子表）

**16.6.1 HalContractServer 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I19](../03_INTERFACES.md#i19) | HalStatus/ACK | device_hal → RT/Safety | 只读状态镜像 | 设备合同服务写 ACK/拒收只读状态；只有 accepted 续独立 watchdog。；≥200Hz【设计】。失败：拒收/ACK过期/状态故障进入保护。 |
| [I20](../03_INTERFACES.md#i20) | JointState/IMU/Contact | device_hal → RT Snapshot | 反馈ring/SHM | 借此合同发布或影响后继模块；200–1000Hz目标，待硬件。失败：反馈过期/缺失禁相关运动。 |

**16.6.3 DeviceBusDriver 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I20](../03_INTERFACES.md#i20) | JointState/IMU/Contact | device_hal → RT Snapshot | 反馈ring/SHM | 将真实驱动关节/IMU/接触反馈与设备时标投到 I20。；200–1000Hz目标，待硬件。失败：反馈过期/缺失禁相关运动。 |
| [I19](../03_INTERFACES.md#i19) | HalStatus/ACK | device_hal → RT/Safety | 只读状态镜像 | 借此合同发布或影响后继模块；≥200Hz【设计】。失败：拒收/ACK过期/状态故障进入保护。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 16.7 与 MC 框架的连接

| 框架切面 | 只引用既有 E/I ID | 本章遵守的合同 |
| --- | --- | --- |
| 写权限 | I15/I16/I17 | 唯一 writer、epoch、mode 都需独立设备验证。 |
| 正常设备命令 | I18/I19 | 200Hz/5ms 指令与 ACK；非法帧不续 watchdog。 |
| 反馈/硬件 | I20/I21 | 设备反馈给 RT，独立电气急停不经 MC。 |

**接口事实源**：第3篇 `03_INTERFACES.md` 对所有 ID 的生产者、消费者、数据字段、单位、超时、拒绝和权威源作一次定义。模块表只给参与责任；不在模块章新增 RPC、消息或字段。不允许以“同章”“同进程”为理由绕过已经分配好的边界。

## 16.8 关键不变量、失败模式与审核阻断

| 不可破坏的不变量 | 典型故障注入 | 必须发生的结果 |
| --- | --- | --- |
| 单一设备 normal writer | 第二个进程伪造 writer_id | OS/设备认证和 HAL 必须拒收。 |
| 仅接受有效新 epoch | 未预备新 epoch 或旧 epoch 迟到 | HAL 永不接受双 epoch normal。 |
| 非法帧不喂狗 | CRC 错的帧继续延长 watchdog | 测试失败；必须只凭 accepted 更新。 |
| 反馈和 ACK 可观测 | 拒收静默，RT 误判 active | I19 报拒收并走保护。 |
| 设备保护不能只靠 OS proxy | 杀 mc_rt 后 driver 继续无限 last command | 真实设备 HIL 不通过，不准上机。 |

**P0 上机阻断仍有效**：当前 V1.3 的 `can_exit` 在 `step()` 前封存 `READY`，然后模型可能挂死、NaN 或推进到不可中断 phase；RT 仍可能使用 25 ms 内的旧判断提交新 Epoch。本章没有修改该代码或协议，故不能把“已设计保护”说成“切换已安全”。涉及转态/动态平衡/实机运行的批准必须先关闭 P0，并在真实设备上分别验证 HAL/Safety 保护。

## 16.9 配置、资产、测试与证据

| 测试切面 | 输入/注入 | 通过条件或不能声称 |
| --- | --- | --- |
| HAL-01 | SIGKILL RT，量测独立驱动安全输出 | 设备侧真实 watchdog 证据和波形；模拟 PASS 不够。 |
| HAL-02 | 断设备总线/网络 | 独立驱动器通信失效保护，不能依赖 RT 收状态。 |
| HAL-03–08 | 第二 writer、旧 seq、错 epoch、过期 deadline、CRC/mode/index、撤权重获 | 100% 精确拒收，ACK 记录；旧 writer 无接收窗口。 |
| ModePrepare | 未 ACK 的 mode/跨 epoch mode/不支持 mode | 未合法准备不生效，实际 torque/mode 过渡 HIL 签发。 |
| 停止方式 | UNKNOWN/双足支撑丢失/硬急停 | 残余跌倒风险与保护输出实测，不作 PL/SIL 无依据宣称。 |

**验收级别**：Schema、CI、Golden 和 SIL 只能证明软件合同；驱动器独立 watchdog、实时截止、真实摩擦/支撑、急停停止方式需设备 HIL/实际签发证据。资产示例中任何非 Collie 16 关节夹具均不可用于真实关节发令。

## 16.10 常见误解：回到 Running Example

1. “HAL 就是把 float 写到 CAN。”——HAL 还负责 writer/seq/epoch/deadline/mode 和独立超时合同。

2. “writer_id 与 CRC 就能阻止双写。”——前者不是凭证，后者不是签名，必须由 OS/设备代理发放特权 token。

3. “200 Hz 正常发令意味着固件 watchdog 已经验证。”——15 ms 独立设备超时须真实 HIL 测。

4. “state_machine 的 E_STOP 是 HAL 内部状态。”——全局 E_STOP 归 state_machine，驱动保护可更早独立动作。

**本章收口**：读者应能在 `quad_stand` 请求中指出本章实际位置、上游及下游 E/I ID、失败导致哪个“正常运动不准入”结果，并能说明为何这仍不构成实机批准。

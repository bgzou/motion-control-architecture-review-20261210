# Collie 轮足机器人运控服务完整软件架构设计（D0–D16）

> 六部分合订版，2026-11-22，V1.0-Review。各部分有自身前言与完成度；接口、预算和假设均未获得实机签收。

# Collie 轮足机器人运控服务架构设计 V1.0 — Part 1

> **范围：D0 执行摘要、D1 架构总览、D2 领域模型、完整目录。** 2026-11-22，状态：可供软件设计评审；不等于实机安全批准。统一架构原则：**一个关节出口、一套策略契约、一条可回放的每拍链路、一条不依赖推理的安全路径**。
>
> 证据标记：`【事实 E#/R#/I#/P#/X#】` 指输入仓库给出的 T1/参考实现证据，**不代表 Collie 已验证**；`【假设】` 是 Collie 尚未冻结的条件；`【建议】` 是本方案选择；`【待定】` 是需要本体、运控或产品签发的结论。A/B/C 证据强度按 `03_EVIDENCE_MAP.md`。

## 0. 阅读与版本基线

已通过 GitHub 接口读取：`00_READ_ME_FIRST.md`、`02_CONTEXT_BRIEF.md`、`03_EVIDENCE_MAP.md`、`04_OPEN_QUESTIONS.md`、`05_GLOSSARY.md`，并访问全部 12 组核心输入（第 11、12 组各由多个文件组成）。对大型 Markdown 按章调阅，核对了架构、Runner、简化交付、安全、任务、接口、配置与模型图的关键段落，并非逐行审校每个大型文件。两份 HTML 检查了结构与标题，但未逐图核查渲染内容；正文以对应 Markdown 为准。选读文件未全部读取；因此不把参考硬件、需求草案及未核实细节写成 Collie 事实。

| 来源 | 已核对的关键内容 | 使用限制 |
|---|---|---|
| `architecture/architecture-design.md` 第 3 章 | 大脑/小脑/平台三子系统，任务→技能→本体交接 | 属总体职责设计，不能替代 MC 的具体实时设计 |
| `runner/runner-integration-master.md`、`runner-interface-and-dataflow.md` | `IRunner`、Bundle、切换、逐维观测及后处理、Golden Fixture | 建议接口不是 T1 的二进制 ABI |
| `system/t1-architecture-deep-dive.md` | 双板、Action/速度双通道、运行频率、三台状态机 | 数值仅作 T1 对标，不复制给 Collie |
| `system/motion-control-architecture-delivery.md` | Behavior/Mode/Scope、四个 RPC、Lease、简化线程模型 | 与 Runner 中心架构的冲突由本文裁决 |
| 三份安全文档 | 平台安全权威、MC 自治反射、HAL/硬件兜底 | 不把工程防线称为已认证功能安全 |
| `architecture/task-engine-and-state-machine.md` | IF-TS-11、IF-TS-14/15、系统/任务/域状态权责 | MC 不能承担任务级仲裁 |
| `MC_INTERFACE_CATALOG.md`、`mc_T1.yaml`、`action_setting.yaml`、`action_ruler.yaml`、模型及规则清单 | 真机服务/话题字段、执行组、切换规则 | 仅验证组织形态与接口概念 |

【事实 E1–E5、R1–R10、I1–I7、X1–X3】T1 具有单进程 MC、多 Runner 工厂、独立 Action/速度接口、关节反馈/命令和状态发布；二进制符号不足以还原完整数据所有权、运行序列或兼容 ABI。对比之下，【建议】Collie 定义新的独立、可测试的 Runner 契约。

### Collie 事实未冻结与验证清单

| ID | 【假设】作为设计基线 | 关闭办法 | 不关闭前的阻断 |
|---|---|---|---|
| A01 | 四腿、四驱动轮；腿/头/臂关节数由本体描述定义 | URDF/MJCF、驱动表、零点与限位、单关节低能量校验 | 不允许正常关节使能 |
| A02 | 关节名称唯一，模型顺序独立于 HAL 顺序 | 训练/软件/HAL 三方联合逐维映射测试 | 不允许加载运动资产 |
| A03 | 双足默认按动态平衡对待，除非证实机械静态锁止 | 支撑方式、动力学、扰动与断电/断流测试 | Q2B、BipedBalance 不开放 |
| A04 | 本体有可用实时计算资源，Linux 支持 RT 调度 | 内核/CPU/IRQ/负载/WCET 测试 | 仅影子模式 |
| A05 | 首版 CPU ONNX Runtime；GPU/NPU 可以后续替换 | 模型 I/O、运行时、WCET、内存测试 | 不加载未验证后端 |
| A06 | `roboparty_deploy` 允许选择性复用基础代码 | 源码审查、依赖许可、双跑对照 | 不能直接替换设备出口 |
| A07 | Q2B/B2Q 尚无已批准的 Collie 策略资产 | 自研权重/轨迹、Golden、SIL/HIL/实体试验 | 不开放变形边 |
| A08 | 可选头/臂可能与平衡关节发生所有权冲突 | 关节分组、平衡输出接口及组合验证 | 叠加默认禁用 |
| A09 | 首版产品范围是经过验证的无载平地四轮运动 | 产品需求基线、场景/速度/载荷试验 | 楼梯、载物、特技不在首发 |
| A10 | HAL 可以拒收无效/过期命令，并有独立看门狗 | 故障注入与 HAL 源码/固件检查 | 不可上机 |
| A11 | 硬件有独立于 MC 进程的急停/保护链 | 电气图、驱动器手册、实际断链测试 | 不可量产批准 |
| A12 | 单机单 MC 逻辑关节控制权 | HAL 消息源白名单、写权限和总线测试 | 禁止多控制器同时使能 |

## 全文六部分完整目录

| 文档 | 章节 | 内容 |
|---|---|---|
| **Part 1（本文）** | D0–D2 | 决策摘要；系统、进程、模块、部署图；领域模型和状态机 |
| **Part 2** | D3–D4 | `IRunner`、八类 Runner、时序/伪代码、ActionGraph、PolicyManager/原子切换 |
| **Part 3** | D5–D6 | 每拍观测→推理→命令链；字段级接口、IDL/ROS 映射、错误/TTL/鉴权 |
| **Part 4** | D7–D8 | 危害/FMEA、分层安全、故障走查、实时线程/WCET/内存/过载 |
| **Part 5** | D9–D12 | RobotDescription/Manifest/JSON Schema、回放、测试验收、STRIDE |
| **Part 6** | D13–D16 | ADR、风险、实施路径、20 项决策者检查表、自评分 |

---

# D0. 执行摘要与决策表

【建议】Collie 采用**Behavior 对外、Action 为配置化执行定义、Runner 为内部算法单元、ActionBundle 组合主策略与局部动作、PolicyManager 负责请求与切换**的结构。MC 向上接收经过授权的离散动作请求、连续机身运动参考与局部叠加请求；向下由 `mc_rt` 的 JointMux→OutputGuard→JointPublisher **唯一写入 HAL 正常关节命令**。Runner Worker 与实时发布进程隔离，推理异常不会阻塞关节发布；本地安全内核、OutputGuard、HAL 看门狗和硬件急停组成独立防线。每个模型必须以 Manifest、逐维 ObsSpec/ActionSpec 和 Golden Fixture 交付；所有正常输出携带 `boot_id/action_epoch/tick_id/deadline`，支持按拍回放。

### 表 D0-1：十二条关键决策

| ID | 决策 | 理由 | 替代方案 | 代价 | 状态 |
|---|---|---|---|---|---|
| ADR-01 | Behavior（产品能力）与 Runner（执行单元）分开 | 接口不受模型变更影响 | 仅 Runner 或仅 Behavior | 多一个映射层 | 【建议】 |
| ADR-02 | ActionBundle = 单主 Runner + 可选 Overlay slots | 五类行为共用组合机制 | 一 Action 一类一线程 | 组合校验成本 | 【建议】 |
| ADR-03 | Gateway / Worker / RT / Safety 混合多进程 | 推理挂死不阻塞发布 | 单进程线程 | IPC/部署成本 | 【建议】 |
| ADR-04 | 只有 `mc_rt` 有正常 HAL 写权限 | 消除双写与不可确定覆盖 | 每 Runner 写 HAL | 统一仲裁点 | 【建议】 |
| ADR-05 | 初始 100 Hz 策略，200 Hz 关节发布 | 分离推理和发令实时性 | 同频执行 | 新鲜度/整形逻辑 | 【假设+建议】 |
| ADR-06 | 双足先按动态平衡接口设计 | 不隐含机械静态锁止 | 全用姿态位控 | 需平衡资产 | 【待定】 |
| ADR-07 | Q2B/B2Q 使用独立 TransitionRunner | 形态过渡需相位、支撑与退路 | 位置线性插值 | 独立资产/验收 | 【建议】 |
| ADR-08 | bitmask 逐关节所有权，无同关节默认混合 | 明确禁止叠加抢写 | Scope/最后写者赢 | 需训练协商 | 【建议】 |
| ADR-09 | 四个稳定 RPC + 领域对象/Topic | 限制外部 ABI 变化 | 暴露每个 Runner API | Adapter 维护 | 【建议】 |
| ADR-10 | 本地安全内核 + Guard + HAL + 硬件链 | 不能依赖模型运行 | 单看门狗/单安全进程 | 状态/复位协议 | 【建议】 |
| ADR-11 | Manifest + 逐维规格 + Golden 回放 | 检出训练/部署错位 | 仅 ONNX + 参数数量 | 算法交付增加 | 【建议】 |
| ADR-12 | 独立 MC 仓；从旧代码阶段迁移 | 可独立编译/回滚 | 旧节点里加 switch(model) | 建立骨架成本 | 【建议】 |

### 非软件背景决策者五分钟版

这套架构将“谁可以让机器人做什么”（平台 Task Engine）、“当前由哪个动作控制”（MC PolicyManager）、“动作怎么算”（Runner）和“最终什么命令真的可以写电机”（OutputGuard/HAL）分开。这样新增动作主要是交付资产而不是修改整机软件；同一套接口能够进行回放、回滚和故障注入。最大风险是**变形或双足时失稳、模型输出与本体映射错误、软件挂死后设备继续输出旧命令**。必须拍板：最终关节拓扑、双足支撑形式、HAL 与硬件急停能力、首发载荷/地形范围、可用实时计算平台；在这些条件关闭前，允许开发和影子测试，但不批准相应高风险实机 Action。

---

# D1. 架构总览

## D1.1 上下文和职责

【事实 E5】T1 区分系统模式、任务状态和动作状态；【事实 I1–I5】具有离散动作、连续速度、关节反馈与状态通道。【建议】Collie 保持“平台决定谁获准做，小脑 MC 决定怎么动，HAL 执行设备命令”的责任边界。

```mermaid
flowchart TB
  U["用户 / App / SDK / 云"] -->|"C01 任务入口：事件"| TE["平台 Task Engine / SystemMode"]
  AG["大脑 Agent"] -->|"C02 结构化意图：事件"| TE
  TE -->|"C03 ActionRequest RPC：事件"| MC["Collie MC Service"]
  NAV["导航 / 跟随 / 运镜"] -->|"C04 BodyVelocityRef DDS：10~50 Hz"| MC
  RC["遥控器"] -->|"C05 授权速度 DDS：约 50 Hz"| MC
  PS["平台安全模块"] -->|"C06 SafetyEvent：异步"| MC
  MC -->|"C07 JointTargetArray SHM：200 Hz"| HAL["Device HAL"]
  HAL -->|"C08 JointState/IMU SHM：200~1000 Hz"| MC
  HAL <-->|"C09 驱动总线：硬件确定"| HW["电机/轮/IMU"]
  MC -->|"C10 MotionStatus DDS：50 Hz + Events"| TE
  MC -->|"C11 诊断异步"| HDS["HDS/日志/运维"]
  PS -.->|"独立硬件急停链由设备实现"| HW
```

### 表 D1-1：对外边契约（预算是建议值，非实测）

| ID | 生产→消费 | 传输 / 周期 | 端到端接口预算 | 失败语义 |
|---|---|---|---|---|
| C01/C02 | 用户/Agent→Task | App API / RPC，事件 | 业务超时另定 | 不可直接下发关节 |
| C03 | Task→MC | RPC，事件 | 受理 ≤20 ms | REJECTED/QUEUED/TIMEOUT，非动作完成 |
| C04 | 导航→MC | DDS，10–50 Hz + source TTL | 接收传输 ≤10 ms | 源过期后参考归零，超停转保护 |
| C05 | RC→MC | 受权 DDS，约 50 Hz | 接收 ≤10 ms | 源失联释放控制并制动 |
| C06 | 平台安全→MC | 事件+状态流 | 本地进入安全处理 ≤10 ms 的目标 | 丢失许可禁止新运动；硬件急停不依赖此边 |
| C07 | MC→HAL | 单写者共享内存，200 Hz | 5 ms 发布周期 | 过期拒收，HAL 看门狗 |
| C08 | HAL→MC | 共享内存，200–1000 Hz | 按每源 stamp 校验 | 无效/倒退/NaN 标 fault，禁止填零假装正常 |
| C09 | HAL↔驱动 | CAN/EtherCAT，设备决定 | 按驱动设计 | 独立电气保护 |
| C10 | MC→Task | DDS 50 Hz + Event | 状态间隔目标 20 ms | 订阅方标记状态陈旧，不推断成功 |
| C11 | MC→HDS | 异步/限速 | 不在 RT 关键路径 | 日志丢失计数，安全不阻塞 |

## D1.2 进程边界

【建议】四个 MC 进程 + 独立 HAL。**PolicyManager 在 Gateway 做请求/计划，`mc_rt` 中的 SwitchCoordinator 才能提交新的 ActionEpoch**。这一分工可防止非实时服务线程直接更改活动控制器。

```mermaid
flowchart LR
  subgraph GT["mc_gateway · 非实时"]
    API[API Adapter] --> PM[PolicyManager / Registry / Graph]
  end
  subgraph WK["mc_runner_worker · 有截止时间的计算"]
    OB[ObservationBuilder] --> EX[RunnerExecutor]
    EX --> INF[InferenceBackend]
    EX --> CODEC[ActionCodec]
    INF --> CODEC
  end
  subgraph RT["mc_rt · 200 Hz 实时"]
    SNAP[StateSnapshot]
    VEL[VelocityArbiter]
    SW[SwitchCoordinator / Epoch]
    MUX[JointMux] --> GD[OutputGuard] --> PUB[JointPublisher]
  end
  subgraph SF["mc_safety · 100 Hz 监护"]
    K[SafetyKernel / Lease]
  end
  H[device_hal]
  PM -->|"P01 有界请求 mailbox"| SW
  PM -->|"P02 Unix IPC 加载"| EX
  H -->|"P03 状态 SHM 200~1000Hz"| SNAP
  SNAP -->|"P04 快照 SHM 100Hz"| OB
  VEL -->|"P05 有效参考 SHM 100Hz"| OB
  CODEC -->|"P06 候选目标 SHM 100Hz"| MUX
  SW --> MUX
  K -->|"P07 Lease + 紧急标志"| GD
  PUB -->|"P08 唯一 SHM 命令 200Hz"| H
  H -->|"P09 安全反馈"| K
```

| 进程 | 内部线程（建议） | 周期 | 有权写 HAL？ | 本进程故障时 |
|---|---|---|---|---|
| `mc_gateway` | RPC/队列、状态/日志/装载 | 事件/50 Hz | 否 | 新请求暂停，现有控制仅在有效参考和安全许可下继续 |
| `mc_runner_worker` | 100 Hz 计算 + 非实时资源加载 | 10 ms | 否 | RT 拒绝旧候选并按当前形态进入安全输出 |
| `mc_rt` | 200 Hz RT 主线程（含提交+发布） | 5 ms | **唯一正常写入者** | HAL 超时独立保护 |
| `mc_safety` | 100 Hz 守护线程 | 10 ms | 否 | 许可过期，RT 禁止正常输出 |
| `device_hal` | 设备实时循环与看门狗 | 设备周期 | 直接驱动 | 驱动器/硬件保护接管 |

RT 主线程不执行任何模型加载、同步推理、ROS 回调、文件写入或等待锁。Worker 的输出必须含 `(boot_id, action_epoch, tick_id, snapshot_seq, deadline_ns, manifest_hash)`；RT 只采用当前 Epoch、正确截止时间、完整且有限的候选。Safety Lease 初始建议期限 **30 ms**，HAL 命令超时建议 **15 ms**；均为需实测冻结的工程目标，不是 T1/Collie 已验证的保护值。

### 表 D1-2：跨进程连接预算与断链

| ID | 连接 | 周期/预算 | 断链措施 |
|---|---|---|---|
| P01 | Gateway→RT 切换事务邮箱 | 事件、可见 ≤1 个 5 ms tick | 请求超时，活动 Epoch 不变 |
| P02 | Gateway→Worker 资源操作 | 准备期，不占实时预算 | 新 Action 不加载，旧动作不被中断 |
| P03 | HAL→RT 反馈 SHM | 200–1000 Hz；单次读取建议 ≤0.2 ms | 无效数据触发 Guard |
| P04 | RT→Worker 快照 | 100 Hz；零分配读视图 | 过期快照不得推理 |
| P05 | RT→Worker 参考 | 100 Hz；单次访问 ≤0.1 ms | 参考 TTL 到期清零 |
| P06 | Worker→RT 候选 | 100 Hz，截止 Worker tick+8 ms（初始预算） | 不积压、拒绝迟到，超过容忍窗触发保护 |
| P07 | Safety→RT 许可 | 100 Hz + 异步严重故障标志；有效 ≤30 ms | 失租立即退出正常输出 |
| P08 | RT→HAL 命令 | 200 Hz；单写者，附截止时间 | HAL 15 ms 命令看门狗 |
| P09 | HAL→Safety 设备健康 | ≥100 Hz；传感 stamp 独立 | 不续租 |

进程替代：【建议】不采用每 Runner 一个进程，避免重启动成本和 IPC 数量。切换条件：若独立实时 MCU/HAL 能保证完整失效安全，且严格单进程方案的 WCET、故障隔离通过测试，可以把 Worker 与 RT 放在一个地址空间；**单一出口与 HAL 看门狗不能取消**。

## D1.3 逻辑模块图

```mermaid
flowchart TB
  API[MotionApiAdapter] --> PM[PolicyManager]
  PM --> REG[ActionRegistry]
  PM --> G[ActionGraph]
  PM --> SWITCH[SwitchCoordinator]
  HAL[HAL Joint/IMU Feedback] --> SNAP[RobotStateSnapshot]
  SRC[多源速度] --> ARB[VelocityArbiter]
  SNAP --> OBS[ObservationBuilder]
  ARB --> OBS
  OBS --> EX[IRunner / RunnerExecutor]
  EX --> INF[InferenceBackend 可选]
  INF --> C[ActionCodec]
  EX --> C
  C --> MUX[JointOwnershipMux]
  SWITCH --> MUX
  MUX --> GUARD[OutputGuard]
  K[MotionSafetyKernel] --> GUARD
  GUARD --> PUB[JointTargetPublisher]
  PUB --> HAL2[HAL 单一命令入口]
  SWITCH --> STATUS[MotionStatusPublisher]
  K --> STATUS
```

| 模块 | 责任/输出 | 失败规则 |
|---|---|---|
| MotionApiAdapter | 权限、请求/参数、ROS↔领域模型 | 拒绝未授权/无效/超期 |
| PolicyManager / Registry / Graph | 注册预加载、动作图和请求规划 | 不得越过非法边；不接管关节 |
| VelocityArbiter | 来源、序号、TTL、速度包络 | 断流变零参考；必要时受控停车 |
| Snapshot / ObservationBuilder | 不可变状态、每 Runner 的观测张量 | 单独标记每源无效；不伪造值 |
| RunnerExecutor / InferenceBackend | 计算候选关节目标 | 挂死/超期不阻塞 RT |
| ActionCodec | 按 ActionSpec 反标定/增益 | shape、NaN、模式错误拒绝 |
| JointMux | Primary+Overlay 的无冲突所有权合成 | 冲突禁止提交 |
| OutputGuard | 每拍最终限位、期限、安全许可 | 产生受控安全目标或撤销使能 |
| MotionStatusPublisher | 当前/目标、Epoch、阶段、原因 | 异步丢包不影响 RT |

正常主链（100 Hz 计算 / 200 Hz 发送）：**HAL→快照→逐维观测→Runner（需要时推理）→动作解码→所有权合成→安全限幅→唯一 HAL 命令**。模型运行库即使失效，也不能跳过后两级。100/200 Hz 解耦采用有界时效的目标保持及经过验证的插值/整形；不能把迟到候选当成当前拍，也不能用线性插值代替 Q2B/B2Q 的闭环动作。

## D1.4 安全链与部署

```mermaid
flowchart TB
  R[Worker：正常 Runner/Inference] -->|候选目标| M[JointMux]
  M --> O[OutputGuard]
  S[mc_safety] -->|有效 Lease / 故障锁存| O
  O -->|唯一正常命令| H[device_hal]
  H --> D[驱动器]
  W[HAL 命令看门狗] --> H
  E[物理急停回路] -->|独立于上层进程| D
  D --> MOTOR[电机]
```

【建议】`SAFE_HOLD` 是**经过特定形态验证的受控保持**，不是任意姿态都输出最后一个位置。动态双足失去姿态反馈可能无法保持；`DAMPING` 或硬件切断也可能导致倒地。必须按形态/支撑/载荷选择风险最小的保护动作，并在 D7 做危害和试验论证；不承诺软件一定防跌倒。

```mermaid
flowchart LR
  subgraph HIGH[任务/感知计算单元]
    TE[Task Engine] -->|D01 RPC 事件| GW
    NV[导航/跟随] -->|D02 DDS 10~50 Hz| GW
  end
  subgraph MOTION[本体运控计算单元]
    GW[mc_gateway] -->|D03 IPC 资源命令| WORK[mc_runner_worker]
    GW -->|D04 IPC 规划| RT[mc_rt]
    WORK -->|D05 SHM 100 Hz| RT
    SAFE[mc_safety] -->|D06 Lease 100Hz| RT
    RT -->|D07 SHM 200 Hz| HAL[device_hal]
    ST[签名资产只读目录] --> GW
    RT -->|D08 非阻塞 ring| LOG[黑匣子异步记录]
  end
  HAL <-->|D09 设备总线| HW[关节/轮/IMU]
  ESTOP[物理急停] -->|D10 硬接线| HW
```

| ID | 协议/频率与预算 | 断开行为 |
|---|---|---|
| D01–D02 | 事件 RPC；10–50 Hz DDS，来源 TTL 独立 | 业务拒绝；速度归零 |
| D03–D04 | 非 RT Unix IPC/有界邮箱，准备期/事件 | 不提交新动作 |
| D05 | 内存共享 100 Hz，Worker 结果必须在自身截止前 | 拒绝旧结果，RT 保持独立发令 |
| D06 | 安全共享状态 ≥100 Hz，30 ms 初始 Lease | 正常输出被禁止 |
| D07 | SHM 200 Hz，5 ms 周期 | HAL 看门狗进入保护 |
| D08 | 无阻塞内存队列，每拍/事件 | 允许记录丢弃并计数，绝不堵塞 RT |
| D09 | CAN-FD/EtherCAT 等，由硬件决定 | 固件保护 |
| D10 | 物理电气回路，异步 | 不依赖 ROS、MC、ONNX 和日志 |

存储建议：`/opt/collie/mc/releases/<release_id>/`（签名只读包）、`/var/lib/collie/mc/`（激活版本/回滚元数据）、`/var/log/collie/mc/`（限额日志与黑匣子）。运行中不从云端下载运动模型。关节正常写权限限定 `mc_rt`；HAL 仍拥有更低层的拒收与保护权。

---

# D2. 领域模型

## D2.1 五个限界上下文与聚合

| 上下文 | 聚合根/主要对象 | 唯一负责 | 不能做 |
|---|---|---|---|
| Motion API | `Session`, `ActionRequest` | 身份、权限、来源会话、请求回执 | 改写当前关节 |
| Motion Orchestration | `ActionExecution`, `ActionGraph` | 路径、准备、切换阶段、事件 | 绕过 RT 直接提交控制 |
| Runner Runtime | `RunnerInstance`, `RunnerManifest` | 生命周期、模型/轨迹执行、候选目标 | 自行订阅控制话题/发 HAL |
| Joint Control | `RobotStateSnapshot`, `Ownership`, `JointTargetArray` | 时间对齐、合成、Epoch、输出 | 业务任务仲裁 |
| Motion Safety | `SafetyState`, `SafetyLease`, `Fault` | 本地严重故障、禁止/降级/复位 | 擅自降低平台系统急停 |

### 表 D2-1：概念的精确定义

| 概念 | 定义与关系 | 生存期 |
|---|---|---|
| `Behavior` | 对外可理解的运动能力，例如“平地四轮移动” | 产品版本 |
| `Action` | 一个可注册的具体执行配置；引用一个 Bundle | 资产版本 |
| `Runner` / `RunnerInstance` | 可加载、按拍计算候选输出的执行实现/具体实例；模型不等于 Runner | 实例创建至卸载 |
| `RunnerManifest` | 指定实现类、模型/轨迹、ObsSpec、ActionSpec、守卫和周期的不可变契约 | 资产版本 |
| `ActionBundle` | 一个 Primary 加若干允许的 Overlay slots、组合规则及 Ownership | Action 版本 |
| `Session` | 调用来源与权限/控制租约的运行会话；不是 SafetyLease | 连接/租约生命周期 |
| `ActionExecution` | 一次 Action 请求的执行实例，持请求 ID、Epoch、阶段及结果 | 一次执行 |
| `ActionEpoch` | RT 每次成功原子接管后增加的代数，拒绝迟到 Worker 输出 | 单次接管 |
| `Ownership` | 根据 RobotDescription 精确关节索引声明的输出控制位图，安全覆盖不参与普通争用 | 当前 Bundle/接管实例 |
| `StepInput` | 每拍不可变 Snapshot + 仲裁参考 + TransitionContext | 单拍 |
| `RunnerOutput` | 候选关节目标、有效掩码、phase、done、fault；非最终 HAL 命令 | 单拍 |

```mermaid
classDiagram
 class Behavior { +BehaviorId id +ActionId[] options }
 class Action { +ActionId id +ExecutionMode mode +BundleId bundle_id }
 class ActionBundle { +RunnerRef primary +OverlaySlot[] overlays +Ownership ownership }
 class RunnerManifest { +class_id +asset_hash +obs_spec +action_spec }
 class IRunner { <<interface>> +load() +enter() +can_exit() +step() +exit() }
 class Session { +SessionId id +SourceId source +ControlLease lease }
 class ActionExecution { +ExecutionId id +ActionEpoch epoch +Phase phase }
 class Ownership { +Bitset joint_mask +OwnerId owner }
 Behavior "1" --> "0..*" Action : maps_to
 Action "1" --> "1" ActionBundle : uses
 ActionBundle "1" --> "1..*" RunnerManifest : references
 RunnerManifest --> IRunner : instantiates
 ActionBundle --> Ownership
 Session "1" --> "0..*" ActionExecution : requests
 ActionExecution --> Action : executes
```

统一表达五类行为：连续行走=`CONTINUOUS` 主 Runner；一次性姿态/表演=`ONE_SHOT` 主 Runner；Q2B/B2Q=`ONE_SHOT` 但有独立 phase 的 TransitionRunner；手势=`CONTINUOUS/ONE_SHOT` Overlay，必须与 Primary masks 不重叠；安全=`MotionSafetyKernel/OutputGuard` 内置保护，**不是普通可请求的 Action**。`Scope=ALL/LEGS/UPPER` 只是用于配置的关节组别名；实际以 Ownership bitmask 为准。

关系约束：同一 Action 版本仅有一个 Bundle；每个 Bundle 必有且只有一个 Primary；Overlay 为可选实例；一个 Action 可多次执行，每次 ExecutionId 不同；`Session` 的请求许可不表示当前安全许可；RT 唯一拥有活动 Epoch，Worker 不得自行激活自己。

## D2.2 Runner 生命周期

```mermaid
stateDiagram-v2
 [*] --> Created
 Created --> Loaded: load() 成功
 Created --> Faulted: load() 失败
 Loaded --> Entered: enter() 守卫通过
 Loaded --> Faulted: 校验/资源失败
 Entered --> Running: RT 提交首拍有效结果
 Entered --> Faulted: 首拍异常
 Running --> Exiting: can_exit() == READY
 Running --> Faulted: step/反馈故障
 Exiting --> Exited: exit() 完成
 Exiting --> Faulted: 退出异常
 Exited --> Entered: 重新进入并清理指定历史
 Faulted --> Loaded: 非 RT 重校验/显式复位
```

`can_exit=READY` 只代表旧 Runner 当前**物理可交出**，不是目标已经接管。`enter=OK` 只代表目标可以准备首帧；必须有已验证目标候选，才能在 RT 拍边界提交。`Faulted` 对普通 Runner 不授权其自身恢复为 Running。准备、退出与历史规则的完整定义见 Part 2。

## D2.3 Action 切换状态机

```mermaid
stateDiagram-v2
 [*] --> REQUESTED
 REQUESTED --> PREPARING: 权限和动作图通过
 REQUESTED --> FAULT: 无效请求
 PREPARING --> WAIT_EXIT: 目标预加载成功
 PREPARING --> FAULT: 资源失败
 WAIT_EXIT --> ENTERING: 旧 Runner 允许退出
 WAIT_EXIT --> FAULT: 超时/拒绝
 ENTERING --> TRANSITIONING: 首拍有效 + RT 原子提交
 ENTERING --> FAULT: 进入失败
 TRANSITIONING --> STABILIZING: 物理转换完成
 TRANSITIONING --> SAFE: 运动异常
 STABILIZING --> RUNNING: 稳定窗口成立
 STABILIZING --> SAFE: 超时/失稳
 RUNNING --> REQUESTED: 后继请求
 FAULT --> SAFE: 无安全的正常回退
```

对普通无需独立过渡的 Action，`TRANSITIONING` 可以是一次受限且必须显式记录的同拍状态（不会跳过事件流水），随后进入 `STABILIZING`。切换失败若原 Action 仍有合法有效输出且尚未提交新 Epoch，则保留原 Action；**一旦提交了目标 Epoch，禁止未经验证直接回到旧策略**，只能走配置认可的回退边或安全路径。

## D2.4 安全状态机与权威边界

```mermaid
stateDiagram-v2
 [*] --> SAFE_HOLD: 启动默认
 SAFE_HOLD --> NORMAL: 反馈/许可/准入通过
 NORMAL --> DEGRADED: 可控故障
 DEGRADED --> NORMAL: 回滞/确认/许可
 DEGRADED --> SAFE_HOLD: 停车后保护
 NORMAL --> SAFE_HOLD: 可安全保持
 NORMAL --> DAMPING: 失稳/保持不成立
 DEGRADED --> DAMPING: 风险升级
 SAFE_HOLD --> DAMPING: 保持条件失效
 NORMAL --> ESTOP: 严重事件
 DEGRADED --> ESTOP: 严重事件
 SAFE_HOLD --> ESTOP: 严重事件
 DAMPING --> ESTOP: 严重事件
 ESTOP --> RECOVERY: 硬件复位+授权+检查
 DAMPING --> RECOVERY: 安全许可+人工确认
 SAFE_HOLD --> RECOVERY: 授权恢复
 RECOVERY --> SAFE_HOLD: 恢复完成
 RECOVERY --> DAMPING: 恢复失败
 RECOVERY --> ESTOP: 严重故障
```

| 安全状态 | 正常 Runner | 输出规则 | 退出条件 |
|---|---|---|---|
| NORMAL | 允许 | 经 Guard 的正常命令 | 安全监测连续有效 |
| DEGRADED | 按白名单 | 限速/禁高风险动作 | 故障恢复与回滞，或升级 |
| SAFE_HOLD | 不允许 | **只在有验证过的支撑与反馈条件时使用**的保持控制 | 授权重新准入 |
| DAMPING | 不允许 | 已验证的阻尼/受控减能 | 授权进入恢复 |
| ESTOP | 不允许 | 硬件规定的停止/切断路径 | 硬件复位+系统确认，不自动恢复 |
| RECOVERY | 仅许可恢复控制 | 限次数、限环境的受控恢复 | 完成→SAFE_HOLD；失败→DAMPING/ESTOP |

平台安全模块负责策略与准入事实，SystemFSM 负责整机 E_STOP 模式；MC SafetyKernel 负责本地实时运动保护；RT 只负责实际关节输出；HAL/硬件可以独立拒收与停机。**平台“允许运动”不能消除 MC 的 DAMPING/ESTOP；MC 的 NORMAL 也不能推翻平台禁行。**用 `allow_motion/allowed_actions/max_velocity/require_hold/require_damping/require_estop` 等约束的合成来执行，不靠比较两个不同来源的枚举数值大小。

## D2.5 术语冲突处理

| 旧名称/歧义 | Collie 统一名称 | 说明 |
|---|---|---|
| Behavior（简化稿把它也当执行单元） | `Behavior` 对外；`Runner` 对内 | 解决两稿概念冲突 |
| Mode（两种行为或系统模式） | `ExecutionMode`、`SystemMode` | 不复用同一个枚举 |
| Scope | `JointGroup` | Group 可展开精确 Ownership mask |
| 任务 state / 动作 state | `TaskState` / `ActionExecutionPhase` | 不合并 |
| Lease（来源与安全） | `ControlLease` / `SafetyLease` | 独立失效语义 |
| `.mref` 与实时参考 | `MotionReferenceAsset` / `MotionReference` | 前者文件、后者每拍参考 |
| Safety Module 与 SafetyKernel | `PlatformSafety` / `MotionSafetyKernel` | 前者全局策略，后者本地运动守护 |

## D2.6 Q1–Q3 六要素裁决

| 问题 | 决策 | 理由 | 替代方案 | 代价 | 切换条件 | 验证方法 |
|---|---|---|---|---|---|---|
| Q1 抽象 | Behavior→Action→Bundle→Runner | 对外稳定、内部可组合 | 仅 Behavior+Scope | 需要组合/映射 | 永远无叠加/过渡可裁剪 Bundle | 五类行为都能用单套 schema、状态与接口表达 |
| Q2 进程 | Gateway+Worker+RT+Safety | 推理失败不阻塞唯一出口 | 单进程多线程 | IPC/进程成本 | 硬件安全隔离与单进程 WCET 证明同时成立 | 挂死 Worker、杀 RT、故障注入测 HAL 行为 |
| Q3 双足 | 默认动态平衡接口，静态锁止可替换 | 不把位控误判为可靠平衡 | 纯 PoseRunner | 需要平衡/反馈资产 | 本体证实全工况静态锁止 | 机构支撑、电源故障、姿态与扰动测试 |

**Part 1 本部分完成度：100%（D0–D2 设计稿）；待补：实际 Collie 拓扑、实时芯片/OS、双足支撑与安全硬件验收。** 这些影响实机开放，不阻断接口骨架和影子模式开发。


---

# Collie 轮足机器人运控服务架构设计 V1.0 — Part 2

> **范围：D3 Runner 详细设计；D4 PolicyManager / ActionGraph / ActionBundle。** 承接 Part 1 的 Behavior→Action→ActionBundle→Runner、Gateway/Worker/RT/Safety 进程边界、唯一正常关节出口。代码为 **C++20 接口级伪代码**，正式头文件需按平台 ABI 和内存实现补齐；不是承诺这些片段可独立编译运行。
>
> 证据：【事实 R1–R10】T1 存在 RunnerBase/ActionManager/工厂及 Action→执行组映射，但二进制不证明其完整 ABI；【事实 X1–X3】参考部署代码可选择性复用，但不能直接作为 Collie 的接口。下列类型和状态为【建议】。

# D3. Runner 框架详细设计

## D3.1 内部 ABI 与插件边界

`IRunner` 是 Worker **进程内**的 C++ 接口；MC 跨进程边界使用带版本号、固定布局的 IPC 消息，不能跨进程传 `std::vector`、虚函数表或裸指针。扩展 Runner 的动态库若要支持不同编译器，应使用**版本化 C 入口**工厂；首版更推荐将已审核 Runner 实现静态链接到 Worker，避免运行时随意装入第三方 `.so`。

### 表 D3-1：方法调用约束

| 方法 | 允许调用线程 | 资源限制 | 前置条件 | 后置条件/失败 |
|---|---|---|---|---|
| `load()` | Worker loader（非 RT） | 允许模型文件 I/O 和预分配 | Created、manifest 与 robot 已校验 | Loaded；失败→Faulted，无设备输出 |
| `enter()` | Worker 控制线程；**非 RT 提交** | 不等待外部服务/磁盘 | Loaded/Exited；传感快照、形态和安全准入有效 | Entered，历史按规格初始化；失败→Faulted |
| `can_exit()` | Worker 控制线程 | 有界纯判据计算 | Running/Entered；快照新鲜 | `READY/WAIT/REFUSE`，不可改变设备状态 |
| `step()` | Worker 100 Hz 计算线程 | ≤指定 `worker_budget_ns`；禁止磁盘和未界定阻塞 | Entered/Running，输入时间有效，缓冲预分配 | 候选输出或错误，不保证被 RT 采用 |
| `exit()` | Worker 控制线程 | 不阻塞 RT；释放大资源转 loader | RT 已撤销其 Epoch；Exiting | Exited，失败锁存 Faulted |
| `status()` | Worker 非阻塞快照读取 | 常数时间 | 任意状态 | 返回当前 Runner 状态副本 |

**线程安全：** 每个 `RunnerInstance` 的 `enter/can_exit/step/exit` 均由同一 Worker 执行线程串行调用；不同 Runner 实例可以并行执行，但不能共享可写的历史、滤波或后端会话。`status()` 从版本化只读镜像读取。`load()` 和 `exit()` 不与 `step()` 同时访问同一实例。任何第三方库抛出的异常必须在 Worker 包装层捕获；不得跨进程或跨 `noexcept` 接口传播。RT 从不调用 `IRunner`。

### D3.2 类型与 C++ 签名

```cpp
// 伪代码。内存 span 指向调用方预分配区；跨进程另用固定布局 IPC。
using TimeNs = uint64_t;
using ActionEpoch = uint64_t;
using TickId = uint64_t;
using JointMask = uint64_t;             // 首版支持至多 64 个可控关节

enum class Errc : uint32_t {
    Ok = 0, InvalidManifest = 1001, TopologyMismatch = 1002,
    BadTensor = 1003, InvalidState = 2001, GuardWait = 2002,
    GuardRefuse = 2003, StaleFeedback = 3001,
    SafetyDenied = 3002, Timeout = 4001,
    ResourceExhausted = 4002, Internal = 5001
};
struct Status { Errc code; uint32_t detail; bool ok() const noexcept; };
template<class T> struct Result { Status status; T value; };

enum class RunnerLifecycle : uint8_t {
    Created, Loaded, Entered, Running, Exiting, Exited, Faulted
};
enum class ExitKind : uint8_t { READY, WAIT, REFUSE };
struct ExitDecision {
    ExitKind kind;
    uint32_t reason_code;
    TimeNs retry_not_before_ns; // WAIT 时有效，非阻塞
};
struct JointTarget {
    uint16_t index;             // RobotDescription 规范索引
    uint8_t mode;               // POSITION/VELOCITY/TORQUE/DAMPING/PASSIVE
    bool enabled;
    float q_rad, dq_radps, tau_nm, kp, kd;
};
struct RunnerOutput {
    ActionEpoch epoch;
    TickId tick_id;
    TimeNs snapshot_stamp_ns;
    TimeNs deadline_ns;
    JointMask owns_mask;
    uint16_t target_count;
    JointTarget* preallocated_targets;  // 内存属 Worker arena
    uint16_t phase_id;
    bool done;
    bool exit_ready;
    uint32_t fault_code;
};
struct RobotStateSnapshot;    // 不可变、含各源 stamp/valid/序号
struct MotionReference;       // 已仲裁、有 TTL/坐标系
struct TransitionContext;    // 阶段、事务与预留 epoch
struct StepInput {
    const RobotStateSnapshot& state;
    const MotionReference& reference;
    const TransitionContext& transition;
    TickId tick_id;
    TimeNs deadline_ns;
};
struct LoadContext;           // 资产哈希、校验后描述、预分配器
struct EnterContext;          // 初态、预留 Epoch、历史规则、初始参考
struct RunnerStatus;          // 生命周期、phase、进度、故障码
struct RunnerManifest;
struct RobotDescription;
struct ExitReason;

class IRunner {
public:
    virtual ~IRunner() noexcept = default;
    virtual Status load(const RunnerManifest&,
                        const RobotDescription&,
                        LoadContext&) noexcept = 0;
    virtual Status enter(const EnterContext&) noexcept = 0;
    virtual ExitDecision can_exit(const RobotStateSnapshot&,
                                  const MotionReference&) const noexcept = 0;
    virtual Status step(const StepInput&, RunnerOutput&) noexcept = 0;
    virtual Status exit(ExitReason) noexcept = 0;
    virtual RunnerStatus status() const noexcept = 0;
};
```

**ABI 细节与裁决：** `JointTarget*` 仅存在 Worker 内部且容量由 Registry 校验；跨 IPC 传固定大小数组（`MAX_JOINTS=64` 的容量上限、实际 `joint_count`），不允许指针跨进程；`RunnerOutput` 附带 `manifest_hash`/`boot_id` 的完整身份在 IPC 外层 `CandidateHeader`。`float`/枚举字节序、padding、序列化布局由生成的 schema 管理。64 是软件第一版容量选择而不是 Collie 实际关节数；超过上限须发布新的 IPC schema 和兼容性测试。

## D3.3 类图：八种 Runner 与三个适配件

```mermaid
classDiagram
  class IRunner { <<interface>> +load() Status +enter() Status +can_exit() ExitDecision +step() Status +exit() Status +status() RunnerStatus }
  class RlLocomotionRunner
  class WheelDriveRunner
  class TransitionRunner
  class BalanceRunner
  class ClassicalPoseRunner
  class RecoveryRunner
  class PlaybackRunner
  class OverlayRunner
  class ObservationBuilder { +build(snapshot, ref, spec, buffers) Status }
  class InferenceBackend { <<interface>> +load(model, tensor_spec) Status +warmup() Status +run(inputs, outputs, deadline) Status }
  class ActionCodec { +decode(raw, action_spec, out) Status }
  class RunnerContext { +ObservationHistory history +FilterState filter +PreviousAction action }
  IRunner <|-- RlLocomotionRunner
  IRunner <|-- WheelDriveRunner
  IRunner <|-- TransitionRunner
  IRunner <|-- BalanceRunner
  IRunner <|-- ClassicalPoseRunner
  IRunner <|-- RecoveryRunner
  IRunner <|-- PlaybackRunner
  IRunner <|-- OverlayRunner
  RlLocomotionRunner --> ObservationBuilder
  RlLocomotionRunner --> InferenceBackend
  RlLocomotionRunner --> ActionCodec
  RlLocomotionRunner --> RunnerContext
  BalanceRunner --> InferenceBackend
  TransitionRunner --> RunnerContext
```

`WheelDriveRunner` 可以使用经典轮腿控制律或 ONNX 策略，算法选择由 manifest 的 `implementation` 指定；两种实现的 `StepInput/RunnerOutput` 契约一致。`RecoveryRunner` 是受限动作 Runner，不能自行解除 ESTOP。安全的 DAMPING/HAL fallback 是 **RT/HAL 内置安全执行路径**，不依赖上述任何一般 Runner 的 `step()`。

## D3.4 八类 Runner 接口卡

### 表 D3-2：Runner 输入、出口与必要资产

| Runner | 参考输入与反馈 | 输出模式/所有权 | Enter / Exit / 完成条件 | 失败与必交资产 |
|---|---|---|---|---|
| `WheelDriveRunner` | `vx,vy,wz`（m/s, rad/s），轮速、腿关节、IMU、接触可信度 | 腿+轮的关节位置/速度/力矩目标，所有权由 mask 声明 | 四轮支撑稳定进入；零速、轮速/滑移/姿态稳定才退出 | 滑移/反馈异常→停车/安全；交付轮腿映射、速度域、控制模式、Obs/ActionSpec、制动包络 |
| `RlLocomotionRunner` | 当前速度参考、关节/IMU、历史动作、观测历史 | 模型定义的逐关节目标 | 输入张量有效且模型预热；退出按停止/接触窗口 | 推理超时/NaN→无候选；交付模型、tensor IO、逐维规格、Golden |
| `ClassicalPoseRunner` | 姿态/高度参考、关节和 IMU | 关节位置+增益，必要时低速轮制动 | 进入姿态包络；误差与低速保持窗口满足才完成 | 超时/过流→SAFE；交付插值曲线、增益、限位、完成窗口 |
| `TransitionRunner` | Q2B/B2Q 请求、phase 参考，完整关节/IMU/接触/轮速 | 相位相关腿轮目标，通常独占全部承重关节 | 初态包络+净空；阶段判据；最终形态接触/姿态保持成功 | 失败只走当前 phase 可行的认证回退或 DAMPING；交付相位表、模型/轨迹、phase guard、超时/回退、Golden |
| `BalanceRunner` | 姿态/速度参考，IMU、轮接触、关节、可用估计量 | 承重/姿态关节目标 | 双足支撑有效且输入新鲜；可退出需姿态/轮速满足移交条件 | 失衡→安全保护；交付动态支撑域、失稳阈值、输出模式、扰动测试 |
| `RecoveryRunner` | 安全授权、倒地方向、环境净空、有效反馈 | 受限恢复轨迹/策略 | 必须由安全系统授权，场地清空；固定重试上限 | 超时/净空变化→DAMPING；交付环境授权、可恢复姿态集、最大次数、Golden |
| `PlaybackRunner` | `.mref` 时标/关节参考，关节反馈 | 轨迹关节目标、限定 mask | 起点误差/速度满足；时间轴完成且跟踪误差稳定 | 轨迹越界/超时→停用；交付轨迹、采样规则、增益、校验和 |
| `OverlayRunner` | 手势/头臂参考、主 Runner 稳定态、对应关节反馈 | 仅已拥有的局部 mask | 主动作允许组合、所有权不冲突；主动作退出前撤销 overlay | mask 冲突/失联→同步取消，交付组合白名单、返回中性姿态与时间窗口 |

**首版开口控制：** Q2B、B2Q、Balance、Recovery、表演等接口可先实现，但对应 Collie 资产和物理证据缺失时必须 `enabled=false`，任何调用返回明确 `ACTION_NOT_RELEASED`，不能用 T1 资产替代。


### 表 D3-3：Q2B/B2Q 的五阶段物理契约（接口默认，阶段名称为建议）

| 方向 / Phase | 进入守卫 | 输出与持续监测 | 完成判据 | 超时与回退 |
|---|---|---|---|---|
| Q2B `ADMIT` | QuadStop 已稳定；轮速小；净空许可有效 | 无变形输出，复查姿态/载荷 | 所有门控连续有效 | 未提交新 Epoch：保留原有 QuadStop；否则保护 |
| Q2B `PRELOAD` | 当前支撑与姿态处在训练包络内 | 预加载重心、增益/轮制动按资产控制 | 指定关节误差、接触窗口达标 | 只允许已验证的当前四足安全姿态回退 |
| Q2B `TRANSFER` | 接触与轮速满足支撑转移条件 | 逐拍监测角速度、支持点、滑移 | 新支撑接管且旧支撑释放符合资产定义 | **默认不自动倒放**；失稳→DAMPING/设备保护 |
| Q2B `UPRIGHT` | 支撑转移成功，姿态仍在包络 | 动态平衡接管准备；禁止 Overlay | 终态姿态、负载、支撑均有效 | 仅 phase-specific 认证退路，否则保护 |
| Q2B `STABILIZE` | BalanceRunner 已预热并给出合法首拍 | 物理稳定窗口，双足动态反馈 | 姿态/接触/滑移/关节误差持续达标 | 不宣告 `switch_ready`，进入可验证保护 |
| B2Q `ADMIT` | Balance 稳定，速度零，Overlay 已退出，净空有效 | 关闭新速度和 Overlay 请求 | 起始条件满足 | 未提交 B2Q 时保留合法 Balance |
| B2Q `LOWER` | 上身/腿部下降目标及地面支撑有效 | 控制下降轨迹、关节模式和力矩 | 下降至资产阶段包络 | 无认证退路→保护，不能盲目逆序回升 |
| B2Q `TRANSFER` | 前/后肢准备接触，姿态有效 | 监控接触建立、滑移、关节误差 | 四点/四轮支撑条件达到阈值 | 只用 phase-specific 认证回退，否则 DAMPING |
| B2Q `CONTACT` | 新接触连续可信 | 调整足轮载荷与接触控制 | 承重分配与轮速稳定 | 接触缺失不能宣布变形完成 |
| B2Q `STABILIZE` | QuadStand 准备完毕 | 持续零速与支撑检查 | 稳定保持后切入 QuadStand | 超时→当前形态验证的安全路径 |

各阶段必须在 `TransitionRunner` 资产中声明 `phase_id, entry_predicates, active_limits, completion_predicates, phase_timeout_ms, fallback_by_fault`。表内没有填固定角度、支撑力、超时时长，是因为这些必须在 **Collie** 本体/资产实测后签发；若缺失任一活跃阶段的 `timeout`、无法证明适用的保护手段，则该动作 `release.status=DISABLED`。阶段转换本身也要成为可回放的状态事件。

## D3.5 `enter / can_exit / step` 伪代码

```cpp
Status RuntimeRunner::enter(const EnterContext& c) noexcept {
    if (state_ != Loaded && state_ != Exited) return error(Errc::InvalidState);
    if (!valid_form(c.snapshot, manifest_.entry.form)) return error(Errc::GuardRefuse);
    if (!check_freshness_and_finiteness(c.snapshot, manifest_)) return error(Errc::StaleFeedback);
    if (!check_support_and_reference(c, manifest_.entry)) return error(Errc::GuardWait);
    // 只修改 Worker 私有状态，不提交 HAL/RT Epoch。
    obs_history_.reset(manifest_.obs_spec.initial_fill, c.snapshot);
    filter_state_.reset(manifest_.obs_spec.filter_initial_state, c.snapshot);
    previous_action_.reset(manifest_.action_spec.initial_action);
    transition_phase_ = manifest_.initial_phase;
    reserved_epoch_ = c.reserved_epoch;
    state_ = Entered;
    return ok();
}

ExitDecision RuntimeRunner::can_exit(const RobotStateSnapshot& s,
                                     const MotionReference& r) const noexcept {
    if (state_ != Running) return {ExitKind::REFUSE, REASON_NOT_RUNNING, 0};
    if (!fresh_and_finite(s)) return {ExitKind::REFUSE, REASON_FEEDBACK, 0};
    if (phase_is_uninterruptible()) return {ExitKind::WAIT, REASON_PHASE, phase_end_ns_};
    if (abs(r.vx_mps) > exit_vx_limit_ || wheel_speed_not_stable(s))
        return {ExitKind::WAIT, REASON_SPEED, next_tick_deadline_};
    if (!support_valid(s)) return {ExitKind::REFUSE, REASON_SUPPORT, 0};
    return {ExitKind::READY, 0, 0};
}

Status RuntimeRunner::step(const StepInput& in, RunnerOutput& out) noexcept {
    if (state_ != Entered && state_ != Running) return error(Errc::InvalidState);
    if (in.transition.epoch != reserved_or_active_epoch_) return error(Errc::InvalidState);
    if (!snapshot_valid(in.state) || !reference_valid(in.reference))
        return error(Errc::StaleFeedback);
    if (steady_now_ns() >= in.deadline_ns) return error(Errc::Timeout);

    if (manifest_.implementation == Impl::ONNX) {
        if (!obs_.build(in, manifest_.obs_spec, preallocated_inputs_).ok())
            return error(Errc::BadTensor);
        if (!backend_.run(preallocated_inputs_, preallocated_outputs_,
                          in.deadline_ns).ok()) return error(Errc::Timeout);
        if (!codec_.decode(preallocated_outputs_, manifest_.action_spec, out).ok())
            return error(Errc::BadTensor);
    } else {
        if (!classical_step_bounded(in, out).ok()) return error(Errc::Internal);
    }
    if (!finite_targets(out) || out.owns_mask != manifest_.owns_mask)
        return error(Errc::BadTensor);
    if (steady_now_ns() >= in.deadline_ns) return error(Errc::Timeout);
    // 只有成功完成的候选才推进历史；绝不能把失败/超期结果当 prev_action。
    history_.commit(in.tick_id, preallocated_inputs_, out);
    out.tick_id = in.tick_id;
    out.deadline_ns = in.deadline_ns;
    return ok();
}
```

**关键审计补充：** 上述 `deadline` 只帮助 Worker 自行识别超时，不能中断已经进入不可取消状态的 ONNX 调用；RT 独立依据截止时间拒绝候选，HAL 独立依据命令时效进入保护。推理执行线程挂死时，Worker Supervisor 可重启 Worker；重启不允许复用旧 Session/Epoch。

### 失败/超时处理原则

| 故障 | Worker 动作 | RT 动作 | 上游状态 |
|---|---|---|---|
| 当前拍模型超时 | 结果标 INVALID，不推进历史 | 本拍没有新候选，按 Action 输出 TTL 与保护规则处理 | `INFERENCE_DEADLINE_MISS` |
| 出现 NaN/Inf | 不解码、不提交 | 禁止正常候选；Guard 命中时触发保护 | 锁存 `NONFINITE_OUTPUT` |
| 观测缺项或时间倒退 | 标本拍无效 | 反馈失效触发安全 | `STALE_FEEDBACK` |
| load/enter 失败 | 保留旧 Worker 实例，不提交新目标 | 原 Epoch 不变 | `PREPARE_FAILED/ENTER_FAILED` |
| Worker 崩溃 | Supervisor 检测并重建受限 Worker | 不等待重启，拒绝所有旧候选 | `WORKER_LOST` |
| Exit 守卫长时间 WAIT | 固定间隔重新判据 | 继续当前有效动作 | `WAIT_EXIT`→超时则 `FAILED` |

## D3.6 历史缓冲与状态保留

**裁决：每个 RunnerInstance 的 `RunnerContext` 独占观测历史、滤波状态、上次输出、策略隐状态（若存在）和轨迹相位。** `ObservationBuilder` 负责装配这些状态，不持跨实例的可写全局历史。Snapshot、HAL 反馈序号和源速度时效属于 RT 的共享只读系统输入，不随 Runner 退出清空。

| 状态 | 所有者 | `enter` 默认 | 旧 Runner `exit` | 允许跨策略保留条件 |
|---|---|---|---|---|
| 原始关节/IMU Sample | RT/HAL Snapshot | 连续更新 | 不清空 | 与 Runner 无关 |
| 速度源各自 seq/TTL | RT VelocityArbiter | 保留授权来源，转形态可强制零速 | 不清空来源记录 | 速度参考必须重新通过当前 Action 门控 |
| Obs history | RunnerInstance | 按 `initial_fill` 重置 | 冻结/销毁 | 仅 manifest 明示共享且 ObsSpec hash、频率、坐标、历史顺序一致 |
| Filter state | RunnerInstance | 由首帧/预定值复位 | 丢弃 | 仅明确同构滤波器且回放证明连续 |
| `previous_action` | RunnerInstance | 按 ActionSpec 默认值设置 | 丢弃 | 仅显式迁移规则，禁默认沿用 |
| RNN hidden state | RunnerInstance | 指定零向量/资产默认值 | 丢弃 | 明示网络相容才可迁移 |
| Transition phase | TransitionRunner | phase 0 或指定安全入口 | 丢弃 | 不跨独立过渡动作复制 |
| ActionEpoch | RT | 新接管时递增 | 不回退 | 永远单调 |
| Safety fault latch | SafetyKernel | 不随 Runner 改变 | 保留 | 仅经过安全复位可清 |

首帧规则必须在 ObsSpec 固定：`repeat_first/zeros/reference_pose/explicit_asset` 选一个；`zeros` 只有训练也用同样填充且物理上合法才允许。历史顺序（旧→新还是新→旧，是否包含当前帧）必须逐维 Golden 签收。禁止“先清历史后退出旧动作”导致当前控制器突然观测改变。

## D3.7 三条完整时序图

### 图 D3-2：四轮行走的一拍（Worker 100 Hz，RT 200 Hz）

```mermaid
sequenceDiagram
 autonumber
 participant H as HAL
 participant RT as mc_rt
 participant W as Worker/ObsBuilder
 participant I as Inference
 participant C as Codec
 participant G as JointMux+Guard
 H-->>RT: joint/IMU(sample_stamp,seq) 200~1000Hz
 RT->>RT: 采样&对齐 snapshot(n), velocity TTL
 RT->>W: snapshot(n), ref(n), epoch, deadline via SHM
 W->>W: obs blocks + history
 W->>I: named tensor inputs
 I-->>W: named tensor outputs
 W->>C: raw outputs + ActionSpec
 C-->>RT: candidate(n,epoch,mask,deadline) SHM
 RT->>RT: tick边界核对epoch、时效和版本
 RT->>G: Primary + Overlay 目标
 G-->>RT: safe_joint_target / fault
 RT->>H: JointTarget(seq,deadline) 200Hz
 Note over RT,H: 两个发布拍之间仅按批准的整形规则生成中间目标
```

### 图 D3-3：QuadStop→Q2B→BipedBalance→B2Q

```mermaid
sequenceDiagram
 autonumber
 participant T as Task Engine
 participant P as PolicyManager
 participant R as mc_rt
 participant W as Runner Worker
 participant S as Safety
 T->>P: SetBehavior(BIPED_STAND,request_id)
 P->>P: Graph path: Drive→Stop→Q2B→Balance
 P-->>T: ACCEPTED + route + execution_id
 P->>W: Preload Stop,Q2B,Balance,B2Q
 W-->>P: READY (asset hashes checked)
 P->>R: Request switch to Stop
 R->>W: old.can_exit(snapshot)
 W-->>R: READY when wheel/body speeds stable
 R->>W: Stop.enter(reserved_epoch)
 W-->>R: valid first candidate
 R->>R: atomic commit Stop epoch++
 R->>R: Stop stable guard
 P->>R: Request Q2B (safety clearance checked)
 R->>W: Q2B.enter with phase/guards
 W-->>R: valid candidate
 R->>R: atomic commit Q2B epoch++
 loop Each phase during Q2B
  W-->>R: bounded candidate + phase + contact check
  R->>S: publish health/phase
 end
 R->>R: Q2B final pose/contact stable window
 P->>R: Prepare Balance
 R->>R: atomic commit Balance epoch++
 R-->>T: STABILIZING, then RUNNING, switch_ready=true
 T->>P: SetBehavior(QUAD_STAND)
 P->>R: Balance→B2Q→QuadStand
 R->>R: cancel overlays, verify exit and atomic B2Q commit
 R->>R: B2Q terminal support guard, then QuadStand
 R-->>T: QUAD_STAND stable
```

所有 phase 的 `enter/exit/timeout/fallback` 在图定义；Q2B/B2Q 不能按两份网络权重做线性插值。机械净空是上游 Safety/Perception 的**短期许可**，进入前再次确认，转形态中丢许可按安全策略处理。

### 图 D3-4：切换中急停/反馈过期抢占

```mermaid
sequenceDiagram
 autonumber
 participant HW as 急停/传感器
 participant HAL as device_hal
 participant S as mc_safety
 participant RT as mc_rt
 participant W as Worker
 participant P as Gateway
 HW-->>HAL: 物理急停（硬件链可直接动作）
 HAL-->>S: estop latch / 反馈状态
 S-->>RT: revoke lease + ESTOP event
 RT->>RT: stop accepting candidates immediately
 W-->>RT: late Q2B candidate(old epoch)
 RT->>RT: reject late candidate
 RT-->>HAL: safety target if software path still applicable
 HAL->>HAL: hardware/driver protection remains authoritative
 RT-->>P: FAULT/ESTOP event, active epoch invalidated
 Note over S,HAL: 如果 Worker 或 Gateway 永远无响应，RT/HAL 保护仍执行
```

在**非硬件急停**的反馈过期场景，SafetyKernel 撤销正常许可，OutputGuard 选择经形态验证的 SAFE_HOLD/DAMPING；若 RT 自身停机，HAL 看门狗兜底。任何情况下都不能用“等待正在运行的 ONNX 返回”作为安全动作前置条件。

---

# D4. PolicyManager、ActionGraph 和 ActionBundle

## D4.1 三类注册表与预加载策略

| 注册表 | 主键 | 内容 | 更新时机 |
|---|---|---|---|
| BehaviorRegistry | `behavior_id` | 业务能力→可用 Action/权限 | 只读发布版本 |
| ActionRegistry | `action_id@version` | Bundle、Manifest、适用拓扑/形态、release 状态 | 启动/安全状态 OTA 激活 |
| RunnerFactoryRegistry | `class_id@abi_version` | 审核后的工厂、实现能力、依赖 | 构建/启动注册 |

加载顺序：验证 RobotDescription 与校准签名→解析 Bundle/Manifest→校验模型/轨迹 SHA 与 Tensor IO→生成 Obs/ActionSpec 映射→校验 masks/组合矩阵→预分配→预热模型→Golden smoke test→标记 `AVAILABLE`。热加载不在 P0 开放；加载不能打断正在运行的控制。`DISABLED/BROKEN/AVAILABLE/ACTIVE` 是**资产状态**，与 ActionExecution 运行阶段分离。

## D4.2 ActionGraph / TransitionGraph

```mermaid
flowchart LR
 SAFE["安全抢占：任意态→Guard/HAL，不走Graph"]
 STAND[QuadStand] <--> DRIVE[QuadWheelDrive]
 DRIVE --> STOP[QuadStop]
 STOP --> Q2B[TransitionQ2B]
 Q2B --> BAL[BipedBalance]
 BAL --> B2Q[TransitionB2Q]
 B2Q --> STAND
 DRIVE --> TER[QuadTerrain_P1_DISABLED]
 TER --> DRIVE
 Q2B -.失稳.-> SAFE
 BAL -.失稳.-> SAFE
 B2Q -.失稳.-> SAFE
```

**Graph 节点是 Action ID**，边带初态、环境许可、超时、物理完成、风险和故障出口。边校验不是纯图可达：必须在起点验证版本/能力，然后逐段在实时采样上验证 guards。安全出口是独立于 Graph 的高优先级硬规则，不允许通过删边消除。

```yaml
# action_graph.yaml 示例；完整配置见 Part 5
schema_version: "1.0"
actions: [quad_stand, quad_drive, quad_stop, q2b, biped_balance, b2q]
edges:
  - from: quad_drive
    to: quad_stop
    cost: 1
    guard: [body_state_fresh]
    timeout_ms: 1500                 # 占位，需 Collie 试验签发
    on_timeout: SAFE_HOLD            # 仅在该形态支持 SAFE_HOLD 时适用
  - from: quad_stop
    to: q2b
    cost: 3
    guard: [wheels_stopped, support_valid, clearance_token_fresh, no_payload]
    timeout_ms: 2000                 # 仅接口示例
    on_timeout: DAMPING
  - from: q2b
    to: biped_balance
    cost: 5
    guard: [q2b_terminal_envelope, rear_support_valid]
    timeout_ms: 2000
    on_timeout: DAMPING
```

`on_timeout` 不允许指向未认证的“反向倒放”。若返回原形态的回退轨迹只对部分 phase 有效，则配置为 `fallback_by_phase`，未覆盖阶段默认 DAMPING/硬件保护，禁止自动试错。

**启动静态校验：** 所有引用存在；每个 Action 与 Bundle 兼容；guard 名称有效；禁止重复/自环误配置；必需的可达目标有路径；不允许 P1 禁用动作出现在 P0 可执行路径；不存在自动无限循环；所有边有限 deadline 与故障目标；任何系统状态都保留非图式安全抢占。运行期路由默认使用带风险权重的最短合法路径，但路径权重不得取代现场实时守卫。

## D4.3 ActionBundle 与 Ownership

```yaml
schema_version: "1.0"
bundle_id: biped_demo
primary:
  action_id: biped_balance
  runner_id: balance_v1
  owns: [rear_left_leg, rear_right_leg, rear_left_wheel, rear_right_wheel]
  period_ms: 10
overlay_slots:
  - slot: gesture
    runner_class: OverlayRunner
    owns: [left_arm, right_arm]      # 仅示例：是否存在由 RobotDescription 判定
    allowed_action_ids: [biped_balance]
    terminate_on_primary_exit: true
    neutralize_before_transition: true
combination_rules:
  strict_disjoint_masks: true
  no_dynamic_ownership_changes: true
  on_conflict: REJECT
```

**必须检查：** `primary_mask & overlay_mask == 0`；任意两个 overlay masks 不重叠；未声明拥有的输出关节必须 `enabled=false`；同一 `JointTarget` 不可同时声明 POSITION 和 TORQUE 两种控制方式；运动必需关节如果没有 owner，不得沿用上一拍旧命令，必须由明确的 neutral/fallback owner 提供安全状态。若平衡策略需要头/臂反作用力进行平衡，则必须让该策略接收手势**参考量**，或训练兼容的联合控制策略，而不是最后写者覆盖。

Overlay 生命周期：只有主策略 `RUNNING && stable && allowed` 可以进入；主策略请求退出时先停止接收新的 overlay，通知已有 overlay 回到经验证中性姿态，超时则阻止普通切换或进入安全；**不能在主策略已经失去控制权后让 Overlay 继续操作承重关节**。运行中禁止动态抢占所有权；需要变更时必须提交新 Bundle 和新 Epoch。


### 表 D4-0：运行组合矩阵（初版默认）

| Primary | 无 Overlay | 非承重独立头部 | 非承重独立手臂 | 会影响重心/承重的手臂动作 |
|---|---|---|---|---|
| QuadStand | 允许 | 经标定和 HIL 后允许 | 经组合测试后允许 | 默认拒绝 |
| QuadWheelDrive | 允许 | 经受限速度/组合测试后允许 | 默认拒绝 | 拒绝 |
| QuadStop | 允许 | 默认拒绝 | 默认拒绝 | 拒绝 |
| Q2B/B2Q | 允许（仅过渡主动作） | 拒绝 | 拒绝 | 拒绝 |
| BipedBalance | 允许 | 仅 mask 不争用且稳定时允许 | 仅联合模型验证后允许 | 默认拒绝 |
| Recovery / Safety | 只允许对应内部保护执行 | 拒绝 | 拒绝 | 拒绝 |

“允许”仍须通过实时姿态与安全许可守卫；任何不存在的关节组自动不可用。对**需要共用承重关节**的手势，必须转为 Balance/WBC Runner 的高层参考输入而非第二路关节目标。

## D4.4 请求仲裁和业务受理

### 表 D4-1：来源能力与优先级（数值是 Collie 建议，不复制 T1）

| 来源 | ActionRequest | VelocityRef | Overlay | SafetyEvent | 默认优先级/限制 |
|---|---|---|---|---|---|
| 物理硬件急停 | 不适用 | 不适用 | 不适用 | 独立硬件 | 总是最高，无需网络许可 |
| PlatformSafety（可信进程） | 保护性取消 | 限速/停止约束 | 取消 | 可升级/锁存 | 安全约束不参与普通数值竞争 |
| 本地授权遥控器 | 仅授权的站立/停止等 | 是 | 有限 | 允许请求停车，不能解除安全 | priority 90，必须持有效 ControlLease |
| Task Engine | 是 | 仅授权资源会话 | 是 | 可请求安全升级 | priority 60，任务级仲裁权威 |
| 内部导航/跟随 | 不直接发 Action | 是 | 否 | 请求停止 | priority 50，控制资源须获任务授权 |
| SDK/App 业务入口 | 经 Task Engine | 经授权网关 | 经 Task Engine | 只能请求更严格保护 | priority 40，不能直达 RT |
| 未授权/调试接口 | 否 | 否 | 否 | 仅硬件特权路径 | 拒绝、审计 |

优先级比较只在**同一种可比较的请求/速度资源**内生效；不允许将导航速度优先级与安全严重度简单相加。物理急停和 MC 硬保护绕过普通排队。

```mermaid
flowchart TB
 REQ["请求 request_id/source/deadline"] --> AUTH["权限+会话+幂等查找"]
 AUTH -->|不合法| REJECT["REJECTED + reason"]
 AUTH -->|合法| SAF["平台/MC 安全准入"]
 SAF -->|拒绝| REJECT
 SAF --> G["ActionGraph 路由+资源检查"]
 G -->|不可达| REJECT
 G -->|资源繁忙| Q{可排队?}
 Q -->|是且 TTL 足够| QUEUED["QUEUED 上限有界"]
 Q -->|否| REJECT
 G -->|允许| ACK["ACCEPTED + execution_id + plan"]
 ACK --> SW["异步切换与状态事件"]
```

幂等键：`(source_id, session_id, request_id)`，在本次会话与持久化审计窗口内映射到同一 `execution_id`。相同键而 payload/hash 不同返回 `IDEMPOTENCY_CONFLICT`；相同请求不重复启动 Action。受理响应**不等于**物理稳定或完成；上层必须订阅阶段流或按 `execution_id` 查询最终状态。

背压：每 source 最多 8 个排队 Action；系统总队列默认 32，超过拒绝 `RESOURCE_BUSY`；导航速度不排队，按 source 保存最新有效样本并丢弃旧 seq。切换过程中只允许安全抢占以及由当前图/guard 声明允许的请求。请求 deadline 到期若尚未提交，标失败；已提交动作的取消必须走受控退出或安全保护，不能“取消 RPC”直接断电。

## D4.5 原子切换协议

```mermaid
sequenceDiagram
 autonumber
 participant P as PolicyManager
 participant W as Worker
 participant RT as SwitchCoordinator in mc_rt
 participant G as OutputGuard
 participant H as HAL
 P->>P: REQUESTED→PREPARING 解析路径
 P->>W: preload/enter(target, reserved_epoch)
 W-->>P: ready + validated first candidate
 P->>RT: PREPARE(tx, old_epoch, target, masks)
 RT->>W: request can_exit(old) on fresh snapshot
 W-->>RT: READY/WAIT/REFUSE
 RT->>RT: WAIT_EXIT; re-check guards
 RT->>G: require valid safety lease and target candidate
 G-->>RT: valid to commit
 RT->>RT: ENTERING: atomic active_epoch=reserved_epoch at tick boundary
 RT->>H: first target command with new epoch
 RT-->>P: TRANSITIONING / STABILIZING / RUNNING progress
 Note over P,RT: 未提交则可维持旧合法控制；已提交则旧 Epoch 永久失效
```

状态依次 `REQUESTED → PREPARING → WAIT_EXIT → ENTERING → TRANSITIONING → STABILIZING → RUNNING`。失败进入 `FAULT/SAFE`（失败原因保留 `failure_phase`）；不支持“默默跳过中间阶段”的外部状态发布。一个 committed Epoch 下只允许一个 primary owner。RT 持有 `active_epoch` 单写变量；跨进程控制消息用预分配双缓冲和原子序号提交，不能将多个独立原子变量逐个当作事务。

```cpp
// RT 唯一线程中，在 5ms 发布边界调用；无锁/无分配/无阻塞。
Status SwitchCoordinator::try_commit(const PreparedSwitch& p,
                                     const RtSnapshot& snap) noexcept {
    if (p.expected_old_epoch != active_.epoch) return reject(EPOCH_CONFLICT);
    if (!p.graph_edge_valid || !p.exit_ready || !p.target_entered) return reject(GUARD_WAIT);
    if (!fresh_and_finite(snap) || !safety_.normal_output_permitted()) return reject(SAFETY_DENIED);
    if (!p.candidate.valid_for(p.reserved_epoch, snap, now_ns())) return reject(CANDIDATE_INVALID);
    if (!ownership_valid(p.bundle) || !guard_.preflight(p.candidate, snap)) return reject(CONFLICT);
    // PreparedSwitch 是封存的整块数据；active_ 仅在本线程中修改。
    ActiveExecution next = p.make_active();
    active_ = next;
    previous_candidate_.invalidate();
    status_.publish_epoch_change(active_.epoch);
    return ok();
}
```

**过渡期间故障：** 在提交前，如果旧 Runner 仍正常，则取消准备并继续旧 Action；提交后按阶段化 `fallback_by_phase` 决策，只有经验证的回退允许自动执行，否则安全保护。Overlay 必须先退出或在同一 RT 提交事务中被撤销，不能留用旧 Epoch。`last valid` 输出不等于 `current valid`，遵守候选 TTL。

## D4.6 `switch_ready`、完成与 MotionStatus

**严格定义：** `switch_ready=true` 当且仅当：`phase == RUNNING`、本次 Action 的物理稳定窗口成立、没有正在进行的切换事务、当前反馈有效、安全状态允许该类切换、`can_exit` 对新快照给出 READY（或 Action 显式定义允许的安全退出点）、所有 overlay 满足退出条件。`action_done` 对 ONE_SHOT 表示其自身完成，不代表后继 Action 已接管；`stable=true` 不代表 `switch_ready=true`。

### 表 D4-2：`MotionStatus` 字段及发布规则

| 字段 | 类型 | 含义/单位 | 更新规则 |
|---|---|---|---|
| `boot_id` | 128-bit ID | 本次系统启动代号 | 启动时生成 |
| `seq,stamp_ns` | uint64 | 状态序号/单调时钟 ns | 50 Hz 单调递增 |
| `request_id,execution_id` | ID | 请求/执行实例 | 切换过程保持关联 |
| `session_id,source_id` | ID | 来源身份 | 变更事件 |
| `current_action,target_action` | string/ID | 当前物理承接动作与目标动作 | 提交 Epoch 时 current 才改变 |
| `action_epoch` | uint64 | 当前活动代数 | 原子提交时增加 |
| `phase,transition_phase` | enum | 切换阶段/物理过渡子阶段 | 有序推进或显式失败 |
| `form` | enum | QUAD/TRANSFORM/BIPED/UNKNOWN | 必须有物理依据，不靠请求猜测 |
| `stable,switch_ready,action_done` | bool | 各自独立语义 | 按守卫重新计算 |
| `active_primary,active_overlays` | ID 列表 | 当前组合 | RT 已提交的 Bundle |
| `effective_velocity,source,age_ms` | floats/ID/int | 仲裁后速度、来源和年龄 | 50 Hz 镜像 |
| `safety_state,latched_fault` | enum/code | MC 安全状态与锁存故障 | 安全事件驱动 |
| `feedback_age_max_ms,inference_age_ms` | float | 最坏反馈/候选年龄 | 50 Hz 镜像 |
| `release_id,manifest_hash` | 字符串/hash | 资产溯源 | Action 提交时更新 |

除 50 Hz `MotionStatus` 外，`MotionEvent` 事件级可靠地记录 ACCEPTED、PREPARING、WAIT_EXIT、ENTERING、TRANSITIONING、STABILIZING、RUNNING、COMPLETED、FAILED、SAFETY_OVERRIDE。事件必须带 `event_seq` 和 `execution_id`，使订阅方即使丢消息也能通过 `GetState(execution_id)` 重建结果。`phase` 在**同一个 execution_id** 内单调；新请求创建新的 execution_id，不要求跨执行实例枚举值递增。

## D4.7 对 Q4、Q5 的六要素裁决

| 问题 | 决策 | 理由 | 替代方案 | 代价 | 切换条件 | 验证方法 |
|---|---|---|---|---|---|---|
| Q4 过渡 | Q2B/B2Q 各有 TransitionRunner manifest、phase、接触/姿态守卫和 phase fallback；无资产禁用 | 形态改变时重力、接触和惯量变化，非简单角度插值 | 位控线性插值/倒放 | 独立资产与安全试验 | 本体证实受机械约束的准静态运动且完整物理包络可验证时，可用经典 TransitionRunner | 仿真轨迹 envelope、HIL、低能量实机、故障时各 phase 退路 |
| Q5 叠加 | 主/叠加精确 mask，静态预检、RT 复核，主退出则 overlay 停止 | 防止双写与平衡争用 | `ALL/UPPER` 粗粒度或最后写覆盖 | 需要组合矩阵、可能要求策略改输入 | 如果训练证实允许共享关节，改为单个 WBC Runner 消费 overlay 参考，不放开双写 | 每对 Bundle mask 组合测试、接管竞态、主进程死亡和追踪误差 |

**Part 2 本部分完成度：100%（D3–D4 设计稿）；待补：Collie 实际退出/稳定窗口、Q2B/B2Q 的资产与各 phase 物理回退表需运控和本体实测签发。**


---

# Collie 轮足机器人运控服务架构设计 V1.0 — Part 3

> **范围：D5 每拍数据链路；D6 上下游接口。** 与 Part 1–2 共享：Worker 100 Hz、RT 200 Hz、HAL 独立、`boot_id/action_epoch/tick_id`、五类 Runner、唯一命令出口。以下数值是【建议】设计预算/样例，不是 Collie 已达成的测量值；T1 对标证据仅作结构参考。【事实 R8–R10】T1 的不同 ONNX 包存在不同输入张量与后处理配方，不能复制固定维度。

# D5. 每拍数据链路

## D5.1 时间、数据身份与单调性

系统同时记录三种时间：①采集端**单调时钟** `sample_mono_ns` 用于本机延迟和数据顺序；②跨板同步映射后的 `robot_time_ns` 用于对齐；③`wall_utc_ns` 只用于审计和对外显示，禁止直接用于控制过期判断。跨板必须实测 PTP 或等效时钟映射的 offset、抖动和失锁行为；不可假设两台主机的 `CLOCK_MONOTONIC` 数值可直接相减。

```cpp
struct SampleHeader {
    uint64_t boot_hi, boot_lo;      // 防重启后旧包混入
    uint64_t producer_seq;
    uint64_t sample_mono_ns;        // 采样设备本地单调时间
    uint64_t robot_time_ns;         // 已验证的统一时基时间
    uint32_t clock_domain_id;
    uint32_t time_sync_quality;     // SYNCED/DEGRADED/UNSYNCED
    uint64_t receive_mono_ns;       // MC 接收时间
    uint64_t valid_bits;
};
```

只要时间同步失效，就停止使用需跨板时间精确对齐的动态参考；HAL 和 IMU 的本地安全监控必须仍可工作。所有关键参考和候选有**独立** deadline，不能依赖最新消息到达时刻重置旧数据生命期。

## D5.2 RobotStateSnapshot

Snapshot 是**同一控制拍的不可变输入**，由 RT 预分配双缓冲/序列锁生成；Worker 只读。每类传感器保留各自采样时刻、seq、年龄、有效位和时间同步质量，不将全零当 invalid 的替代。

```cpp
constexpr size_t MAX_JOINTS = 64;
struct JointSample {
    uint16_t joint_index;       // 校验 RobotDescription 中的索引
    float q;                   // revolute: rad; prismatic: m
    float dq;                  // rad/s 或 m/s
    float tau;                 // N*m 或 N
    float motor_temp_c, winding_temp_c;
    float voltage_v, current_a;
    bool valid;
};
struct ImuSample {
    float quat_wxyz[4];         // unit quaternion，body->reference
    float omega_radps[3];       // body FLU
    float acc_mps2[3];         // body FLU，明确是否包含重力
    bool valid;
};
struct RobotStateSnapshot {
    uint64_t boot_id_hi, boot_id_lo, tick_id;
    uint64_t snapshot_robot_time_ns;
    uint32_t joint_count;
    JointSample joints[MAX_JOINTS];
    ImuSample imu;
    uint64_t joints_sample_ns, imu_sample_ns, contacts_sample_ns;
    uint64_t joints_age_ns, imu_age_ns, contacts_age_ns;
    uint64_t joint_valid_mask;
    uint32_t form, support_state, estimator_quality;
    float wheel_slip_ratio[4];  // 仅当有效且本体存在相应传感来源
    uint32_t fault_bits;
};
```

### 表 D5-1：状态对齐规则

| 输入 | 默认采样/对齐规则 | 失效判据（初始建议） | 反应 |
|---|---|---|---|
| 关节 q/dq/tau | 按 joint_index 映射到当前快照；相同 producer_seq 不重复使用新帧 | `age>15 ms`、序号倒退、缺失承重关节、NaN/Inf | Snapshot invalid；Guard 禁止正常输出 |
| IMU 四元数/角速度 | 四元数归一化并检查范数；有相邻有效样本才可 slerp；否则取最近有效样本并记录年龄 | `age>15 ms`、方向不合法、不同步、NaN/Inf | 平衡/过渡禁用；按形态选择保护 |
| 接触/支撑 | 明确接触估计器版本、置信度与延迟 | `age>30 ms` 或低可信，需由 Collie 调整 | 禁止依赖支撑的新进入/转换 |
| 机身速度/里程计 | 估计器提供值、协方差/质量与 stamp，不能直接用期望速度代替 | 时基不可信或估计质量不达标 | 降级或拒绝需要此量的 Action |
| 电机温度/电压/电流 | 设备序号与健康状态；允许较慢更新但不延缓严重故障 | 阈值从 HAL/本体标定；断流标 invalid | SafetyKernel/HAL 降级、驱动独立保护 |
| 外部避障/净空许可 | 带 source、场景、范围、issued/expiry、签名 | TTL 到期/当前形态不匹配 | 新过渡拒绝或撤销授权 |

对齐选择：优先使用 `snapshot_robot_time_ns` 前后包围样本做显式插值；最多允许配置的采样间隙；**不得为掩盖断流任意外推 IMU、关节或接触**。超过 `max_age` 即拒绝关键观测；如果某个维度被标为 optional，仍须明确 `missing_policy` 且该替代必须与训练一致。Snapshot 建立后不再修改，双缓冲写方需等待无读者或使用版本化环形块，不能覆盖 Worker 仍在读取的内存。

## D5.3 ObservationBuilder：逐维合同

```mermaid
flowchart LR
  H["HAL反馈 joint/IMU/contacts"] --> S["Snapshot：时间+有效性"]
  C["VelocityArbiter"] --> R["MotionReference：来源+TTL"]
  S --> M["Name→index 及关节映射"]
  R --> X["坐标变换+速度整形"]
  M --> F["按训练定义的滤波"]
  F --> B["ObsSpec 逐块构造"]
  X --> B
  P["Runner私有历史/prev_action"] --> B
  B --> V["finite/单位/clip/scale/shape检查"]
  V --> T["命名Tensor绑定+历史帧"]
  T --> I["InferenceBackend"]
```

**逐维 ObsSpec 必填列：** `tensor_name,index,block,element,source,source_field,joint_or_axis,unit,frame,offset,scale,clip_min,clip_max,filter_id,history_lag,initial_fill,missing_policy,dtype`。`offset` 定义为先减偏置：`normalized=(value-offset)*scale`，然后 clip；如果训练公式不同必须显式配置 transform 类型，不允许软件猜测。滤波器需写类型、系数/截止频率、实际采样间隔、启动状态及更新顺序。

### 表 D5-2：示例 ObsSpec 片段（只是字段规则示例，不代表 Collie 模型维度）

| tensor | index | block | source | unit / frame | transform | history / 缺失 |
|---|---:|---|---|---|---|---|
| `obs` | 0 | base_omega_x | imu.omega.x | rad/s / base_link | `(x-0)*0.25`, clip ±20 | 当前帧 / ERROR |
| `obs` | 1 | base_omega_y | imu.omega.y | rad/s / base_link | 同上 | 当前帧 / ERROR |
| `obs` | 2 | base_omega_z | imu.omega.z | rad/s / base_link | 同上 | 当前帧 / ERROR |
| `obs` | 3 | joint_pos_FL_hip | joint.q[index] | rad / joint | `(q-default_q)*1.0` | 当前帧 / ERROR |
| `obs` | 4 | command_vx | effective_ref.vx | m/s / base_link | `vx*1.0` | 当前帧 / ZERO_ON_VALID_TIMEOUT |
| `obs_history` | 0..K-1 | frame_stack | obs history | 无量纲 | 按冻结历史顺序拼接 | 显式初帧规则 |

上表数值仅用于说明公式；真实模型以训练导出的 CSV 为唯一来源。每个张量的名称、dtype、shape（包括 batch 和历史长度）与模型图一一核对；拒绝未声明的模型输入，拒绝缺少必需输出，不能只根据 `obs_nums` 推断配方。`previous_action` 必须规定它是原始网络输出、clip 后输出、解码后关节量还是 Guard 后关节量；建议默认保留**模型 clip 后动作**，但训练端不一致时必须改为训练定义。

### 初始化与历史

每个 RunnerInstance 独占 `ObservationHistory`。`enter` 按 manifest `initial_fill=repeat_first/zeros/reference_pose/asset` 构造；历史的元素顺序、是否包含当前帧、更新时点（仅成功 step 后）、间隔丢帧规则必须写进规格。离线回放必须比较**逐维实际张量值**；只比较最终轨迹不能发现错位。

## D5.4 InferenceBackend（多输入/多输出）

```cpp
struct TensorPortSpec {
    std::string name;
    DType dtype;                // FLOAT32/FLOAT16/INT8 等
    std::vector<int64_t> shape; // -1 维只能在批准的轴动态
    std::string semantic;       // action / critic_debug / hidden_out...
};
class InferenceBackend {
public:
    virtual Status load_and_validate(const Asset&,
        std::span<const TensorPortSpec> inputs,
        std::span<const TensorPortSpec> outputs) noexcept = 0;  // 非 RT
    virtual Status warmup(std::span<const GoldenInput>) noexcept = 0; // 非 RT
    virtual Status run(const TensorViews&, TensorViews&,
                       uint64_t deadline_ns) noexcept = 0;      // Worker
};
```

启动检查模型 SHA256、签名、backend ABI、provider/opset、tensor 逐名称/shape/dtype、量化参数、最大内存、输出有限性；预热至少 N=100 次（建议值）记录 p50/p99/max 和首次运行耗时，再进行目标平台下的截止时间测试。首版默认**同一模型会话串行推理**；多实例并发只在 WCET/内存验证后开放。GPU/NPU 若出现非确定性延迟、异步同步阻塞或设备 reset，不得将其直接接进 RT；Worker 可崩溃隔离。超时调用不能保证中断 ONNX 执行，依赖 RT 输出超期拒绝。任何运行时版本切换只在安全状态下完成，回退到已签名的上一个完整 Release。

## D5.5 ActionCodec：解码及物理控制语义

```cpp
Status ActionCodec::decode(const RawTensor& raw,
                            const ActionSpec& spec,
                            RunnerOutput& out) noexcept {
    if (!tensor_port_matches(raw, spec)) return error(BAD_TENSOR);
    if (!all_finite(raw)) return error(NONFINITE_OUTPUT);
    for (size_t i = 0; i < spec.action_dims; ++i) {
        const float a = clamp(raw[i], spec.min_raw[i], spec.max_raw[i]);
        const auto& j = spec.channels[i];
        if (j.mode == POSITION) {
            out[j.joint].q_rad = j.default_q + j.scale * a;
        } else if (j.mode == VELOCITY) {
            out[j.joint].dq_radps = j.scale * a;
        } else if (j.mode == TORQUE) {
            out[j.joint].tau_nm = j.scale * a + j.feedforward;
        }
        out[j.joint].kp = j.kp;
        out[j.joint].kd = j.kd;
        out[j.joint].mode = j.mode;
    }
    return valid_owned_channels(out, spec.owns_mask) ? ok() : error(MASK_MISMATCH);
}
```

**ActionSpec 逐输出维度必填：** `tensor_name,tensor_index,joint_name,mode,unit,scale,default,raw_clip,activation,kp,kd,tau_ff,limit_profile,owns,sign`。位置 `q` 用 rad（转动关节）或 m（移动关节）；速度 rad/s 或 m/s；力矩 N·m 或力 N；转动关节 `kp` 为 N·m/rad，`kd` 为 N·m·s/rad。关节机械方向变换由 HAL 依据 RobotDescription **统一执行一次**，ActionSpec 的 `sign` 是训练输出方向契约，不能重复做电机方向转换。

`ActionCodec` 的 `raw_clip` 是策略输出域处理，**不是安全限位**。OutputGuard 还要根据实时反馈估算电机负担，例如 `tau_est≈kp(q_des−q)+kd(dq_des−dq)+tau_ff`；超过额定域必须限幅/拒收并告警，不能只夹紧 `q_des` 后假设力矩安全。

## D5.6 JointMux 与 OutputGuard

```mermaid
flowchart TB
  P["Primary candidate + static owns_mask"] --> M["JointMux : disjoint masks, epoch check"]
  O["Overlay candidates + approved slots"] --> M
  M --> B["经验证的跨拍整形 / 增益变更"]
  B --> G["OutputGuard: input fresh, lease, NaN, limits, mode, rates"]
  S["SafetyKernel: latch, lease, restrictions"] --> G
  G -->|"NORMAL candidate"| J["JointTargetArray: 200Hz 唯一 HAL 写"]
  G -->|"INVALID"| F["形态相关安全替代"]
  F --> J
  J --> H["HAL: seq/deadline + watchdog + driver guard"]
```

**合成规则：** 只接受当前 Epoch 的 primary，所有 overlay 必须在允许的 slot 中且 `mask` 相互不重叠；未覆盖关节只能使用 Bundle 显式指定的安全/中性所有权（或 disabled），不能沿用旧命令。若要在同一关节上修改姿态与平衡，只允许通过 Primary 接收上肢/姿态**参考输入**并统一求解，不能让 Overlay 覆盖 Primary 已写入值。

### 表 D5-3：Guard 检查项

| 检查 | 输入 | 失败行为 | 证据 |
|---|---|---|---|
| 安全授权 / ESTOP | SafetyLease、硬件状态 | 不允许正常目标，进入已验证保护 | fault + lease reason |
| 反馈新鲜度 | per-source ages/valid bits | 关键反馈 invalid 则保护 | stale_mask |
| 输出身份/时效 | boot/epoch/tick/deadline/manifest hash | 丢弃晚到/旧 Epoch | dropped_reason |
| 数值有限性 | q/dq/tau/kp/kd | NaN/Inf 禁止通过 | nonfinite_index |
| 位置/速度 | RobotDescription 的硬/软包络 | 超限按严重度拒绝/安全限幅，记录原因 | clamp_mask |
| 加速度/jerk/命令步进 | 最近已提交目标与当前目标 | 经批准整形；不可整形则保护 | slew_limit_mask |
| 力矩/电流/温度 | feedforward+PD 估计、HAL 状态 | 降扭/停止/驱动保护 | torque/thermal fault |
| 控制模式及增益 | 每关节模式/`kp,kd,enabled` | 不合法组合拒绝 | mode fault |
| 支撑/形态/切换 | 当前 form + contact + phase | 禁止错误形态目标 | form mismatch |
| HAL 写权限/确认 | seq、deadline、执行反馈 | 序号不前进/确认丢失走 HAL 保护 | hal error |

Guard 的安全替代按 `form × support × fault` 查验收过的表；不存在有效替代时必须上报无法保证稳定并触发 HAL/硬件较低层保护。软件不能通过循环保持旧目标实现无限期“安全保持”。

## D5.7 10 ms 计算时序与 200 Hz 发布

### 图 D5-3：10 ms Worker 时序（预算建议，非 Collie 实测）

```mermaid
sequenceDiagram
 autonumber
 participant RT as RT@200Hz
 participant W as Worker@100Hz
 participant I as Inference
 participant M as RT Mux/Guard
 participant H as HAL
 Note over RT,W: t=0ms snapshot n + ref, deadline=t+8ms
 RT->>W: 采样+IPC <=0.2ms
 W->>W: valid/obs/history <=0.8ms
 W->>I: named tensor infer <=5.0ms
 I-->>W: outputs
 W->>W: codec <=0.5ms, overlay <=0.6ms
 W-->>RT: candidate n <=0.3ms
 Note over W: 其它验证/打包 <=0.2ms；预算总 7.6ms
 RT->>M: 在下个 5ms 发布边界验证 epoch/deadline
 M-->>H: 安全目标（不晚于发布周期）
 Note over RT,H: 若过期，不等待 Worker；有效候选也只在 RT tick 接管
```

### 表 D5-4：计算任务建议 WCET（详见 Part 4 的完整测量与超期策略）

| 阶段 | 单次预算 | 超期策略 |
|---|---:|---|
| 快照接收/格式检查 | 0.2 ms | 当前 tick 无效 |
| 观测+历史+滤波 | 0.8 ms | 本次推理无效 |
| 模型计算/同步 | 5.0 ms | 超截止的输出丢弃 |
| ActionCodec | 0.5 ms | 候选无效 |
| Overlay 计算 | 0.6 ms | 取消 Overlay；若 primary 依赖它则整包失败 |
| 有限性、守卫、发送 | 0.5 ms | 不发布候选 |
| **总计** | **7.6 ms / 10 ms** | 2.4 ms 裕量，需要目标平台测量 |

RT 200 Hz 自身独立完成 5 ms 周期的快照、Mux、整形、Guard 和 HAL 发布；RT 的建议执行预算 ≤2.1 ms，保留 2.9 ms 调度裕量。Worker 截止与 RT 周期边界不完全对齐，**目标到电机的端到端最大时延必须由实际 timestamp 回放/示波器测量**；不能把 7.6 ms 直接当总控制延迟。

**两次发布之间：** 首次 5 ms 可以使用上一个仍处于 manifest 指定 `max_hold_ns` 的有效候选，通过经验证的平滑；下一次发布使用新候选或相同有效候选的插值目标。旧候选一旦超出允许年龄、切换 Epoch 或反馈 invalid，立即失效。策略越复杂不等于能够随意延长 hold 窗；双足 Balance 的 hold 许可通常应更严格，需实测确认。

## D5.8 内存与零拷贝

| 数据 | 分配者/生命周期 | 零拷贝边界 | RT 约束 |
|---|---|---|---|
| HAL 反馈 rings | HAL 启动时预分配 | HAL→RT 只读共享内存 | 不覆盖正在读的槽；seq 校验 |
| Snapshot rings | `mc_rt` 启动时预分配 | RT→Worker 只读块/固定布局 | 有界环，overrun 标失效 |
| Tensor input/output | Worker 加载时预分配 | Worker 进程内模型 I/O 可复用 | 不进入 RT；禁止 step 动态分配 |
| Runner history / filter state | Worker 加载时实例私有 | 不跨进程共享可写对象 | 进入时按 spec 重置 |
| Candidate buffers | Worker/RT 各持有有界 ring | SHM 固定槽位+序号+CRC/length | 不能阻塞等待结果 |
| Guard/Joint command | `mc_rt` 启动时预分配 | RT→HAL 专用 SHM | 无动态分配/锁/磁盘 |
| 黑匣子 rings | `mc_rt` 启动时预分配 | 追加固定记录；日志进程异步复制 | 满时丢旧非关键记录且计数 |

---

# D6. 上下游字段级接口

## D6.1 对外接口收敛与兼容

【建议】**四个稳定 RPC**：`SetBehavior`（包含 primary 和有作用域的 OverlayRequest）、`SetVelocity`（低频/SDK 控制配置入口，主要高频速度仍走 Topic）、`GetState`、`SetSafety`（只有可信本地 Safety/Admin 可以设置**更严格**限制；普通用户只能调用另设的 TriggerStop 入口，不能解除 ESTOP）。**两个流**：`MotionStatus`（50 Hz）、`MotionEvent`（事件）。内部依旧保留三类运动领域对象 `ActionRequest/BodyVelocityRef/OverlayRequest`，及独立高优先级 `SafetyEvent`。此结构解决“三类领域接口”和“四 RPC”看似冲突的问题。

`SetVelocity` RPC 不能被当成高频 50 Hz 控制环的主要通道：导航/跟随/遥控使用已授权 Topic；RPC 用于 SDK 或设置输入源/测试，仍执行相同来源、seq、TTL 和权限校验。现存 T1 `SetMcAction/McLocomotionVelocity` 等 IDL 只在兼容 Adapter 中映射，不能传给 `IRunner`。【事实 I1–I6】T1 具有不同语义的动作/速度/状态接口。

### 表 D6-1：核心接口合同

| 方向 | 接口 | 传输 | 频率/时效 | 关键字段（单位） | 失败语义 |
|---|---|---|---|---|---|
| 任务→MC | `SetBehavior` → `ActionRequest` | RPC | 事件，受理 ≤20 ms，deadline 指定 | `request_id,session_id,source_id,action_id,parameters,deadline_ms,preempt_mode,idempotency_hash` | REJECTED/QUEUED/ACCEPTED；完成由 Event/State 确认 |
| 任务→MC | `SetBehavior` → `OverlayRequest` | RPC | 事件，deadline | `motion_id,slot,owns_mask,interrupt,deadline_ms` | 无主动作稳定/冲突→REJECTED |
| 导航/跟随/遥控→MC | `BodyVelocityRef` | DDS Topic（可经 SetVelocity RPC） | 10–50 Hz；各源 TTL | `source_id,session_id,seq,stamp_robot_ns,ttl_ms,frame_id,vx_mps,vy_mps,wz_radps` | seq/权限/TTL 错拒收；过期受控归零 |
| 平台 Safety→MC | `SafetyEvent / SetSafety` | 可信 IPC/RPC/事件 | 异步，本地 ≤10 ms 目标 | `kind,severity,latched,source,stamp,reason,nonce` | 立即撤销许可或升级；复位需专门流程 |
| MC→HAL | `JointTargetArray` | 单写者共享内存 | 200 Hz；deadline 例 15 ms | `boot_id,action_epoch,seq,stamp,deadline; joint{name,index,mode,q,dq,tau,kp,kd,enabled}` | 过期/非法拒收；HAL 看门狗 |
| HAL→MC | `JointStateArray / IMU` | 共享内存 | 200–1000 Hz；逐源有效性 | `joint{name,q,dq,tau,temp,current,voltage,valid,stamp}; imu{quat,omega,acc,valid,stamp}` | 缺失/过期/倒退/NaN→Snapshot invalid |
| MC→Task/HMI | `MotionStatus` | DDS Topic | 50 Hz，持续心跳 | `seq,epoch,execution_id,current,target,phase,form,stable,switch_ready,fault,ages,release_hash` | 上游状态过期标 UNKNOWN，不推断成功 |
| MC→Task/HDS | `MotionEvent` | DDS + 本地审计 | 事件，带 event_seq | `execution_id,from_phase,to_phase,reason,stamp,trace_id` | 丢消息可通过 GetState 重建 |

【待定】200 Hz 与 15 ms HAL 过期窗口、10–50 Hz 参考频率、反馈最大年龄均须在 D11 的 HIL/总线测试中冻结，不作为现有 Collie 参数。

## D6.2 C++ 领域 IDL 与 ROS 映射

```cpp
struct RequestHeader {
    Uuid request_id, session_id;
    uint32_t source_id;
    uint64_t issued_utc_ns;          // 仅记录/审计
    uint32_t timeout_ms;             // 接收方用本地 monotonic 计算 deadline
    uint64_t payload_digest;
};
enum class PreemptMode : uint8_t { NO_PREEMPT, WHEN_EXIT_READY, SAFE_STOP_REQUEST };
struct ActionRequest {
    RequestHeader header;
    ActionId action_id;
    ParameterMap validated_params;   // 经 schema 校验；不可传任意代码/路径
    PreemptMode preempt_mode;
};
struct BodyVelocityRef {
    Uuid session_id;
    uint32_t source_id;
    uint64_t seq, stamp_robot_ns;
    uint32_t ttl_ms;
    FrameId frame;                    // BASE_LINK；或可验证转换的帧
    float vx_mps, vy_mps, wz_radps;
};
struct MotionStatus {
    Uuid boot_id, execution_id, request_id;
    uint64_t seq, action_epoch, stamp_robot_ns;
    ActionId current_action, target_action;
    SwitchPhase phase;
    Form form;
    bool stable, switch_ready, action_done;
    SafetyState safety_state;
    uint32_t fault_code;
};
```

### 表 D6-2：ROS IDL 的字段对应

| 领域结构 | ROS2 建议接口 | 映射重点 | 兼容 T1 处理 |
|---|---|---|---|
| `ActionRequest` | `collie_mc_interfaces/srv/SetBehavior` | request/session/action/params/preempt/timeout | `SetMcAction` 的 legacy action enum 映射到稳定 `action_id`，不复制数字 |
| `BodyVelocityRef` | `collie_mc_interfaces/msg/BodyVelocityRef` | source/seq/ttl/stamp/frame/速度单位 | T1 `McLocomotionVelocity` 的方向约定逐项校验，**wz 统一 rad/s** |
| `OverlayRequest` | 同 `SetBehavior` 的 `overlay` variant | slot、motion_id、interrupt | legacy 预设动作只有合法 slot 才可转发 |
| `SafetyEvent` | `collie_mc_interfaces/msg/SafetyEvent` | 单调序号、种类、严重度、锁存 | 安全事件不进入普通队列 |
| `JointTargetArray` | HAL 侧固定 SHM；调试可只读 ROS msg | 逐关节 mode、单位、deadline、epoch | T1 `JointCommandArray` 映射命令字段，但不复用写话题 |
| `RobotStateSnapshot` | RT/Worker 内部固定 SHM | sensor stamps+valid+sync quality | T1 `JointStateArray` 逐关节 name 映射 |
| `MotionStatus/Events` | `collie_mc_interfaces/msg/MotionStatus/Event` | current、target、phase、`switch_ready` 独立 | T1 `McCommonState` 仅适配为观察数据 |

**明确传输边界：** ROS2/DDS 的 executor 只在 Gateway/桥接进程处理回调，不允许它直接触发 RT 的模型计算或写 HAL。跨 RT 的结构通过 schema 编译生成固定布局或校验过的 IPC，禁止把 ROS msg 裸指针塞进 Runner。

## D6.3 输入控制与错误码

### 表 D6-3：错误码分段（协议固定为 uint32）

| 段 | 范围 | 例子 | 客户端可采取的动作 |
|---|---|---|---|
| 参数/协议 | 1000–1999 | 1001 `INVALID_ARGUMENT`; 1002 `SCHEMA_MISMATCH`; 1003 `IDEMPOTENCY_CONFLICT` | 修改参数/升级兼容接口 |
| 运行状态 | 2000–2999 | 2001 `INVALID_ACTION_STATE`; 2002 `EDGE_NOT_ALLOWED`; 2003 `GUARD_WAIT` | 订阅阶段/选择合法动作，WAIT 不等于成功 |
| 安全/权限 | 3000–3999 | 3001 `SAFETY_DENIED`; 3002 `E_STOP_LATCHED`; 3003 `SOURCE_UNAUTHORIZED`; 3004 `STALE_FEEDBACK` | 不自动重试运动；排查授权/保护 |
| 资源/时效 | 4000–4999 | 4001 `RESOURCE_BUSY`; 4002 `DEADLINE_EXCEEDED`; 4003 `ASSET_NOT_RELEASED`; 4004 `OUTPUT_STALE` | 可按 retry_after 调整；危险动作不自动重试 |
| 内部/设备 | 5000–5999 | 5001 `INFERENCE_FAILED`; 5002 `HAL_REJECTED`; 5003 `INTERNAL_ERROR` | 记录 trace，转安全与维护 |

**重要：** 正常 `SetBehavior` 返回 `ACCEPTED` 表示请求被接收，不表示已经站稳；`QUEUED` 说明尚未执行；`REJECTED` 没有创建活跃动作。`MotionStatus` 区分受理、过渡、稳定和失败。`GetState(execution_id)` 即使重启后仍能通过有限期的审计记录查询终态，若记录缺失返回 UNKNOWN 而非假完成。

## D6.4 幂等、重试、背压、断流

| 场景 | 默认方案 | 不允许 |
|---|---|---|
| RPC 重试 | `(source,session,request_id)` 相同 payload 返回原 execution_id | 重试引发第二次起立/变形 |
| Source seq | 单个 source 严格递增，重启需新 session/boot ID | 旧包覆盖新包 |
| Deadline | 网络请求用 `timeout_ms` 接收端单调时钟；跨板 stamp 用同步后的 robot time | 直接比较不同机器 monotonic |
| Action 队列 | 每 source 最多 8，总 32；超出拒绝，不阻塞 RT | 无限等待或在 RT 上加锁 |
| 速度队列 | 只保留每 source 最新 seq；过期按 manifest 制动曲线归零 | 积压旧速度逐条执行 |
| 导航/跟随丢流 | 输入源 TTL 默认按速率选择：例如 50 Hz 遥控 100 ms，10 Hz 导航 250 ms（仅初始建议） | 永久保持最后非零参考 |
| 超期安全 | 轮腿停车有最大允许时间；无法完成则升安全态 | 永久以低速继续行走 |
| 安全事件 | 升级可重复，故障原因锁存；复位单独鉴权 | 普通 RPC 降级保护等级 |
| HAL 断流 | 独立看门狗拒绝旧命令 | HAL 自动反复执行最后一条目标 |

## D6.5 来源权限矩阵和会话

| 角色 | SetBehavior primary | Overlay | Velocity Topic | SetSafety | Reset ESTOP |
|---|---|---|---|---|---|
| Task Engine（平台签发授权） | 是，受允许集限制 | 是，受组合矩阵限制 | 资源会话范围内 | 仅请求升级 | 否 |
| 物理遥控（本地授权） | 停止/经授权模式 | 白名单 | 是，独立 ControlLease | 仅请求保护 | 否 |
| 导航/跟随 | 否 | 否 | 是，仅持任务资源租约 | 请求停止 | 否 |
| App/SDK | 经 Task Engine | 经 Task Engine | 经授权桥接 | 仅安全升级入口 | 否 |
| PlatformSafety | 保护性取消 | 撤销 | 限制/禁止 | 是，升级/限制 | 按系统安全流程，不能单方清硬件锁存 |
| 维护/调试 | 仅离线/举升授权模式 | 受限 | 受限 | 独立硬件确认后 | 双因素/物理确认，仍需硬件复位 |
| 未授权网络来源 | 否 | 否 | 否 | 否 | 否 |

来源优先级只比较经过**同一个资源授权的**有效控制来源；平台任务管理器分配控制权，MC VelocityArbiter 在获准来源中处理实时切换。安全事件具有独立抢占层。具体身份凭证/防重放详见 Part 5 D12。

## D6.6 坐标系、单位与控制模式

【建议】`base_link` 采用 FLU：X 向前、Y 向左、Z 向上；`vx/vy` 用 m/s，`wz` 绕 Z 用 rad/s，正向符合右手定则。`odom` 和 `map` 的绝对方向由导航定义，进入 MC 前必须经过具时间戳的 TF 变换；没有可靠变换的非 base_link 速度直接拒绝，不默认当成本体系。IMU 四元数固定写明 `wxyz` 和变换方向，关节角按 RobotDescription 中统一的正方向。温度摄氏度，电流安培，电压伏特；轮速 rad/s 而非车辆线速度 m/s。所有 `kp/kd` 的单位随关节类型变更（转动关节 N·m/rad、N·m·s/rad）。

所有动作输出应有明确 `mode`：`POSITION/VELOCITY/TORQUE/DAMPING/PASSIVE`；HAL 必须报告是否支持和其真实执行含义。对轮式连续旋转关节，不能假装有普通固定角度软限位；它仍需速度、力矩、温度和驱动保护。`enabled=false` 仅代表不输出正常控制，**不等于具有经验证的安全卸力**。

## D6.7 对 Q6/Q8/Q10 的六要素裁决

| 问题 | 决策 | 理由 | 替代方案 | 代价 | 切换条件 | 验证方法 |
|---|---|---|---|---|---|---|
| Q6 接口 | 4 RPC + 2 stream，内部三类领域输入 + 独立 SafetyEvent | 小外部面且保持细粒度语义 | 全部暴露为 ROS topic / 每 Runner RPC | Adapter 维护 | 非 ROS 客户端占主导时新增 gRPC gateway，内部不变 | 幂等、超期、断流、ACL、跨板时钟故障注入 |
| Q8 推理 | CPU ONNX Runtime 首版，命名多输入多输出，隔离 Worker，预热+SHA+限时 | 可复现，便于模型版本管理 | GPU/NPU/进程内同步推理 | CPU 资源/延迟可能不足 | CPU 经实际模型 WCET 不达标且加速后端确定性通过测试 | 模型结构/shape/dtype、冷启动、超时、卡死、版本回滚 |
| Q10 规格 | 逐维 ObsSpec/ActionSpec + Golden，历史为实例私有 | 解决关节顺序、滤波、尺度和历史错位 | 只约定 N 维和 ONNX 文件 | 训练交付负担 | 若改为自描述模型元数据仍必须自动生成同等逐维合同 | 固定输入逐维误差、首帧/切换/缺失/ NaN 回放 |

**Part 3 本部分完成度：100%（D5–D6 设计稿）；待补：实际模型的逐维规格、硬件时统测量、控制环/反馈时效及 HAL 消息的最终 schema。**


---

# Collie 轮足机器人运控服务架构设计 V1.0 — Part 4

> **范围：D7 安全设计；D8 并发与实时性。** 安全等级、物理停止距离、机械载荷、跌倒判据和驱动器安全状态没有 Collie 实测，不在本文伪造。`15 ms HAL 命令看门狗`、`30 ms SafetyLease`、`100/200 Hz`、各 WCET 预算都是【建议】初值，必须在 HIL/实机条件下验证并冻结。对照【事实 E6】T1 的多层防线，不复制其角度、温度或超时阈值。

# D7. 安全目标、失效模型及防线

## D7.1 安全目标与严重危险

安全目标按“避免接触伤害、限制失控运动、保留故障可追踪性、在单一软件故障下避免无限继续输出旧命令”定义。**不能宣称所有故障都可避免跌倒**：动态双足掉电、无姿态反馈或失去支撑时不存在通用安全保持姿态；DAMPING、零力矩、刹车和抱死的风险也取决于物理位置、旁人距离及轮胎/关节构造。

### 表 D7-1：危害清单（至少 8 类）

| H# | 危害/后果 | 触发示例 | 保护目标 | 必须验证的残余风险 |
|---|---|---|---|---|
| H01 | 跌倒/砸人 | 双足失稳、接触错误、地面打滑 | 及时撤销危险运动，限制恢复 | 双足跌落能量不能被软件消除 |
| H02 | 失控移动/撞人 | 速度源断流、源切换竞态 | 有界制动时间/距离 | 下坡/低摩擦可能无法及时停 |
| H03 | 超速/高速冲击 | 原始动作输出超限 | HAL/Guard 逐关节速度、加速度与命令变化率限制 | 物理惯量造成的滞后 |
| H04 | 机械越界/关节损伤 | 错误关节顺序、绝对位置指令 | 机械软限位+驱动限制 | 错标定使软件限位本身错误 |
| H05 | 过流/过温/堵转 | 高增益、碰撞、长时间高扭矩 | 驱动保护+控制律力矩预算 | 电机温度估算偏差、过流瞬态 |
| H06 | 通信断流/实时停顿 | Worker/RT/HAL/总线挂死 | 各层独立截止时间与看门狗 | 总线最后一帧可能被固件保持 |
| H07 | 模型/观测异常 | NaN、张量错位、错误权重 | 加载校验+Golden+运行时有限性与范围 | 错误但数值有限的模型输出 |
| H08 | 非法/重放请求 | 越权 SDK、旧速度包、恶意模型替换 | 鉴权、序号/时间与签名 | 凭证泄露、内部威胁 |
| H09 | 形态切换夹伤 | Q2B/B2Q 有人靠近、支撑不稳 | 进入净空许可+阶段守卫 | 盲区/传感误报、无法停在任意相位 |
| H10 | 意外恢复运动 | 急停后旧 Action 自动恢复 | ESTOP 锁存、人工复位与新 Epoch | 操作者判断错误 |

## D7.2 FMEA 表

FMEA（Failure Mode and Effects Analysis，失效模式与后果分析）在此给出设计版，风险优先数不填写虚构评分。产品、功能安全和本体负责人必须为真实严重度、发生概率和可检测性签发数字及措施有效性。

### 表 D7-2：失效模式、检测、反应、残余风险

| 失效模式 | 第一检测点 | 反应（不能等待推理） | 更低层兜底 | 残余风险/验收证据 |
|---|---|---|---|---|
| Worker 卡在 ONNX | RT 候选 deadline；Worker supervisor | 不采用旧输出，Guard 进入批准的保护 | HAL 命令超时 | 保护姿态受限；注入无限阻塞测试 |
| RT 线程挂死 | HAL `seq/deadline` 看门狗 | HAL 直接拒收/转设备保护 | 驱动器超时/硬件安全链 | HAL 实现缺陷；杀 RT/占核测试 |
| IMU/关节过期或时间倒退 | Snapshot + SafetyKernel | 关键观测 invalid，撤销正常许可 | HAL 反馈看门狗 | 假时间戳仍需传感器自检 |
| Runner 输出 NaN/Inf | Worker/RT 两次有限性检查 | 拒绝整个有影响的候选 | Guard/驱动模式限制 | 有限数错误不一定被发现，Golden 覆盖 |
| 电机过流/过温 | HAL/驱动器 + SafetyKernel | 降额/停机，锁存设备故障 | 驱动器硬限 | 温升有惯性，保护曲线需实测 |
| Q2B 中接触滑失 | 接触/轮速/姿态监测 | phase-specific fallback；无有效回退则保护 | HAL/硬件 | 仍可能倾倒；封闭环境试验 |
| 速度源重放或持续旧非零 | Arbiter source seq/TTL | 丢弃，按速度包络减速 | MotionSafetyKernel 时间检查 | 坡面制动能力不足 |
| 所有权配置重叠 | Registry + JointMux | 禁止加载/提交 | Guard 只接受单一合成目标 | 错误独立 masks 需回放验证 |
| 资产签名不匹配 | Release validator | 资产拒绝激活、保留旧版本 | 只读文件与安全启动 | 可信密钥失窃/供应链破坏 |
| ESTOP 通路被网络阻断 | 硬件安全输入/本地 Safety | 物理急停直接作用硬件 | 驱动器/安全电路 | 电气共因失效需安全分析 |
| SafetyKernel 停机 | RT Lease 到期 | 终止正常输出，进入保护 | HAL 看门狗 | 共同内核/电源故障 |
| 错误关节零点/方向 | 交付映射 Golden、HAL 设备验收 | 加载拒绝或限能停止 | 硬限位/电流保护 | 仅软件验证不足以排除机械错误 |

## D7.3 分层防线与权限

```mermaid
flowchart TB
  T["平台系统模式/任务准入"] --> A["MC PolicyManager + Runner Enter/Exit Guards"]
  A --> R["Runner / Inference 候选"]
  R --> M["JointMux"]
  M --> O["OutputGuard：每拍输出限制"]
  K["MotionSafetyKernel：安全态/短 Lease"] --> O
  O --> H["HAL：序号/新鲜度/关节模式/设备保护"]
  H --> D["驱动器过流、过温和命令保护"]
  E["独立物理急停与安全回路"] --> D
  D --> MOTOR["关节和轮"]
```

### 表 D7-3：各层的权威和不可替代职责

| 层 | 是否依赖 ONNX | 所拥有的权限 | 自己失效时的下一层 |
|---|---|---|---|
| 平台 Safety/SystemMode | 否 | 业务准入、系统 E_STOP 模式、禁止新任务 | MC 自治/硬件链 |
| Runner 自身守卫 | 经典/模型可选 | 只报告能否进入、退出及有效候选 | JointMux/Guard 拒绝 |
| MotionSafetyKernel | **否** | 本地运动安全等级、Lease、故障锁存 | RT 发现失租；HAL 看门狗 |
| OutputGuard (`mc_rt`) | **否** | 唯一正常写 HAL 的命令检查 | HAL 超时独立保护 |
| HAL | **否** | 设备协议校验、超时/模式/驱动安全 | 电机驱动器、硬件急停 |
| 硬件急停 | **否** | 物理断能/安全停止，由电气设计实现 | 机械/电气剩余风险分析 |

**普通 Action 不得选择 `DAMPING`/`ESTOP` 为“特技模式”。** 请求停止可以由上游发起，但保护等级和解除权限必须受平台/本地安全协议约束。

## D7.4 本地安全状态机、锁存与恢复

```mermaid
stateDiagram-v2
 [*] --> SAFE_HOLD: 启动默认
 SAFE_HOLD --> NORMAL: 健康+授权+机械支撑已确认
 NORMAL --> DEGRADED: 可控故障/限速
 DEGRADED --> NORMAL: 回滞+授权+检查
 NORMAL --> SAFE_HOLD: 已验证的受控停车/保持
 DEGRADED --> SAFE_HOLD: 禁止继续移动
 NORMAL --> DAMPING: 姿态失稳或无法安全保持
 DEGRADED --> DAMPING: 失稳/超时
 SAFE_HOLD --> DAMPING: 支撑或反馈失效
 NORMAL --> ESTOP: 硬件/严重事件
 DEGRADED --> ESTOP: 硬件/严重事件
 SAFE_HOLD --> ESTOP: 硬件/严重事件
 DAMPING --> ESTOP: 硬件/严重事件
 ESTOP --> RECOVERY: 硬件复位+人工授权+空场+自检
 DAMPING --> RECOVERY: 人工/安全许可
 SAFE_HOLD --> RECOVERY: 人工/安全许可
 RECOVERY --> SAFE_HOLD: 受控完成
 RECOVERY --> DAMPING: 失败/超时
 RECOVERY --> ESTOP: 严重故障
```

| 迁移 | 进入条件 | 锁存/复位策略 |
|---|---|---|
| NORMAL→DEGRADED | 电量/温度/系统负载轻度异常 | 限速/能力白名单，恢复需要连续健康窗口 |
| 任意正常态→SAFE_HOLD | 安全且**可稳定保持**的减速后姿态 | 危险请求停用，重新准入后才可恢复 |
| 任意→DAMPING | 失稳、关键反馈故障、不满足保持条件 | 故障锁存，恢复需要专门许可 |
| 任意→ESTOP | 物理急停、严重安全触发 | 双重状态：硬件复位及软件锁存；普通 RPC 不得清除 |
| ESTOP/DAMPING→RECOVERY | 传感器有效、环境清空、动作已验证、人工授权 | 新 ExecutionId/Epoch；最多次数和失败目标 |
| RECOVERY→SAFE_HOLD | 物理完成判据+稳定窗口 | 不自动恢复之前任务或非零速度 |

**SafetyLease：** 每份许可绑定 `boot_id, safety_epoch, sequence, issued_mono_ns, expire_mono_ns, permitted_mode_mask`；只有本机 SafetyKernel 有权写（OS 权限保护的专用 SHM），RT 每个 5 ms tick 验证。建议监护频率 100 Hz、Lease 30 ms，若 SafetyKernel 停止续发，RT 最迟在许可到期后的下一个 tick 禁止正常命令；若 RT 自身卡死，HAL 的独立命令看门狗生效。Lease 不承诺 30 ms 以内检测所有故障：故障检测还包含传感器采样、监护周期与判定窗。严重安全中断通过独立事件标志快速撤销，物理急停完全独立。

## D7.5 八种故障逐步走查

### F01：推理挂死

1. Worker 在当前 Epoch 的 ONNX `run()` 中无限阻塞，无法返回候选。
2. RT 在候选 deadline 到时未收到合法 `(epoch,tick)`；**绝不阻塞等待**。
3. RT 对上一次候选只允许在经验证的短 hold 窗内继续整形；超过则 Guard 选择保护目标，并向 SafetyKernel 上报。
4. SafetyKernel 锁存 `INFERENCE_TIMEOUT`，不再授予该类正常运动；Gateway 接收到异步失败事件。
5. 如果 RT 也停止，HAL 在命令看门狗到期后进入驱动级安全状态。
6. 验收：挂死 Worker 不得导致 RT 周期停止、不得无限复发旧命令，必须有触发时刻与输出审计。

### F02：反馈过期/倒退

1. HAL 停止提供新 IMU 或某承重关节反馈，或出现采样时间倒退。
2. Snapshot 记录原始 seq、每源 stamp/age，设置 invalid，**不补零**。
3. Runner 收不到合法的新 StepInput；RT 与 SafetyKernel 独立检查同一源有效性。
4. `OutputGuard` 撤销正常输出，按当前支撑/形态执行经过验证的替代；双足失姿态反馈不承诺 SAFE_HOLD 可行。
5. 状态事件保留 `sensor_id`, `age_ns`, `invalid_reason`；只有重新确认反馈连续性与安全复位后可恢复。
6. 验收：单个关节、IMU、全部反馈分别断流均有不同 fault_mask；无继续正常行走。

### F03：模型输出 NaN/Inf

1. 模型或解码前输出某维 NaN/Inf。
2. Worker 的 tensor validator 拒绝本次输出，不允许 clamp NaN 来伪装为合法值。
3. RT 再次扫描所有活动输出通道；若有非有限值立刻拒绝候选并记录维度索引。
4. Guard 进入安全替代，SafetyKernel 锁存模型故障；该资产版本被标记不可自动再次激活。
5. 验收：每个张量边界、JointMux 和最终 HAL 命令均保证无 NaN/Inf。

### F04：Q2B 切换中急停

1. Q2B 正处于声明不可普通打断的 phase，收到物理急停。
2. 硬件急停直接作用设备安全链，不等待 `can_exit()`、PolicyManager 或 ONNX。
3. 同时 SafetyKernel 锁存 ESTOP、撤销 Lease；RT 停止接收 Q2B 正常候选。
4. 任何晚到的 Q2B 候选均因安全状态/Epoch 被拒收；不能自动执行 B2Q 反向轨迹。
5. 急停解除不恢复 Q2B 或此前速度；新授权下执行环境/支撑检查后才能进入 RECOVERY。
6. 验收：在 Q2B 每个 phase 注入急停，确认物理安全链有效与不自动复动。

### F05：双足动态失稳

1. 姿态、角速度、接触/滑移联合指标超出当前 Balance 认证包络。
2. SafetyKernel 不等待 BalanceRunner 报错，撤销正常输出许可；RT 标记失稳故障。
3. 对当前姿态查询已批准的 `form/support/fault → fallback`：可控时进入受控降能，不可控时交由 HAL/硬件保护。
4. 禁止继续使用上一次 Balance 的正常力矩/位置目标；同时取消 Overlay 和导航速度。
5. 进入 DAMPING/ESTOP 后锁存，自动起身默认禁止。
6. 验收：仿真/HIL 以及封闭环境扰动实验需报告误触发、漏触发、跌落能量与响应时间。

### F06：速度通信断流

1. 导航/遥控 source 不再发新 `seq`，但上一次仍为非零速度。
2. Arbiter 按该来源 TTL 检查 `stamp_robot_ns`（与接收时间及同步质量交叉校验），过期置无效。
3. 输入参考按当前 Action 已验证的制动/减速包络趋于零，不允许继续保留原非零速度。
4. 若反馈表明无法在最大允许停车窗口内稳定，SafetyKernel 升级到保护状态。
5. Task Engine 接收失源事件，不能通过再次发送过期缓存恢复控制。
6. 验收：随机丢包、乱序、网络重放、短抖动、长断流、切换源中断全覆盖。

### F07：越权或重放请求

1. 外部客户端尝试直接设置安全等级为 NORMAL、调用未授权变形，或重放旧速度。
2. Gateway 验证身份、会话权限、来源租约、request_id/seq/nonce/时效；不合法直接拒绝。
3. 禁止将该请求投递到 RT 切换邮箱；不修改 ActionGraph 或 SafetyKernel 锁存。
4. 审计记录来源及拒绝原因，不在日志中保存凭证原文；异常次数达到阈值限流。
5. 如果怀疑安全关键命令通道被入侵，则可升级保护，不以网络异常直接授权新运动。
6. 验收：仿冒 source、非法 ACL、改 payload 重试、过期 seq、未签名资产全部拒绝。

### F08：模型加载失败

1. 新 Action 的模型 SHA 不匹配、tensor shape 错误或运行时预热失败。
2. Registry 标记 `BROKEN/NOT_RELEASED`，Worker 不进入目标 Runner。
3. PolicyManager 终止 PREPARING，若旧 Action 仍在活动 Epoch 且健康，则继续旧合法动作；RT 不提交新 Epoch。
4. 若故障同时影响当前资产，RT 由 Guard 进入保护；禁止“半加载”候选控制。
5. 回滚到经签名的上一个完整 Release，仅在系统安全状态激活。
6. 验收：损坏模型、错版本 ONNX、缺辅助 tensor、模拟 OOM、断电重启均能拒绝且可追溯。

## D7.6 独立性论证与缺口

```mermaid
sequenceDiagram
 autonumber
 participant E as 物理急停
 participant H as HAL / 驱动器
 participant S as mc_safety
 participant RT as mc_rt
 participant W as Worker/ONNX
 participant T as Task/日志
 E->>H: 直接电气安全输入
 H->>H: 驱动器保护（不等MC响应）
 S-->>RT: revoke lease / ESTOP
 RT->>RT: 不再采用任何 Worker 候选
 RT-->>H: 若软件路径有效则发送保护命令
 Note over W,T: 推理挂死或任务/日志崩溃不阻塞以上路径
```

独立性有三个层次：①**逻辑独立**：安全判断和保护函数不调用 `InferenceBackend`、不经 Task Engine、日志仅为旁路；②**调度独立**：Safety/RT/Worker 线程与核资源分开，RT 不持业务锁、无动态分配；③**硬件独立**：在 RT 被杀死、操作系统故障和电源共因故障场景下仍须有 HAL/驱动器/安全电路的已验证保护。前两项是软件方案目标，第三项需要本体/电气团队实际证明；未证明不能宣称功能安全完整。

**功能安全与认证：** 参照 ISO 12100 风险分析、与机器人使用场景相关的安全标准、ISO 13849-1 的 PL 或 IEC 61508 的 SIL 要求应由产品合规负责人做适用性判断及风险分配。本文中的 Guard/Lease 是**工程安全措施**，没有经过第三方认证、诊断覆盖率/失效概率计算、硬件安全完整性证明，**不得直接标为 PL d 或 SIL 2**。最终等级由使用场景、危险分析和验证证据决定。

---

# D8. 并发、实时性与内存

## D8.1 线程与 CPU 资源规划

以**抽象核 H0（HAL）、R0（RT）、S0（Safety）、W0（Worker）、N0（非实时）**说明，待计算平台冻结后映射到物理核；它们不表示 Collie 已有 5 个可专用内核。若核心数量不足，必须重新做共核运行预算/隔离并通过 HIL，不能直接去掉安全调度证明。

### 表 D8-1：进程/线程配置建议

| 进程.线程 | 工作 | 周期/目标 | 优先级建议 | 核/栈建议 | 队列 | 超时/失效处理 |
|---|---|---|---|---|---|---|
| `device_hal.bus_loop` | 执行器命令及反馈 | 设备要求，目标 1 kHz | FIFO 95（示例） | H0 / 128 KiB | 固定 4 槽 | MC 命令 15 ms 超时→设备保护 |
| `mc_rt.control_publish` | SNAP/Arbiter/Switch/Mux/Guard/publish | **5 ms，200 Hz** | FIFO 90 | R0 / 256 KiB | 最新候选 4 槽 | 自监测 WCET，HAL 超时兜底 |
| `mc_safety.monitor` | 独立监控/Lease | **10 ms，100 Hz** | FIFO 88 | S0 / 128 KiB | 重要事件 16 槽 | 不续租→RT 禁止正常输出 |
| `mc_runner_worker.step` | Obs/模型/Codec/Runner | **10 ms，100 Hz** | SCHED_OTHER 或经测试的 DEADLINE | W0 / 512 KiB | snapshot/candidate 各 4 槽 | 超 8 ms 结果作废；超时计数 |
| `mc_runner_worker.loader` | 资源校验/预热 | 事件级 | OTHER | N0 / 512 KiB | 4 个加载请求 | 无法加载→拒新 Action |
| `mc_gateway.rpc` | ROS/DDS/RPC/权限/队列 | 事件 | OTHER | N0 / 512 KiB | 请求 32 槽 | 拒绝/限流 |
| `mc_gateway.status` | 状态/事件/诊断 | 20 ms + 事件 | OTHER | N0 / 256 KiB | 状态 4 / 事件 256 | 丢非关键状态，保留故障序号 |
| `mc_gateway.logger` | 黑匣子与文件 I/O | 异步/降采样 | OTHER | N0 / 512 KiB | 预分配 ring | 磁盘满不阻塞 RT |

`SCHED_FIFO` 数值只为优先级关系示例，部署时需要与 IRQ、HAL 和系统其他实时进程一起审查。优先级高不意味着 CPU 可用；必须核对热节流、IRQ 抢占、内核不可抢占段、cgroup 预算与电源模式。Worker 采用独立核/进程，防止模型引擎阻塞 RT；高优先级 RT 不允许在回调内调用任何可能阻塞的同步 IPC。

## D8.2 RT 路径同步原语规则

| 位置 | 机制 | 允许情况 | 禁止 |
|---|---|---|---|
| HAL→RT Snapshot | 有界单写多读 ring + 序列号/版本一致性检查 | 非阻塞拷贝固定大小结构 | 等待新包、信号量 |
| Worker→RT Candidate | SPSC ring / 最新值邮箱，附完整身份校验 | 无分配、读取验证过的封存块 | 互斥锁、无界队列、指针跨进程 |
| Gateway→RT 切换 | bounded MPSC 控制邮箱，由 RT 单点消费 | 事件拒绝/超时、准备事务不可变 | RPC 回调直接更改活动 Epoch |
| Safety→RT Lease | 单写者只读共享页，序号+过期校验 | 每拍快速读；严重事件独立标志 | RT 等待 Safety 回复 |
| RT→HAL 命令 | 单一写者共享内存 + seq/deadline | 发布最新命令，HAL 拒收旧 seq | ROS callback 直接发同一关节 |
| RT→日志 | 固定环、无阻塞写 | 满时统计丢包 | `malloc/new`、磁盘、格式化大字符串 |
| Worker Runner state | 每实例单线程所有权 | 无跨实例可写状态 | 跨 Runner 共享历史/滤波指针 |

构建期禁止 RT 代码调用：`new/delete/malloc/free`、阻塞 mutex、文件 I/O、DNS、同步 RPC、模型加载、printf、可能分配的异常处理、不可界定时长的 GPU 同步。预分配 `mlockall`/预触页、限制栈深、检查 page fault。`mc_rt` 的所有外部输入通过 fixed-size copy 进入本地只读视图。

## D8.3 WCET 预算与检测

**WCET（最坏执行时间）是控制截止时间证明所需的上界；p99 不等于 WCET。** 下表是要在目标 OS/硬件上验证的**预算要求**，不是已有 WCET 结果。应通过代码路径静态界定 + CPU 压力/IRQ/温度/内存/缓存负载实验获取最坏观测值和安全裕量；极端中断仍须靠 HAL/硬件看门狗处理。

### 表 D8-2：RT 5 ms 主循环预算

| 步骤 | 建议预算 |
|---|---:|
| 获取并冻结 Snapshot（固定长度） | 0.20 ms |
| 校验新鲜度、时基、限速参考 | 0.20 ms |
| 速度来源仲裁/整形 | 0.15 ms |
| 读取候选、Epoch、deadline/CRC | 0.20 ms |
| JointMux 所有权合成 | 0.25 ms |
| 跨拍目标整形/增益转换 | 0.35 ms |
| OutputGuard 逐关节检查 | 0.30 ms |
| HAL 共享内存写发布 | 0.25 ms |
| Tick 统计/状态环记录 | 0.20 ms |
| **合计** | **2.10 ms / 5.00 ms** |
| **调度与抖动保留** | **2.90 ms** |

Worker 10 ms 预算：snapshot/input 0.2、Observation 0.8、Inference 5.0、Codec 0.5、Overlay 0.6、验证/发送 0.5 = **7.6 ms**，保留 2.4 ms。不同 Runner 组合的总预算不能简单套用：两个重型模型同时运行时必须测量总 CPU/GPU 队列，超过预算则拒绝组合或降低能力而不是继续超期运行。

```mermaid
sequenceDiagram
 autonumber
 participant H as HAL 设备环
 participant RT as mc_rt 5ms
 participant W as Worker 10ms
 participant S as Safety 10ms
 H-->>RT: snapshot data (seq,stamp,valid)
 RT->>RT: validate/ref/mux/Guard ≤2.1ms
 RT-->>H: joint command (deadline,seq)
 RT->>W: snapshot+ref at 10ms boundary
 W->>W: obs+inference+codec ≤7.6ms
 W-->>RT: candidate; deadline tick+8ms
 S-->>RT: lease, expiry 30ms
 Note over RT,H: Worker 未完成不能拖慢 RT 5ms；RT 未完成由 HAL 15ms watchdog 保护
```

### 超期判据（建议）

- Worker：晚于其 `deadline_ns` 的结果**一律无效**，不以推理“刚返回”改写有效期。连续一次异常记 warning；连续两次关键推理错过或输出已超 manifest 允许 hold 窗→对应安全保护。具体次数必须按动作的稳定要求测试冻结。
- RT：任何一次 5 ms deadline miss 都记录 `RT_DEADLINE_MISS` 和真实最大时间；若产生不能按时发布的情况，不追赶已过期的旧 tick，遵循 HAL 看门狗/安全接口。不能依赖“超了三次才处理”来保证安全。
- Safety：Lease 不续发到期时 RT 停止正常输出；严重事件在下一 RT tick 检查，不等待一个完整 Lease 周期。
- HAL：若命令源永久无更新，由 HAL 独立看门狗进入保护；**超时阈值和保护模式需固件实测**。

## D8.4 内存与资源故障

### 表 D8-3：预分配容量与 OOM

| 对象 | 初始上界建议 | 分配时机 | 溢出/内存不足 |
|---|---|---|---|
| 关节数组 | `MAX_JOINTS=64`（实际 N 来自 RobotDescription） | 启动 | N>64 拒绝启动该版本 |
| Snapshot ring | 8 槽固定 Snapshot | 启动 | 记录丢帧，不阻塞 RT；关键状态失效保护 |
| Candidate ring | 每 Worker 4 槽，固定 N | 加载 | 只取最新有效，丢过期 |
| 每源速度最新缓存 | 最多 16 source | 启动 | 超过白名单拒绝注册 |
| Runner history | `max_history × tensor_elems`，按 manifest 上界 | 模型加载 | OOM→该 Runner 不开放 |
| Trace 黑匣子 | 64 MiB 默认 ring（仅示例） | 启动 | 满时按保留策略覆盖，故障时冻结窗口 |
| Action 请求队列 | 每来源 8，总 32 | 启动 | `RESOURCE_BUSY` |
| 事件持久化缓冲 | 256 条固定记录 | 启动 | 故障锁存仍不依赖落盘；统计丢失 |

`OOM killer` 杀掉 Worker/Gateway 时不能影响实时控制；杀掉 RT 则 HAL 负责超时保护，不能只靠 OS 进程重启。禁止 RT 在故障时额外分配诊断对象（常见故障放大点）。需对 GPU/NPU 显存/内存独立设配额，禁止推理引擎抢占 HAL/RT 的保底资源。

## D8.5 启动、关闭、故障过载顺序

```mermaid
sequenceDiagram
 autonumber
 participant H as HAL / 驱动
 participant EST as 状态估计/时统
 participant S as SafetyKernel
 participant R as mc_rt
 participant W as Worker
 participant G as Gateway
 participant T as Task / Nav
 H->>H: 先进入设备安全状态，自检/反馈有效
 EST->>EST: 时间/标定/估计质量检查
 S->>H: 读取独立设备健康
 S->>S: 默认 SAFE_HOLD，尚不发正常许可
 R->>H: 建立单写者身份和 IPC，看门狗握手
 W->>W: 资产/Schema/Golden/模型预热
 G->>R: 注册 ActionGraph、只允许已验证 Action
 T->>G: 等待 mc_ready 状态后才允许业务请求
 S-->>R: 首次授权正常 Lease（必要安全条件满足）
 Note over H,T: 关闭反序：先禁业务/速度→完成受控停车→撤许可→停Worker/Gateway→最后HAL安全停机
```

正式启动依赖为 **HAL→时统/估计→Safety/RT→Runner Worker/Registry→Task→Navigation**；HAL 就绪不等于允许运动。关闭时先拒绝新请求并停止速度、完成经验证的停车/安全落位，确认 HAL 已进入自主安全状态，再关闭 MC 与 HAL；**不能先杀 RT 再等待 Runner 优雅退出**。

### 表 D8-4：过载响应

| 过载 | 第一动作 | 持续/升级 | 不允许 |
|---|---|---|---|
| Gateway 请求洪峰 | 令牌桶限流，丢弃无效请求 | 拒绝新 Action | RPC 挤占 RT 核 |
| Worker CPU 过载 | 迟到候选丢弃；停止低优先级 Overlay | Primary 无有效候选→Guard 保护 | 无限排队或直接延长 TTL |
| RT 高抖动 | 记录超期，减少非关键 trace | HAL 超时保护 | 回头补发过时帧 |
| 日志盘满 | 降采样/轮转，冻结故障内存窗 | 诊断告警，不阻塞控制 | 同步 fsync 于 RT |
| 网络拥塞 | 保留最新速度，拒绝旧 seq | 断流减速与保护 | 跟随旧速度永久走 |
| 温度节流 | 限制高负载 Action，禁双推理 | 不能满足截止→安全态 | 靠平均算力保证安全 |
| GPU/NPU reset | Worker 标故障 | 切回已验证 CPU 资产需安全状态重新准入 | 运行中无确认自动换后端 |

## D8.6 ROS/DDS 与实时线程

ROS2/DDS executor 只能在 `mc_gateway` 的普通线程接收网络包、做鉴权、拷贝成已校验固定布局；其回调不调用 `IRunner::step()`、不获取 RT 状态锁、不写 HAL。DDS QoS：速度消息 `KEEP_LAST(1)`、短寿命与明确可靠性选择；Action/Event 采用可靠交付 + 幂等重试，状态 `KEEP_LAST(1)` 并有 50 Hz 心跳。**可靠 DDS 不代替 TTL，DDS liveliness 不代替 HAL 看门狗**。跨板网络断开时本地 Safety/RT/HAL 仍应可完成安全策略。

## D8.7 Q2/Q7 的深化裁决（六要素）

| 问题 | 决策 | 理由 | 替代方案 | 代价 | 切换条件 | 验证方法 |
|---|---|---|---|---|---|---|
| Q2 线程/实时 | HAL、RT、Safety 独立实时资源；Worker 另核且有截止；Gateway 非 RT | 防止推理阻塞/网络回调与电机发布互相影响 | 同进程独核多线程 | IPC/核与功耗成本 | 独立实时 MCU 承担控制+安全后重新设计，但保留同等证明 | 满载、热节流、IRQ、锁竞争、杀进程、HAL 看门狗 |
| Q7 安全 | PlatformSafety 负责策略、MC SafetyKernel 负责运动状态/Lease，OutputGuard 唯一正常出口，HAL/硬件独立 | 防止单点与失效扩散 | 只有 Guard 或只有安全线程 | 多级故障/恢复协议 | 硬件安全控制器承担某一层时可合并软件层，但不得减少有效防线 | 八类故障注入、RT/Worker/Safety 分别故障、急停电气验证 |

**Part 4 本部分完成度：100%（D7–D8 设计稿）；待补：经安全分析批准的保护动作、反馈和驱动超时、核心隔离/WCET 实测、认证适用性与完整故障覆盖率。**


---

# Collie 轮足机器人运控服务架构设计 V1.0 — Part 5

> **范围：D9 配置与策略资产；D10 可观测与运维；D11 测试验收；D12 网络安全。** 与 Part 1–4 一致：模型是不可变的签名资产；Worker 不写关节；RT 200 Hz 唯一正常命令出口；SafetyLease 由独立安全模块发出；HAL 保有独立看门狗。路径、SHA 和规格下例除明确声明外均为**演示数据**，不是 Collie 已批准的实体资产。

# D9. 配置、资产、签名和升级

## D9.1 唯一事实源与四级配置

| 层级 | 权威文件 | 内容 | 谁签发 | 加载者 |
|---|---|---|---|---|
| 本体层 | `robot_description.yaml` + calibration artifact | 关节名称/顺序、传动、零点方向、限位、驱动 ID、形态和传感器外参 | 本体/HAL | RobotModelLoader |
| 系统层 | `velocity_sources.yaml`、`action_graph.yaml`、`safety_limits.yaml`、`deployment.yaml` | 控制源权限与 TTL、合法边、安全包络、实时配置 | 平台+MC+安全 | Gateway/Safety/RT |
| Action 层 | `bundles/<id>.yaml`、`manifests/<id>.yaml` | Action、Runner 类、所有权、周期、进入/退出、资产依赖 | 运控+软件 | ActionRegistry |
| 策略层 | `models/*.onnx` / `motions/*.mref`、`specs/*ObsSpec.csv`、`*ActionSpec.csv`、`golden/*` | 权重、张量、观测和动作逐维配方及校验向量 | 训练/运控联合软件签收 | Worker |

**静态事实只定义一次：** 关节方向/机械限位在 RobotDescription/标定文件，不允许同一个物理事实在每个 Runner 重复硬编码；RunnerManifest 通过 `robot_compatibility` + 关节名字引用它。ObsSpec 中的训练默认位是模型域数据，不等于 HAL 机械零点。输出最终由 HAL 将关节 SI 单位转换成设备表示，方向转换只执行一次。

## D9.2 RobotDescription Schema

以下是配置结构示例，实际校准值与关节数量必须由本体交付。标量单位固定 SI；连续轮不伪造绝对位置硬限位。

```yaml
schema_version: "1.0"
robot_id: collie_proto_example
hardware_revision: "EXAMPLE_REV_A"
calibration_id: "CALIB_EXAMPLE_001"
calibration_sha256: "<64 lowercase hex; generated by build>"
robot_time_source: monotonic_mapped_ptp
frames:
  base_frame: base_link
  imu_frame: imu_link
  world_frame: odom
  base_convention: FLU
joint_order: [fl_hip, fl_thigh, fl_calf, fr_hip, fr_thigh, fr_calf,
              rl_hip, rl_thigh, rl_calf, rr_hip, rr_thigh, rr_calf,
              fl_wheel, fr_wheel, rl_wheel, rr_wheel]
joint_groups:
  legs: [fl_hip, fl_thigh, fl_calf, fr_hip, fr_thigh, fr_calf,
         rl_hip, rl_thigh, rl_calf, rr_hip, rr_thigh, rr_calf]
  wheels: [fl_wheel, fr_wheel, rl_wheel, rr_wheel]
  all_actuated: [fl_hip, fl_thigh, fl_calf, fr_hip, fr_thigh, fr_calf,
                 rl_hip, rl_thigh, rl_calf, rr_hip, rr_thigh, rr_calf,
                 fl_wheel, fr_wheel, rl_wheel, rr_wheel]
joints:
  fl_hip:
    type: revolute
    hal_device_id: "EXAMPLE_FL_HIP"
    direction: 1
    zero_offset_rad: 0.0    # 占位，不可上机
    gear_ratio: 1.0         # 占位，不可上机
    limits: {q_min_rad: -1.0, q_max_rad: 1.0, dq_max_radps: 1.0,
             tau_max_nm: 1.0, kp_max_nm_per_rad: 1.0, kd_max_nms_per_rad: 1.0}
  fl_wheel:
    type: continuous
    hal_device_id: "EXAMPLE_FL_WHEEL"
    direction: 1
    zero_offset_rad: 0.0
    gear_ratio: 1.0
    limits: {dq_max_radps: 1.0, tau_max_nm: 1.0}
# 其余 joint_order 中每一个关节都必须有 joints 条目，否则校验失败。
forms:
  QUADRUPED: {support_group: [legs, wheels], estimator_profile: quad}
  BIPED: {support_group: [wheels], support_mode: DYNAMIC_BALANCE,
          estimator_profile: biped}
```

**注意：** 上面的机械数字纯为 schema 形状说明，不是训练或测试参数；示例并未包含全部 16 个完整关节条目，故**故意不能通过最终 RobotDescription 完整性校验**。真正发布必须有逐关节完整记录、外参/惯量版本和校准签名。`topology_hash` 根据排序后的规范化结构和标定信息计算，作为模型兼容性基准。

### RobotDescription 启动静态约束

1. `joint_order` 无重复；每个 name 都有唯一设备映射/类型/限位记录；没有未知多余驱动。
2. 有效数量不大于 `MAX_JOINTS=64`；超过需独立修改 IPC 版本。
3. 传动比 >0、方向仅 ±1、限位有限且顺序正确；轮的无限旋转与机械受限关节区分。
4. 所有 frame、传感器外参和时间源在运行前标记 ready；非可信估计量不得作为必要控制观测。
5. `RobotDescription`、HAL 标定及训练资产兼容矩阵不一致时拒绝进入正常运动。


### D9.2.1 RobotDescription v1 JSON Schema（核心字段）

下面给出用于自动解析与基本数值类型检查的 Draft 2020-12 Schema。**它不是机械安全认证**；`joint_order` 与 `joints` 的键完全一致、某个 `joint_group` 是否为真实子集、所有轴坐标和惯量矩阵是否合理，必须由 `mcctl validate-robot` 做跨字段检查。

```json
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "$id": "https://schemas.collie.local/mc/robot-description-1.0.json",
  "type": "object", "additionalProperties": false,
  "required": ["schema_version", "robot_id", "hardware_revision", "calibration_id",
               "calibration_sha256", "robot_time_source", "frames", "joint_order",
               "joint_groups", "joints", "forms"],
  "properties": {
    "schema_version": {"const": "1.0"},
    "robot_id": {"type": "string", "minLength": 1},
    "hardware_revision": {"type": "string", "minLength": 1},
    "calibration_id": {"type": "string", "minLength": 1},
    "calibration_sha256": {"$ref": "#/$defs/hash"},
    "robot_time_source": {"enum": ["monotonic_mapped_ptp", "local_monotonic"]},
    "frames": {
      "type": "object", "additionalProperties": false,
      "required": ["base_frame", "imu_frame", "world_frame", "base_convention"],
      "properties": {
        "base_frame": {"type": "string"},
        "imu_frame": {"type": "string"},
        "world_frame": {"type": "string"},
        "base_convention": {"const": "FLU"}
      }
    },
    "joint_order": {"type": "array", "minItems": 1, "maxItems": 64,
                    "uniqueItems": true, "items": {"type": "string", "minLength": 1}},
    "joint_groups": {"type": "object", "minProperties": 1,
                     "additionalProperties": {"type": "array", "minItems": 1,
                       "uniqueItems": true, "items": {"type": "string"}}},
    "joints": {"type": "object", "minProperties": 1,
               "additionalProperties": {"$ref": "#/$defs/joint"}},
    "forms": {"type": "object", "minProperties": 1,
              "additionalProperties": {"$ref": "#/$defs/form"}}
  },
  "$defs": {
    "hash": {"type": "string", "pattern": "^[0-9a-f]{64}$"},
    "joint": {
      "type": "object", "additionalProperties": false,
      "required": ["type", "hal_device_id", "direction", "gear_ratio", "limits"],
      "properties": {
        "type": {"enum": ["revolute", "continuous", "prismatic"]},
        "hal_device_id": {"type": "string", "minLength": 1},
        "direction": {"enum": [-1, 1]},
        "gear_ratio": {"type": "number", "exclusiveMinimum": 0},
        "zero_offset_rad": {"type": "number"},
        "zero_offset_m": {"type": "number"},
        "limits": {"type": "object", "minProperties": 2,
                   "additionalProperties": {"type": "number", "minimum": 0},
                   "properties": {
                     "q_min_rad": {"type": "number"},
                     "q_max_rad": {"type": "number"},
                     "q_min_m": {"type": "number"},
                     "q_max_m": {"type": "number"}
                   }}
      }
    },
    "form": {
      "type": "object", "additionalProperties": false,
      "required": ["support_group", "estimator_profile"],
      "properties": {
        "support_group": {"type": "array", "minItems": 1,
                          "items": {"type": "string"}},
        "support_mode": {"enum": ["DYNAMIC_BALANCE", "STATIC_LOCKED", "MULTIPOINT"]},
        "estimator_profile": {"type": "string", "minLength": 1}
      }
    }
  }
}
```

上述 `limits` 的位置最小/最大允许负数，并由跨字段校验器检查 `q_min<q_max`；速度/力矩/增益上界须非负。内置校验器另需验证：连续轮不得要求绝对 q 限位；PRISMATIC 使用米/牛顿；REVOLUTE 使用弧度/牛顿米；齿轮比与电机方向必须与校准资料一致，不能仅凭合法 JSON 自动批准真实运动。

## D9.3 RunnerManifest 完整数据合同

### 表 D9-1：RunnerManifest 必需字段

| 字段 | 类型 | 说明 | 校验 |
|---|---|---|---|
| `schema_version` | string | manifest 规范版本 | major 必须匹配 |
| `manifest_id/version` | string | 不可变策略版本 | 组合唯一 |
| `action_id/behavior_id` | string | 动作与业务能力 | Registry 必须存在 |
| `runner.class_id` | string | 允许的八类 Runner | Factory 白名单 |
| `runner.abi_version` | string | Worker C ABI | 精确 major 兼容 |
| `runner.period_ms/worker_budget_ms` | integer/number | 计算周期与 deadline | 预算审核/准入 |
| `asset.kind/path/sha256` | enum/string/hash | MODEL/TRAJECTORY/BUILTIN | 文件签名+Hash；内置无外部文件 |
| `tensor_io.inputs/outputs[]` | list | 名称、shape、dtype、语义 | 必须与模型图一致 |
| `obs_spec.path/sha256` | ref | 逐维观测配方 | 必需维度全覆盖 |
| `action_spec.path/sha256` | ref | 输出逐维与 gain/mode | 映射、所有权一致 |
| `owns` | joint/group list | 执行单元控制的关节 | 与 RobotDescription/Bundle 一致 |
| `robot_compatibility` | robot list/hash | 拓扑/标定/ABI 兼容 | 必须命中 |
| `entry/exit/completion` | guard objects | 守卫、稳定窗与超时 | 有限时间/已注册判据 |
| `failure_target` | enum/action | SAFE_HOLD/DAMPING 等 | 必须是经认证的保护出口 |
| `golden` | path/SHA | 固定输入/输出证明 | 资产验收必须存在 |
| `release.status` | enum | DISABLED/CANDIDATE/APPROVED | 非 APPROVED 不开放真实运动 |

### D9.4 JSON Schema：RunnerManifest v1 核心结构

下列 **Draft 2020-12** schema 是评审核心约束的可解析形式。更严格的语义检查（例如 joint name 是否存在、tensor 维度总和、资产 Hash 是否匹配）由 `mcctl validate` 的交叉校验完成；JSON Schema 不代替这些检查。

```json
{
  "$schema": "https://json-schema.org/draft/2020-12/schema",
  "$id": "https://schemas.collie.local/mc/runner-manifest-1.0.json",
  "title": "CollieRunnerManifestV1",
  "type": "object",
  "additionalProperties": false,
  "required": ["schema_version", "manifest_id", "version", "action_id", "behavior_id",
               "robot_compatibility", "runner", "asset", "tensor_io", "obs_spec",
               "action_spec", "owns", "entry", "exit", "completion", "failure_target", "golden", "release"],
  "properties": {
    "schema_version": {"const": "1.0"},
    "manifest_id": {"type": "string", "minLength": 1},
    "version": {"type": "string", "pattern": "^[0-9]+\\.[0-9]+\\.[0-9]+$"},
    "action_id": {"type": "string", "minLength": 1},
    "behavior_id": {"type": "string", "minLength": 1},
    "robot_compatibility": {
      "type": "object", "additionalProperties": false,
      "required": ["robot_ids", "topology_sha256", "calibration_sha256"],
      "properties": {
        "robot_ids": {"type": "array", "minItems": 1, "items": {"type": "string"}},
        "topology_sha256": {"$ref": "#/$defs/hash"},
        "calibration_sha256": {"$ref": "#/$defs/hash"}
      }
    },
    "runner": {
      "type": "object", "additionalProperties": false,
      "required": ["class_id", "abi_version", "period_ms", "worker_budget_ms"],
      "properties": {
        "class_id": {"enum": ["WheelDriveRunner", "RlLocomotionRunner", "TransitionRunner",
          "BalanceRunner", "ClassicalPoseRunner", "RecoveryRunner", "PlaybackRunner", "OverlayRunner"]},
        "abi_version": {"type": "string", "minLength": 1},
        "period_ms": {"type": "integer", "minimum": 1, "maximum": 100},
        "worker_budget_ms": {"type": "number", "exclusiveMinimum": 0, "maximum": 100}
      }
    },
    "asset": {
      "type": "object", "additionalProperties": false,
      "required": ["kind"],
      "properties": {
        "kind": {"enum": ["MODEL", "TRAJECTORY", "BUILTIN"]},
        "path": {"type": "string", "minLength": 1},
        "sha256": {"$ref": "#/$defs/hash"}
      },
      "allOf": [{"if": {"properties": {"kind": {"enum": ["MODEL", "TRAJECTORY"]}}},
                 "then": {"required": ["path", "sha256"]}}]
    },
    "tensor_io": {
      "type": "object", "additionalProperties": false,
      "required": ["inputs", "outputs"],
      "properties": {
        "inputs": {"type": "array", "items": {"$ref": "#/$defs/tensor"}},
        "outputs": {"type": "array", "items": {"$ref": "#/$defs/tensor"}}
      }
    },
    "obs_spec": {"$ref": "#/$defs/file_ref"},
    "action_spec": {"$ref": "#/$defs/file_ref"},
    "owns": {"type": "array", "minItems": 1, "uniqueItems": true, "items": {"type": "string"}},
    "entry": {"$ref": "#/$defs/guard"},
    "exit": {"$ref": "#/$defs/guard"},
    "completion": {"$ref": "#/$defs/guard"},
    "failure_target": {"enum": ["SAFE_HOLD", "DAMPING", "ESTOP", "PHASE_FALLBACK"]},
    "golden": {"$ref": "#/$defs/file_ref"},
    "release": {
      "type": "object", "additionalProperties": false,
      "required": ["status", "release_id"],
      "properties": {
        "status": {"enum": ["DISABLED", "CANDIDATE", "APPROVED"]},
        "release_id": {"type": "string", "minLength": 1}
      }
    }
  },
  "$defs": {
    "hash": {"type": "string", "pattern": "^[0-9a-f]{64}$"},
    "file_ref": {
      "type": "object", "additionalProperties": false,
      "required": ["path", "sha256"],
      "properties": {"path": {"type": "string", "minLength": 1},
                     "sha256": {"$ref": "#/$defs/hash"}}
    },
    "tensor": {
      "type": "object", "additionalProperties": false,
      "required": ["name", "dtype", "shape", "semantic"],
      "properties": {
        "name": {"type": "string", "minLength": 1},
        "dtype": {"enum": ["FLOAT32", "FLOAT16", "INT8", "INT32"]},
        "shape": {"type": "array", "minItems": 1,
                  "items": {"type": "integer", "minimum": 1}},
        "semantic": {"type": "string", "minLength": 1}
      }
    },
    "guard": {
      "type": "object", "additionalProperties": false,
      "required": ["predicates", "timeout_ms"],
      "properties": {
        "predicates": {"type": "array", "items": {"type": "string"}},
        "timeout_ms": {"type": "integer", "minimum": 1},
        "stable_ms": {"type": "integer", "minimum": 0}
      }
    }
  }
}
```

对 `MODEL` 的补充语义校验：`inputs.length>=1 && outputs.length>=1`；对 `BUILTIN` 可为空，且不能带 `path/sha256`；`worker_budget_ms < runner.period_ms` 必须在 `mcctl` 中校验。路径只接受 release 相对路径，不允许 `..`、软连接逃逸或从用户上传的任意目录加载。

## D9.5 一个完整 Action 的 Manifest 与 Spec 片段

选取**内置经典控制的 `quad_stop` 示例**，这样可以演示无 ONNX 时同样使用完整契约；它不代表已经存在安全的 Collie 四轮停车控制器。因没有实际仓库资产，示例 Hash 使用合法结构的**占位值**，最终校验器必须拒绝与磁盘不匹配的文件；不要把它直接标 `APPROVED`。

```yaml
# manifests/quad_stop_v1.yaml，示范结构；hash 为占位，release.status=CANDIDATE
schema_version: "1.0"
manifest_id: quad_stop_builtin_v1
version: "1.0.0"
action_id: quad_stop
behavior_id: quad_stop
robot_compatibility:
  robot_ids: [collie_proto_example]
  topology_sha256: "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"
  calibration_sha256: "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"
runner:
  class_id: ClassicalPoseRunner
  abi_version: "1"
  period_ms: 10
  worker_budget_ms: 7.6
asset:
  kind: BUILTIN
tensor_io:
  inputs: []
  outputs: []
obs_spec:
  path: specs/quad_stop_obsspec.csv
  sha256: "cccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccccc"
action_spec:
  path: specs/quad_stop_actionspec.csv
  sha256: "dddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddddd"
owns: [fl_hip, fl_thigh, fl_calf, fr_hip, fr_thigh, fr_calf,
       rl_hip, rl_thigh, rl_calf, rr_hip, rr_thigh, rr_calf,
       fl_wheel, fr_wheel, rl_wheel, rr_wheel]
entry:
  predicates: [form_quad, feedback_fresh, support_valid]
  timeout_ms: 1000
exit:
  predicates: [all_wheel_speeds_stable, body_velocity_stable, contact_valid]
  timeout_ms: 2000
  stable_ms: 300
completion:
  predicates: [all_wheel_speeds_stable, body_velocity_stable, contact_valid]
  timeout_ms: 2000
  stable_ms: 300
failure_target: DAMPING
golden:
  path: golden/quad_stop_v1.cbor
  sha256: "eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee"
release:
  status: CANDIDATE
  release_id: mc-0.1.0-candidate
```

`quad_stop_obsspec.csv` 片段（`tensor_name` 对内置 Runner 可使用 `builtin_state`，不是 ONNX 端口）：

```csv
tensor_name,index,block,source,unit,frame,offset,scale,clip_min,clip_max,filter_id,history_lag,initial_fill,missing_policy,dtype
builtin_state,0,body_vx,estimator.vx,m/s,base_link,0,1,-2,2,none,0,repeat_first,ERROR,FLOAT32
builtin_state,1,body_wz,imu.omega_z,rad/s,base_link,0,1,-3,3,none,0,repeat_first,ERROR,FLOAT32
builtin_state,2,fl_wheel_dq,joints.fl_wheel.dq,rad/s,joint,0,1,-50,50,lowpass_v1,0,repeat_first,ERROR,FLOAT32
```

`quad_stop_actionspec.csv` 片段（其余关节须逐维填写才能通过完整校验）：

```csv
tensor_name,tensor_index,joint_name,mode,unit,scale,default,raw_clip_min,raw_clip_max,activation,kp,kd,tau_ff,limit_profile,owns,sign
builtin_action,0,fl_wheel,VELOCITY,rad/s,1.0,0.0,-1.0,1.0,true,0.0,0.0,0.0,wheel_stop_limit,true,1
builtin_action,1,fr_wheel,VELOCITY,rad/s,1.0,0.0,-1.0,1.0,true,0.0,0.0,0.0,wheel_stop_limit,true,1
```

**交付完整性规则：** 上述 CSV 故意只列片段，不能作为 16 个 joint 的完整认证资产。真正构建必须要求每个 owned joint 对应一个确定控制模式或显式安全 neutral 生成规则；未覆盖任何一个关节都拒绝上机。阈值、增益、控制模式及制动曲线必须经本体/运控实验签署。

## D9.6 ActionBundle、系统配置与目录

```yaml
# bundles/quad_stop.yaml
schema_version: "1.0"
bundle_id: quad_stop_bundle
primary: {manifest_id: quad_stop_builtin_v1, owns_group: all_actuated}
overlays: []
combination: {strict_disjoint_masks: true, on_conflict: REJECT}
```

```yaml
# velocity_sources.yaml
schema_version: "1.0"
sources:
  - {id: local_rc, priority: 90, ttl_ms: 100, allowed_forms: [QUADRUPED],
     acl_role: LOCAL_TELEOP, require_control_lease: true}
  - {id: navigation, priority: 50, ttl_ms: 250, allowed_forms: [QUADRUPED],
     acl_role: NAVIGATION, require_control_lease: true}
on_expire: CONTROLLED_STOP
```

```yaml
# action_graph.yaml（示例）
schema_version: "1.0"
nodes: [quad_stand, quad_drive, quad_stop, q2b, biped_balance, b2q]
edges:
  - {from: quad_drive, to: quad_stop, guard: [feedback_fresh],
     timeout_ms: 1500, on_timeout: DAMPING}
  - {from: quad_stop, to: q2b,
     guard: [wheels_stopped, support_valid, clearance_token_fresh],
     timeout_ms: 2000, on_timeout: DAMPING}
  - {from: q2b, to: biped_balance,
     guard: [terminal_envelope_valid, rear_support_valid],
     timeout_ms: 2000, on_timeout: DAMPING}
safety_override: always_available_outside_graph
```

```yaml
# safety_limits.yaml（结构示例；物理值严禁直接上机）
schema_version: "1.0"
robot_id: collie_proto_example
normal_reference_limits:
  QUADRUPED: {vx_mps: null, vy_mps: null, wz_radps: null}
feedback_freshness_ms:
  joints: 15
  imu: 15
  contact: 30
safety_lease_ms: 30
hal_command_watchdog_ms: 15
fallback_table:
  QUADRUPED: {feedback_loss: DAMPING, critical_fault: ESTOP}
  BIPED: {feedback_loss: DAMPING, critical_fault: ESTOP}
# null / 占位数值意味着未签发；校验器必须拒绝正常运动激活。
```

**目录规范：**

```text
motion_runtime/
  include/collie_mc/                 # 领域接口、schema 生成代码
  gateway/                            # RPC/PolicyManager/Registry
  worker/                             # Runner/Obs/Inference/Codec
  rt/                                 # Snapshot/Arbiter/Mux/Guard/Publisher
  safety/                             # SafetyKernel/Lease/Fault
  hal_contract/                       # HAL 适配边界，不复制设备驱动
  configs/system/                     # 安全限位/图/速度源/部署
  releases/<release_id>/
    robot/robot_description.yaml
    bundles/*.yaml
    manifests/*.yaml
    specs/*.csv
    assets/models/*.onnx
    assets/motions/*.mref
    golden/*.cbor
    release_manifest.json             # 全部路径的 SHA256 和签名
  tools/mcctl/ tools/mrefc/ tools/replay/
  tests/unit/ tests/golden/ tests/fault/ tests/hil/
```

## D9.7 加载顺序、兼容矩阵与 OTA

```mermaid
flowchart TB
  A["A. 验证 Release 签名和文件 SHA"] --> B["B. RobotDescription/标定/HAL 映射"]
  B --> C["C. SystemConfig: Source/Graph/Safety"]
  C --> D["D. ActionBundle/RunnerManifest JSON Schema"]
  D --> E["E. 跨文件拓扑/mask/tensor/guard 验证"]
  E --> F["F. Worker 预分配/模型预热"]
  F --> G["G. Golden smoke test"]
  G --> H["H. Registry 标记 AVAILABLE / 受控激活"]
  A -.失败.-> X["REJECT RELEASE + KEEP LAST SIGNED"]
  B -.失败.-> X
  E -.失败.-> X
  G -.失败.-> X
```

| 兼容项 | 版本边界 | 不兼容的反应 |
|---|---|---|
| RobotDescription topology SHA | 必须精确命中，除非显式签发兼容族 | Action 禁用 |
| 校准 SHA、机械版本 | 根据模型允许运行的校准兼容集合检查 | 禁止正常使能 |
| Runner ABI | major 精确匹配，minor 可向后兼容但要测试 | 拒绝加载插件 |
| Manifest Schema | major 不一致拒绝；minor 扩展需转换器 | 构建期转换，运行期不猜 |
| Tensor IO / ObsSpec / ActionSpec | 名称、shape、dtype、顺序、公式与 hash 精确检查 | 模型不可用 |
| Inference provider / opset | 预热+Golden+平台兼容列表 | 不开放 |
| Safety limits | 必须同本体和 Release 签名 | 禁止激活 |

OTA 采用 **双槽 A/B 完整 Release**，不能只在机器人上覆盖 ONNX 文件。升级流程：下载到非活动槽→验证包签名/哈希→禁止新运动→受控停止进入已验证安全状态→预加载/回放→原子切换 active release 指针→健康检查→允许运动。任何验证失败回滚到上一个签名包，**回滚不是继续使用旧 Epoch**。灰度按机器人序列/版本授权、遥测故障阈值和回退条件批准；不在运动中热替换模型或安全参数。设备本体标定更新与模型配置更新要作为一个可审计的兼容事务。

## D9.8 Q9 六要素裁决

| 问题 | 决策 | 理由 | 替代方案 | 代价 | 切换条件 | 验证方法 |
|---|---|---|---|---|---|---|
| Q9 配置资产 | 四层只读资产包+签名+SHA+JSON Schema+跨文件校验+双槽回滚 | 防止四处散落参数、供应链篡改和半升级 | 单 YAML 文件或运行中热写 | 工具/版本管理工作量 | 多机型统一资产平台成熟后可合并源格式，但仍需生成等价锁定包 | 错版、缺文件、改 SHA、断电升级、回滚与设备标定不兼容试验 |

---

# D10. 可观测性、黑匣子和回放

## D10.1 统一 Trace 与每拍日志字段

每个 RPC/ActionEvent/Worker candidate/RT JointTarget/安全事件使用同一 `trace_id`，并传播 `request_id, execution_id, action_epoch, tick_id, boot_id, release_id`。日志线程不得参与 RT 时序；RT 写预分配二进制环，单独线程转储。

### 表 D10-1：每拍记录与日志级别

| 记录层 | 必要字段 | 建议采样 | 用途 |
|---|---|---|---|
| `SAMPLE` | 所有实际使用的关节/IMU/接触、每源 timestamp/valid/seq、时基质量 | Worker 每 10 ms；HAL 原始高频故障窗按容量 | 还原同一 Snapshot |
| `REFERENCE` | source/seq/TTL/坐标变换前后速度、限制和失源原因 | 每个 Worker tick + 源变更 | 找到指令起点 |
| `OBS` | 逐维 tensor 名、shape、dtype、数组/历史顺序、规范摘要 | 每次推理（故障环保存完整） | 训练与部署对比 |
| `MODEL` | 模型 SHA/provider/输入输出 tensor、耗时、raw outputs | 每次推理（完整故障环） | 推理回放和超期 |
| `CODEC` | 解码后目标、模式、增益/own_mask | 每次候选 | 后处理一致性 |
| `RT` | Epoch/JointMux 结果、Guard clamp mask/原因、HAL 发出目标/seq/deadline | 每 5 ms | 最终命令审计 |
| `SWITCH` | 每个阶段、物理守卫、fallback、原子接管 tick | 事件 | 切换因果链 |
| `SAFETY` | fault、latch、lease_seq、状态迁移和硬件确认 | 事件+周期摘要 | 安全分析 |
| `SYSTEM` | CPU、内存、温度、时间同步、队列深度、磁盘 | 1 Hz | 系统容量与故障排查 |

### 体积预算

默认设计上限示例：Worker 完整记录 **8 KiB×100 Hz≈0.78 MiB/s**；RT 轻量记录 **256 B×200 Hz≈0.049 MiB/s**；合计约 **0.83 MiB/s、约 3 GiB/h**，不适合无限制常驻落盘。普通持续日志只存 1 Hz/事件/摘要（目标平均低于 5 MiB/min，需实测），**内存黑匣子**保存完整每拍。默认 ring 128 MiB，按上述记录规模可保存约 150 秒；故障冻结 **事前 30 秒+事后 10 秒**，持久化前后片段约 34 MiB（压缩后实际体积取决于数据）。如果某模型的逐维张量超过 8 KiB，必须在资产加载时按真实 `record_bytes_per_tick` 计算需要的 ring 容量；达不到 30+10 秒就拒绝“完整故障回放”能力声明或增加存储。

## D10.2 黑匣子文件格式

```text
blackbox/*.mcbx
  FileHeader {magic,format_version,robot_id,boot_id,release_hash,clock_map}
  SchemaTable {joint names, tensor names/shape/dtype, units, frame, spec SHA}
  Record[] {
    sequence, tick_id, epoch, robot_time_ns, type, payload_len,
    payload_crc32, payload_bytes
  }
  EventIndex {fault_time, event_seq, record_offset}
  Footer {file_sha256, record_count, incomplete_flag}
```

CBOR/FlatBuffers 等可作为编码实现；此处协议需最终选择一种。要求字节序与浮点位级格式固定、每记录 CRC 和文件 SHA、出错后可读取已完整写入的前缀。敏感原始图像、音频、用户身份/人脸信息**不进入 MC 黑匣子**；上游只传匿名来源 ID 和运动参考。下载黑匣子需授权、加密、审计并限制保存期限。

## D10.3 Replay 与 Golden 的关系

```mermaid
flowchart LR
  H["真实/SIL故障黑匣子 .mcbx"] --> N["normalize：time+schema+release hash"]
  N --> S["固定 Snapshot/Reference/Transition 流"]
  S --> O["ObsBuilder（相同版本）"]
  O --> I["InferenceBackend 或捕获 raw 输出"]
  I --> C["ActionCodec"]
  C --> M["JointMux + Guard"]
  M --> V["按字段/逐维 diff 与原因比较"]
  G["Golden Fixture：训练签发固定向量"] --> V
```

回放分三种：①**纯数据重算**：复原 snapshot/ref，重新构造每维观测、推理、解码、Guard；②**锁定 raw 输出重放**：跳过不确定性推理，验证 Codec/Mux/Guard 的确定性；③**端到端时序重放**：重放各种 timestamp、deadline、丢帧/乱序和切换事件。Golden 是训练和软件共同签收的**固定期望向量**；真实现场黑匣子是可复现的**输入证据**，不能互相替代。

## D10.4 指标、告警与运维

| 指标 | 单位/维度 | 告警默认 |
|---|---|---|
| `mc_rt_tick_exec_ns` / `rt_deadline_miss_total` | ns / count | 任一超过 5 ms 记录高优先级故障，HAL 保护独立 |
| `mc_worker_exec_ns` / `inference_timeout_total` | ns / action_id | 晚于候选 8 ms 截止就丢弃，连续超期保护 |
| `feedback_age_ns` / `invalid_sample_total` | ns / sensor | 按 safety_limits 各源阈值 |
| `velocity_source_age_ms` / `source_switch_total` | ms / source | TTL 过期停车 |
| `action_switch_duration_ms` / `switch_fail_total` | ms / edge | 超过图定义阶段期限报警 |
| `guard_clamp_total` / `guard_fault_total` | count / joint/reason | 重复夹紧/严重错误需要降级审查 |
| `lease_expiry_total` / `hal_watchdog_total` | count | 任何出现都作为关键安全事件 |
| `cpu_pct`, `memory_bytes`, `page_fault_total`, `shm_queue_depth` | 资源用量 | 达到预定容量门槛则拒新动作 |
| `release_id`, `model_hash`, `topology_hash` | 版本 | 与部署记录不一致则禁止开放 Action |

Dashboard 至少显示：当前行为/形态/安全态、动作切换阶段、每拍时延直方图、有效速度源与 TTL、模型/配置版本、反馈新鲜度、HAL 看门狗、安全事件、磁盘与黑匣子容量。线上不允许通过 Dashboard 修改未签发的安全阈值。

## D10.5 Q11 六要素裁决

| 问题 | 决策 | 理由 | 替代方案 | 代价 | 切换条件 | 验证方法 |
|---|---|---|---|---|---|---|
| Q11 观测回放 | RT 内存黑匣子完整每拍，普通日志限速；三种离线 Replay | 现场事故必须复现输入→输出因果链 | 全部同步日志或只留摘要 | 128 MiB 默认内存+存储和工具成本 | 模型数据量超过容量时按资产计算扩大 ring，不能隐式丢张量 | 断电/文件损坏/日志盘满/故障 30+10 秒导出与确定性回放 |

---

# D11. 测试、故障注入与签收

## D11.1 测试金字塔与门禁

```mermaid
flowchart TB
  S["实机封闭场地：已开放边/危险分析"]
  H["HIL：真实 HAL/驱动与故障注入"] --> S
  F["故障注入+切换图全部边"] --> H
  R["Golden 回放+时序重放"] --> F
  U["单元/Schema/静态检查"] --> R
```

### 表 D11-1：验收门槛、证据和签收

| 层 | 测试内容 | 初始通过门槛（【建议】） | 证据 | 签收 |
|---|---|---|---|---|
| Unit | Manifest/Graph/Codec/Guard/Ownership 纯函数 | 安全关键分支/异常守卫 **100% 测例覆盖**；CI 通过；解析器 fuzz 不崩溃 | 测试报告/覆盖率/fuzz | 软件+安全 |
| Asset | 资产 SHA、Tensor IO、拓扑、gain、mask | 任何错位/缺文件/错 ABI 必须拒绝加载；**0 个 silent fallback** | validator JSON/report | 软件+运控 |
| Golden | 逐维 Obs/Action/Raw/Decoded 对比 | 相同 CPU+fp32 实现：逐维 abs error ≤1e-5（初值）；量化/异后端按每 tensor 签署 tolerance；Guard/状态精确一致 | 每 Action Golden diff + signed fixture | 训练/运控+软件 |
| ActionGraph | 合法/非法/守卫/回退边 | **100% 已开放边**正负例与超时；任何非法边 0 成功 | 自动生成图覆盖清单 | 软件+运控 |
| Replay | 现场与注入数据、时间倒退/乱序 | 同 Release+同 captured raw 输出，Codec/Mux/Guard bit-exact 或定义明确的确定性差异；阶段事件可重建 | `.mcbx`/diff/版本 | 软件+测试 |
| Fault | 8 类故障场景 + 每阶段急停 | 正常输出绝不越安全状态，旧 Epoch 0 条成功下发；保护响应满足签发的 deadline | 注入日志、HAL seq、波形 | 安全+HAL+测试 |
| Timing | RT 5ms/Worker 10ms + 长时间压力 | RT 2.1 ms 建议功能预算/5 ms 硬截止；压力测试至少 24h **0 次无法解释的发令超期**，HAL 超时保护必须独立有效 | ftrace/perf/oscilloscope/温升 | RT 软件+HAL |
| HIL | 真实驱动通信、断流、急停、上下电 | 无未授权驱动命令；Watchdog/ESTOP 100% 测例触发，恢复不自动复动 | HIL 报告/总线抓包 | HAL+安全+测试 |
| 场景 | 平地移动、受控停车、形态切换（有资产才开放） | 在已批准地形/速度/载荷包络内完成，0 次未解释的失控；所有失败有安全结果 | 场景视频+黑匣子+版本 | 产品+运控+安全 |

`24h 0 超期` 是回归门槛，不等于已证明理论 WCET；要通过静态上界分析、负载覆盖和 HAL 超时证明形成可靠结论。数值 1e-5 是 CPU 浮点初始门槛，不能拿它要求不同量化后端相同精度；逐维误差限需要训练方与部署方联合签发。

## D11.2 测试矩阵与故障注入

### 表 D11-2：模型 × Action × 故障 × 平台

| 轴 | 必须覆盖 | 测试选择规则 |
|---|---|---|
| 模型/控制器 | RL（单/多输入、多输出）、经典、轨迹、Transition、Balance、Overlay | 每个实现类的所有重大 I/O 变体至少一套完整 Golden |
| Action | QuadStand, QuadWheelDrive, QuadStop, Q2B, Balance, B2Q, Recovery, Overlay | **仅 APPROVED 的开放真机**；未批准动作仅 SIL/HIL |
| 切换 | 每条允许边、禁止边、守卫 WAIT/REFUSE、phase fallback | 每个发布版本自动图遍历；组合矩阵每对测试 |
| 故障 | 延迟/挂死、NaN、过期、越界、丢帧、急停、模型加载失败、通信断流、Worker/RT/Safety 进程死亡 | 同一故障在 NORMAL、WAIT_EXIT、TRANSITIONING、STABILIZING 等关键阶段注入 |
| 平台 | x86 影子/SIL、目标 ARM/x86、HAL HIL、实机 | 每个 CPU/runtime/OS 变体单独测时效与数值容忍 |

### 表 D11-3：可自动化的故障注入点

| 注入位置 | 注入方式 | 必须检查 |
|---|---|---|
| Worker | 推理 sleep、死循环、抛异常、杀进程 | RT 仍 200Hz；候选超期丢弃；HAL 安全 |
| Snapshot | 固定/倒退 seq、NaN、缺某关节、IMU 断流 | invalid mask、阻断正常输出 |
| Backend | 改 tensor name/shape/dtype、辅助输出排列 | 加载拒绝或输出校验拒绝 |
| Codec/JointMux | Raw overflow、owned mask 冲突、关节缺项 | Guard 不接受异常；无双写 |
| Velocity | 过期 TTL、seq 乱序、旧 session 重放、失同步 | 当前参考归零/制动、事件正确 |
| PolicyManager | 模拟 WAIT_EXIT 永不 READY、目标首拍失败 | 事务超时，旧有效则继续或进保护 |
| HAL | 命令拒收、总线断线、驱动 fault/温升 | HAL 看门狗/故障锁存 |
| Safety | 撤 Lease、Safety 进程崩溃、硬件急停 | RT 失租保护；硬件链独立 |
| OTA | 包篡改、断电、磁盘满、版本冲突 | 只保留完整已签名 Release，回滚清旧 Epoch |

## D11.3 真机开放边的安全试验

每条 `from→to` 的 ActionGraph 边有单独的**开放记录**，字段：`edge_id, robot_hw_rev, calibration_sha, source/target_asset_sha, test_envelope, max_speed, payload, terrain, guard_values, fallback_coverage, HIL_evidence, real_evidence, safety_signoff`。验证顺序：离线/静态→SIL→HIL→支架/限能→封闭空场小扰动→既定使用场景。Q2B/B2Q 每个 phase 必须有急停/失败处理试验；对不存在安全可逆轨迹的 phase 不能承诺“自动回原形态”。

### 表 D11-4：阶段退出门槛

| 阶段 | 退出条件 | 不通过处理 |
|---|---|---|
| P0 影子 | 无 HAL 写；框架/日志/模型 Golden/Guard 验证完成 | 不开放上机 |
| P1 单动作 | 一种正常 Action 的全链回放、控制源断流、安全输出 | 回退旧控制系统 |
| P2 切换 | 所有开放边/守卫/原子 Epoch/Overlay 组合通过 HIL | 禁止相应 Action 边 |
| P3 安全联锁 | Kill Worker/RT/Safety、硬件急停、HAL 看门狗实测 | 不准量产 |
| P4 形态 | Q2B/B2Q/Balance 的全部物理阶段、接触、回退和风险签发 | 仅四足能力开放 |

## D11.4 CI 和证据制品

每次 PR：`format/lint → compile → schema/static validation → unit/fuzz → Golden → graph-generated test → replay → deterministic IPC tests → report`。每个候选 Release：补充目标平台长稳时效、内存/线程泄漏、HIL fault matrix；每次涉及本体标定、Guard 参数、模型张量、HAL 固件的改变都必须触发相关真实设备回归。

CI 必须产生带 `git SHA, compiler, OS image, robot_description_sha, model_sha, manifest_sha, golden_sha, test suite version` 的不可变验收包，不能只留绿色勾号。签收责任：训练/运控对训练契约与模型行为负责；软件对接口/执行/回放负责；HAL 对设备超时/保护负责；安全对危害和恢复权限负责；产品对使用范围负责。

## D11.5 Q13 六要素裁决

| 问题 | 决策 | 理由 | 替代方案 | 代价 | 切换条件 | 验证方法 |
|---|---|---|---|---|---|---|
| Q13 测试 | Unit+Golden+Graph 全边+Fault+HIL+真实场景分级开放 | 数值、状态机和物理保护都要验 | 只靠仿真与现场手动试跑 | 持续 CI/HIL 资源 | 自动化覆盖与平台稳定后减少人工重复，但保留安全与回归门 | 逐层签收与不可变证据，未过门不得释放对应 Action |

---

# D12. 网络安全与供应链

## D12.1 信任边界与威胁面

```mermaid
flowchart TB
  CLOUD["云/App/不可信客户端"] -->|"TLS/mTLS / Device API Gateway"| TE["Task Engine 授权域"]
  TE -->|"经签发的 Action 请求"| GW["MC Gateway 可信域"]
  NAV["导航/跟随内部服务"] -->|"受权 DDS VelocityRef"| GW
  GW -->|"schema+ACL 后固定 IPC"| RT["mc_rt 受限域"]
  GW -->|"仅签名资产加载"| W["Worker 模型隔离域"]
  W -->|"候选目标+epoch+hash"| RT
  S["MotionSafetyKernel"] -->|"安全许可"| RT
  RT -->|"独占写权限+deadline"| H["HAL 最小权限域"]
  ESTOP["独立物理急停"] --> H
```

默认 **不把任意外部网络、ROS Topic 或模型上传直接暴露给 HAL**。通信分段：App/云→平台 API；内部获准领域请求→MC Gateway；Worker 输出受 `Epoch/hash/deadline/mask` 检查；RT→HAL 使用 OS 访问控制及独占身份；安全进程有自己的最小权限共享段。外部网络安全失效必须不能绕过硬件急停和 HAL 本地保护。

## D12.2 STRIDE 威胁表

STRIDE 六类：伪装（Spoofing）、篡改（Tampering）、抵赖（Repudiation）、信息泄露（Information Disclosure）、拒绝服务（Denial of Service）、权限提升（Elevation of Privilege）。

### 表 D12-1：威胁与可验证措施

| 类别 | 示例攻击 | 缓解措施 | 注入/证据 |
|---|---|---|---|
| S 伪装 | 伪造 `source=local_rc` 抢速度 | 设备/进程身份证明、mTLS、source 与身份绑定、ControlLease | 冒名 source 必须拒绝 |
| T 篡改 | 改 ONNX/安全配置/速度字段 | 签名 Release、SHA256、消息完整性、权限隔离 | 单字节修改触发加载/消息校验失败 |
| R 抵赖 | 操作者否认启动高风险动作 | 签名/关联的请求审计 `request_id,source,actor,reason`；记录防篡改摘要 | 记录可追溯并防普通用户修改 |
| I 泄露 | 日志含用户/地图/令牌 | 只记录匿名 source、权限脱敏、加密存储/传输、保留期限 | 日志脱敏扫描及访问审计 |
| D 拒绝服务 | 高频 RPC/DDS 洪泛导致实时抖动 | 网关限速/资源配额/网络隔离、固定容量队列，RT 独核 | 网络压测期间 RT 时延不越验收门 |
| E 权限提升 | 普通 SDK 调用 `SetSafety(NORMAL)` 或绕过 Gateway 写 HAL | 细粒度 ACL、OS 文件/共享内存权限、硬件隔离 | 非授权调用、直接 SHM 写必须失败 |
| 供应链 | 替换动态库或推理 provider | 固定 SBOM、构建可追溯、只读签名资产、版本固定 | 篡改和不匹配 provider 阻止激活 |
| 重放/乱序 | 重放旧 Action/速度/Lease | session/boot_id/seq/nonce/期限/epoch | 旧包、跨重启包 0 接受 |

## D12.3 身份、消息与升级

- **身份与授权：** MC Gateway 接受平台签发的身份和动作白名单；source 名称不作为凭证；本地维护身份→允许的 Action/速度源/Overlay/最高运动等级映射。安全权限只能升级保护，解除锁存需物理和平台条件共同成立。
- **请求保护：** 不可信链路使用双向认证 TLS（或设备支持的同等安全信道）；请求包含 session、单调 seq、nonce、有效期和 payload digest；对离线高风险请求可以要求设备内可信签名或由网关重新签发。收到的合法网络请求仍须过物理 guard。
- **OTA/模型：** Release 包包含 `manifest.json` 全文件 SHA、签名、签发者、允许的 robot_hw_rev/ABI，使用 A/B 完整包；运行用户没有修改活动资产权限；所有动态 `.so` 与 ONNX provider 均列入 SBOM。回滚版本不能越过安全补丁最低版本，防止降级攻击。
- **调试接口：** 默认量产关闭 JTAG/开发调试服务/原始关节写入口；维修模式需要物理授权、限速/限力、安全隔离和超时退出。不得通过隐藏 ROS topic 打开第二个关节出口。
- **审计与检测：** 记录连续鉴权失败、重复过期 seq、异常请求峰值、签名失败、非预期版本变更；安全关键异常可提升保护状态，但网络断流对正常运行要采用已验证的受控停止，不依赖云端检测。

## D12.4 网络安全与功能安全的接口

网络安全是**危险动作的可能起因**，但加密本身不能证明电机安全。安全模块接收 `SECURITY_INTEGRITY_LOSS`, `UNAUTHORIZED_MOTION`, `REPLAY_DETECTED`, `ASSET_TAMPERED` 等事件；按严重程度禁用正常 Action、新资产和远程控制，必要时撤销 SafetyLease。HAL/硬件的限位、超时和急停必须在 Gateway 或网络全部受攻击、失联时独立生效。恢复需要身份/密钥检查、审计和本体物理状态确认，禁止在线自动解除 ESTOP。

## D12.5 Q12 六要素裁决

| 问题 | 决策 | 理由 | 替代方案 | 代价 | 切换条件 | 验证方法 |
|---|---|---|---|---|---|---|
| Q12 网络安全 | API/Motion/HAL 三道信任边界、ACL + mTLS + seq/nonce + 完整包签名，调试物理授权 | 阻止身份伪装、篡改、重放和越权关节写 | 仅依赖 ROS 域隔离/内网可信 | 设备证书/密钥/运维成本 | 专用安全总线可替代某些软件鉴权，但要证明同等威胁控制 | STRIDE 注入、签名/升级破坏、网络洪泛、权限绕过、回滚攻击 |

**Part 5 本部分完成度：100%（D9–D12 设计稿）；待补：Collie 实际全量 RobotDescription 与模型资产、真实 SHA/签名、Golden 数据、硬件测试报告及安全密钥管理方案。示例中的占位 hash、关节参数和 CSV 片段必须由发布构建替换，不能直接上机。**


---

# Collie 轮足机器人运控服务架构设计 V1.0 — Part 6

> **范围：D13 架构决策记录（ADR）、D14 风险与未决、D15 实施路线、D16 非软件背景评审清单、自评分。** 本文将 Part 1–5 的选择收束为可批准/可否决、可分配责任和验收证据的项目计划。下面工期和人力是【建议】粗估，必须在实际团队、目标 SoC、资产准备情况明确后调整。

# D13. 架构决策记录（ADR）

ADR（Architecture Decision Record）用于固定“为什么作出选择、替代方案是什么、后续什么时候需要重审”，不等于批准高风险实机动作。

### 表 D13-1：16 条 ADR

| 编号 | 背景 | 选项 | 决策 | 后果（收益与代价） | 状态 |
|---|---|---|---|---|---|
| ADR-01 抽象 | Runner 中心与 Behavior 简化版存在冲突 | 仅 Runner；仅 Behavior；组合 | **Behavior→Action→Bundle→Runner** | 对外稳定，内部可替换；新增 Registry/映射 | 【建议】 |
| ADR-02 进程模型 | 模型可能挂死，控制不能停 | 单进程；每 Runner 独立；混合 | **Gateway/Worker/RT/Safety 混合** | 推理隔离但需 IPC/WCET 与核资源 | 【建议，待平台验证】 |
| ADR-03 唯一关节出口 | 主/叠加并发可能双写 | 每执行组直发；最后写覆盖；统一 Mux | **RT JointMux→Guard→HAL** | 只有一个正常控制生产者；增加 RT 验证责任 | 【建议】 |
| ADR-04 安全内核 | 安全不可依赖推理/任务/日志 | 仅 Guard；仅 Lease；多层 | **SafetyKernel+Guard+HAL+硬件独立链** | 抵抗单点故障；需状态和复位协议 | 【建议，待硬件签发】 |
| ADR-05 切换 | Q2B/Balance 必须物理确认 | 直接模型换挡；线性插值；阶段化 | **Graph+守卫+预备候选+Epoch 原子提交** | 物理接管可审计；阶段/回退复杂 | 【建议】 |
| ADR-06 过渡 Runner | 形态转换改变支撑 | 姿态播放器；TransitionRunner | **单独 phase-based TransitionRunner** | 失败退路可定义；需独立资产 | 【建议】 |
| ADR-07 所有权 | 平衡/上肢可能争用关节 | Scope 粗分；覆盖；精确 bitmask | **静态 disjoint mask；冲突拒绝** | 防双写；一些动作需重设计/联合策略 | 【建议】 |
| ADR-08 推理后端 | 参考部署单输入存在限制 | 固定 ONNX；多后端统一 API | **支持命名多输入/多输出；首版 CPU ONNX** | 后端可更换；预热、额外测试 | 【建议，待性能验证】 |
| ADR-09 配置 | 文件散落/版本错位可能危险 | 单 YAML；自由目录；签名 Release | **四级配置+Schema+Hash+签名包** | 资产可追踪；构建校验器工作量 | 【建议】 |
| ADR-10 观测规格 | 仅模型输入长度无法复现 | `obs_nums`；逐维 Spec | **逐维 ObsSpec/ActionSpec** | 可检出坐标/历史错误；训练交付增多 | 【建议】 |
| ADR-11 回放 | 故障现场必须可复现 | 文本日志；全量同步落盘；内存环 | **黑匣子+Golden+三种 Replay** | 证据完整；RAM/磁盘预算增加 | 【建议】 |
| ADR-12 对外 API | 3 类领域输入 vs 4 RPC | 每 Runner RPC；全 Topic；Adapter | **4 RPC+2 流+内部三类输入及 SafetyEvent** | 减少客户端改动；需 Adapter | 【建议】 |
| ADR-13 网络安全 | 任意上游/模型可影响电机 | 仅内网信任；ACL+签名 | **身份/权限/防重放/签名供应链** | 降低越权风险；密钥与部署成本 | 【建议】 |
| ADR-14 迁移 | 旧 deploy 有可复用代码但不能直接换 HAL | 重写全部；在旧节点加 switch；阶段复用 | **独立仓 + 适配旧功能 + 影子双跑** | 风险低、可回滚；首期开发时间增加 | 【建议】 |
| ADR-15 测试 | 单次试跑不能证明真实安全 | 只仿真；只实机；分级验收 | **Unit→Golden→Graph→Fault→HIL→开放边** | 能定位失效；依赖 HIL/自动化基础 | 【建议】 |
| ADR-16 实时频率 | 模型与关节发布频率不同 | 都同步 100Hz；同步 200Hz；解耦 | **Worker 100Hz+RT 200Hz+HAL 设备周期** | RT 不等推理，需 timestamp/hold/插值验证 | 【建议，待实测】 |

**重审规则：** ADR-02/16 遇到计算平台改变、模型 WCET 超预算需要重审；ADR-04 遇到 HAL/硬件安全能力变化需要重审；ADR-06/07 遇到动态双足/上肢结构改变需要重审。其余变更需要兼容迁移与回放测试证明，不能靠修改文档编号直接覆盖历史。

## D13.2 十四项问题的最终裁决总表

下面集中记录 `04_OPEN_QUESTIONS.md` Q1–Q14 的全部**决策 / 理由 / 替代方案 / 代价 / 切换条件 / 验证**，各项的详细接口、图和实现分别见相应 Part。

### 表 D13-2：14 项裁决完整索引

| Q | 决策 | 理由 | 替代方案 | 代价 | 切换条件 | 验证方法 |
|---|---|---|---|---|---|---|
| Q1 抽象 | Behavior→Action→Bundle→Runner | 五类行为同一契约 | 仅 Behavior+Scope | 多一层注册/组合 | 永久没有组合/过渡可裁剪 Bundle | 五类行为 manifest 与组合测试（Part 1–2） |
| Q2 进程 | Gateway/Worker/RT/Safety 混合 | Worker 挂死不阻塞输出 | 单进程；全部多进程 | IPC/核资源 | 实时 MCU 与故障证明满足后可合并 Worker | kill/锁死/占核/WCET/HAL 看门狗（Part 4） |
| Q3 拓扑/双足 | 动态平衡接口先行，硬件描述参数化 | 静态锁止未证实 | 全 ClassicalPose | 需要 Balance 路径 | 机械静态锁止获完整验收 | URDF/接触/扰动/HIL（Part 1/5） |
| Q4 过渡 | 独立 Q2B/B2Q TransitionRunner | 相位/支撑变化要闭环 | 线性插值/倒放 | 资产/回退实验 | 若受约束准静态且全部 phase 验证，可用经典 Transition | 每 phase 守卫、超时、急停、回退（Part 2/4） |
| Q5 所有权 | Primary/Overlay 精确 mask，不共享默认写权 | 消除双写及控制冲突 | Scope 粗分/覆盖 | 组合认证/模型设计 | 共享关节改为统一 WBC 消费参考 | Mask 组合矩阵/退出竞态（Part 2） |
| Q6 接口 | 4 RPC+2 Stream；领域三类输入 + SafetyEvent | 对外稳定而不混淆速度/动作 | 全 Topic/每 Runner RPC | API Adapter | 非 ROS 客户端需要时加协议网关 | TTL/ACL/幂等/背压（Part 3） |
| Q7 安全 | Platform Safety + local Kernel + Guard + HAL/硬件 | 不依赖单点/推理 | 单 Guard/单 Lease | 分层恢复复杂 | 独立硬件安全 MCU 提供等价责任时调整软件 | 八故障/硬件急停/独立性（Part 4） |
| Q8 推理 | 多输入输出统一后端，P0 CPU ONNX | 可校验/可回放 | GPU/NPU/固定单输入 | CPU 可能慢 | CPU 超预算且加速版本通过 WCET | warmup/shape/NaN/hang/rollback（Part 3/5） |
| Q9 配置 | 四层签名包+Schema+SHA+兼容矩阵 | 防半升级/错配 | 零散 YAML | 校验/发布工具 | 多机型规模增大可改集中构建，不减运行校验 | 破坏/错版本/断电 OTA（Part 5） |
| Q10 Obs/Act | 逐维 Spec + Golden + 实例历史 | 复现训练/部署 | 只约定张量维度 | 训练交付增加 | 模型内元数据能生成等效 Spec | 逐维数值/滤波/历史/顺序（Part 3/5） |
| Q11 回放 | 128 MiB 建议 ring + 30s/10s 故障窗 | 异常必须可重建 | 文本摘要/同步全量落盘 | 内存/工具成本 | 高维模型按实际字节预算扩容 | `.mcbx` 故障定位、回放和断电文件测试（Part 5） |
| Q12 网络安全 | 分区 ACL/认证/重放保护/签名资产 | 防恶意输入形成运动危险 | 只信内网 | 证书、密钥、运维 | 专用总线提供等价安全证明 | STRIDE、越权/重放/篡改/洪泛（Part 5） |
| Q13 测试 | Unit→Golden→Graph→Fault→HIL→真机 | 分别验证数据、状态、硬件 | 仅模拟或现场手测 | 自动化/HIL 成本 | 回归全自动成熟后减少人工常规操作 | 证据包、门槛、联签（Part 5） |
| Q14 迁移 | 新仓独立 Runner runtime，旧能力仅适配，影子双跑，安全状态切换写权 | 不继承旧节点双写/模型输入限制 | 直接旧 deploy 上 switch(model)；全部重写 | 初期模块化成本 | 所有旧路径被新框架覆盖、观察/失效达到验收才退旧 | 输入输出同拍对比、HAL writer ACL、A/B 回滚（本 Part） |

---

# D14. 风险、未决与行动

### 表 D14-1：风险与未决问题清单

| ID | 风险 / 未决 | 概率（估） | 影响 | 缓解 / 阻断措施 | 责任方 | 验证方法 | 目标截止 |
|---|---|---|---|---|---|---|---|
| R01 | 最终关节数量、顺序、零点未冻结 | 高 | 极高 | 先冻结 RobotDescription schema，实机出口关闭 | 本体+HAL | joint map、标定、方向/限位逐项检查 | 2026-12-11 |
| R02 | 双足实际是动态平衡还是静态锁止不明确 | 高 | 极高 | 按动态接口设计，不开放双足 | 本体+运控 | 动力学/支撑/扰动/断流实验 | 2026-12-18 |
| R03 | Q2B/B2Q 自研资产不足或不稳定 | 高 | 高 | TransitionRunner 只交接口；边禁用 | 运控训练 | 模型/轨迹+Golden+每相位 HIL | 2027-01-22 |
| R04 | 计算平台无法支撑所提进程和周期 | 中 | 极高 | 预先压测/核与 IRQ 规划；不达标禁开放 | 平台+软件RT | WCET、热/CPU 满载、HAL 超时 | 2026-12-18 |
| R05 | HAL 缺少独立命令看门狗或 Writer ACL | 中 | 极高 | HAL P0 改造、硬件联测 | HAL+安全 | 杀 mc_rt、跨用户直写、断总线 | 2026-12-11 |
| R06 | 硬件急停并非真正独立于 MC | 中 | 极高 | 电气审查，未过则量产阻断 | 电气+安全 | 断网、杀全 MC、实际 E-stop 输入 | 2026-12-18 |
| R07 | 训练/部署观测规格不一致 | 高 | 高 | 强制 ObsSpec/ActionSpec 与逐维 Golden | 运控+软件 | 任意 N 维/历史样本 diff | 2026-12-25 |
| R08 | Overlay 与承重关节争用 | 中 | 高 | Mask 严格不重叠；需要争用时改模型参考 | 运控+本体 | 组合矩阵、WBC 扰动 HIL | 2027-01-08 |
| R09 | 多进程候选/提交有竞争或旧 Epoch 混入 | 中 | 极高 | RT 单写、不可变 prepare、单调 Epoch | 软件架构+RT | 乱序/重启/延迟推理故障注入 | 2027-01-08 |
| R10 | 安全保持/阻尼在特定形态仍可能导致伤害 | 高 | 极高 | 危害分析按 form/support/fault 分别制定保护动作 | 安全+运控+HAL | 动态/静态、倾倒、碰撞封闭试验 | 2027-01-22 |
| R11 | 参考 `roboparty_deploy` 代码不适合多输入或真实模式 | 高 | 中 | Adapter 重写；旧工程只作参考 | 软件+运控 | 审码、Golden、shadow diff | 2026-12-25 |
| R12 | 现场日志体积过大或不可回放 | 中 | 中 | 预分配环、schema、30+10 秒测试 | 平台运维+测试 | 磁盘满/文件截断/故障提取 | 2027-01-08 |
| R13 | 模型/配置升级途中不一致 | 中 | 高 | 签名 A/B 包、原子激活、断电测试 | 平台OTA+安全 | 篡改/回滚/断电/旧版本拒绝 | 2027-01-15 |
| R14 | 上游请求越权、重放或误注入 | 中 | 高 | ACL、身份绑定、seq/nonce/TTL、任务网关 | 平台安全+软件 | STRIDE 注入、网络压测 | 2027-01-15 |
| R15 | 产品地形/载荷范围超过策略验证域 | 高 | 极高 | 首版仅批准无载平地，其他单独风险门 | 产品+运控+测试 | 需求冻结、场景覆盖、超域拒绝 | 2026-12-18 |
| R16 | SIL 成功却无足够真实支撑/接触模型 | 高 | 高 | HIL+低能量实体试验，保留未知风险 | 运控+测试 | 仿真差异分析、现场日志对比 | 2027-02-05 |

**日期是计划建议，不是已确定项目承诺。** `高/中/低` 是初步风险判断，真实概率需要历史数据与危险分析确认。所有影响“极高”的未关闭项必须阻断相关实机能力，不允许凭项目进度强制放行。

## D14.2 决策依赖图

```mermaid
flowchart LR
  T["关节拓扑/标定 R01"] --> M["RobotDescription + HAL 兼容"]
  M --> G["Manifest/Golden/Codec"]
  C["计算平台 R04"] --> RT["RT WCET/线程部署"]
  H["HAL看门狗/硬件急停 R05/R06"] --> S["独立安全路径验证"]
  G --> P1["P1 单 Action"]
  RT --> P1
  S --> P1
  B["双足形态 R02"] --> Q["Q2B/Balance 资产 R03"]
  Q --> P4["P4 变形开放"]
  S --> P4
  P1 --> P2["P2 切换框架"] --> P4
```

---

# D15. 实施路线、人力、迁移与回滚

## D15.1 目标软件仓库与模块边界

【建议】独立仓库：`collie_motion_control`。`roboparty_deploy` 保持独立，旧运行节点**不拥有新系统的正常 HAL 写权限**。只选择性复用模型加载/观测方法或 HAL 适配思想，并在新代码中进行 ABI、类型、超时和安全改造。

```text
collie_motion_control/
  include/collie_mc/         # 领域模型/IDL、错误码、版本号
  proto/                     # IPC、ROS2 msg/srv 生成源
  gateway/                   # API Adapter、PolicyManager、Registry、Graph
  worker/                    # Runner 实现、ObsBuilder、InferenceBackend、Codec
  rt/                        # Snapshot、Arbiter、Epoch Switch、Mux、Guard、Publisher
  safety/                    # MotionSafetyKernel/Lease/安全态
  hal_contract/              # HAL 客户端/共享内存、看门狗握手
  config/schema/             # JSON Schema、校验器
  assets/                    # 签名 release 构建输入，不含私钥
  tools/mcctl/ tools/replay/ tools/mrefc/
  test/unit/ test/golden/ test/fault/ test/hil/
  docs/adr/ docs/interfaces/ docs/safety/
```

**构建产物：** `mc_gateway`, `mc_runner_worker`, `mc_rt`, `mc_safety`, `libcollie_mc_api`, `mcctl`, `mcreplay`, 版本化 schema/IDL、signed release manifest、Golden 报告和 HIL 验收包。平台推理框架若独立服务化，其 SDK 作为 Worker backend 适配，不允许 RT 通过阻塞 RPC 调用共享推理服务。

## D15.2 迁移策略和代码清单

### 表 D15-1：从 `roboparty_deploy` 的候选复用

| 旧模块/能力（【事实 X1–X3】，需源码复审） | 策略 | 新位置 | 必须改造或拒绝的部分 |
|---|---|---|---|
| `PolicyRuntime`、模型加载 | **参考/抽取** | `worker/inference/` | 多输入输出、Tensor name/shape/dtype、超时、预热、签名资产 |
| 配置化观测块/历史 | **复用算法思想** | `worker/observation/` | 逐维 ObsSpec、每实例历史、首帧规则、Golden |
| `RobotInterface::apply_action` | **不直接继承写权限** | `hal_contract/` | 位置/速度/力矩/增益模式完整性、唯一 writer、deadline/seq |
| `/cmd_vel` 接入 | **只复用协议适配** | `gateway/`→`rt/VelocityArbiter` | 来源授权、seq、TTL、frame、速度整形 |
| 旧同步推理+控制循环 | **不复用为 RT 主循环** | Worker + RT 拆开 | 旧代码阻塞推理不能留在唯一出口线程 |
| 状态机/单模型 `switch()` | **不复用做 Action 切换** | `gateway/PolicyManager`+`rt/SwitchCoordinator` | 迁移图、原子 Epoch、进入/退出守卫 |
| 旧设备 writer | **迁移期只能单活** | 旧进程或 `mc_rt` 二选一 | 禁止旧新双写；交接只在安全停机态 |

### P0–P5 路线图

### 表 D15-2：实施阶段、退出条件与风险门

| 阶段 | 建议时段 | 目标与交付物 | 依赖 | 退出条件 | 风险门 |
|---|---|---|---|---|---|
| **P0 骨架/影子** | W1–W3 | `IRunner/IPC`、Schema/Registry、空动作、Dummy HAL、Golden/replay、黑匣子、CI | 接口冻结、目标硬件最小信息 | **0 HAL 正常写**、全链虚拟 tick、关键错误处理与复现通过 | 未有完整 HAL writer ACL 不上机 |
| **P1 单 Action 接管** | W4–W6 | QuadStand/QuadWheelDrive 二选一首个批准 Action；Obs/Codec/Guard、真实 HAL | RobotDescription/标定、硬件安全 | 单动作 Golden、100/200 Hz HIL、断流保护、封闭实机签收 | HAL 看门狗及硬件急停失败即阻断 |
| **P2 切换/叠加** | W7–W9 | ActionGraph、PolicyManager、Session/Epoch、QuadStop、组合矩阵 | P1 稳定与 Graph guards | 所有**已开放**边/非法边/超时/切换回放通过 | 任何双写或旧 Epoch 被接受即阻断 |
| **P3 安全联锁/运维** | W10–W12 | SafetyKernel、Lease、平台安全接口、故障注入、黑匣子、A/B OTA | HAL/Safety/平台接口 | 8 场景故障全走查、RT/Worker/Safety kill test、系统恢复流程 | 未经批准的安全替代不得实机验证 |
| **P4 多形态/高级动作** | W13+，独立门 | Q2B/B2Q/Balance、Recovery、可选 Overlay | 动力学、变形资产、每 phase 退路 | 逐资产/边的 SIL→HIL→封闭真机开放记录 | 无资产/无回退/无净空时保持 DISABLED |
| **P5 量产治理** | P3 与 P4 后 | 现场 OTA、追溯、指标、合规要求、灰度与回滚 | 可靠性数据和安全审核 | Release 矩阵、运维手册、逐版本签发 | PL/SIL 不作未经证实的宣称 |

**W 为有效开发周而非日历周；P4 与 P5 的时间不可因 P0–P3 工期估算直接承诺。** 如有 2026-11-23 开始的资源，W12 大约进入 2027 年 2 月，但对计算平台、本体和资产的依赖比具体日期更重要。

## D15.3 阶段里程碑时序

```mermaid
flowchart LR
  P0["P0 架构/影子\nNo HAL write"] --> P1["P1 单 Action\nHAL 安全签发"]
  P1 --> P2["P2 ActionGraph/Epoch\n边覆盖"]
  P2 --> P3["P3 Safety/OTA\nKill/失效测试"]
  P3 --> P5["P5 Release/量产治理"]
  P2 --> P4["P4 Q2B/B2Q/Balance\n独立开放门"]
  P4 --> P5
  HAL["硬件安全/标定"] --> P1
  ASSET["双足资产/接触稳定实验"] --> P4
```

## D15.4 人力与工期粗估

### 表 D15-3：角色人力（并行投入建议）

| 角色 | 峰值 FTE | P0–P3 约 12 周工作量 | 主要交付 |
|---|---:|---:|---|
| 架构/接口负责人 | 1.0 | 8–12 人周 | 领域对象、ADR、评审、接口冻结 |
| 实时/HAL 工程 | 2.0 | 16–24 人周 | RT/IPC/唯一出口、HAL 看门狗、时延证据 |
| Runner/推理/模型集成 | 2.0 | 16–24 人周 | IRunner、Obs/Codec、模型兼容/Golden |
| 平台/API/OTA | 1.0 | 8–12 人周 | Gateway、ACL、配置和 Release |
| 安全工程（与 HAL 联合） | 1.0 | 8–12 人周 | SafetyKernel、FMEA、故障/复位证据 |
| 测试/HIL 自动化 | 2.0 | 16–24 人周 | Graph/故障注入/HIL/长稳/回放 |
| 运控算法与资产团队 | 1–2.0 | 8–20 人周 | 已批准策略、Obs/ActionSpec、训练 Golden |
| **合计峰值** | **10–11 FTE** | **约 80–128 人周** | 含并行协作，不等于串行历时 |

P0–P3 12 周只能作为**资源充足并且硬件/标定及时交付时的规划尺度**。若仅 4–5 人，一般会显著延长；双足动态平衡、Q2B/B2Q 训练与安全认证不包含在以上稳定软件骨架的固定工期中。

## D15.5 影子双跑与切换判据

**影子双跑只比较计算结果，不能双写 HAL。**

```mermaid
sequenceDiagram
 autonumber
 participant H as HAL 反馈
 participant O as 旧 deploy（唯一当前 writer）
 participant N as 新 MC Worker（shadow）
 participant R as 回放/差异报告
 H-->>O: 关节/IMU反馈
 H-->>N: 相同 timestamp 的反馈只读镜像
 O-->>R: 旧候选/实际 HAL 命令+版本
 N-->>R: 新的 obs/raw/decoded/guard candidate（无 HAL 写）
 R->>R: 对齐 epoch/timestamp/joint map/不同实现差异
 Note over O,N: shadow 新系统没有 HAL 写权限，严禁双主控制
```

### 表 D15-4：双跑指标与判定

| 指标 | 预期比较 | 处理规则 |
|---|---|---|
| Snapshot 对齐 | 同一源 stamp、seq、joint mapping | 不同则不能比较策略误差，先修时统/映射 |
| ObsSpec | 对每维 tensor 数值/历史顺序 | 不满足 Golden tolerance 禁止切写 |
| Raw output | 同模型、同 provider 的输出；不同后端按容忍范围 | 不同模型不得以 raw 相似度作为唯一判断 |
| Decoded target | 每关节模式、q/dq/tau/kp/kd、mask | 越界/模式差异必须解释并签收 |
| Guard 行为 | 同输入下是否接受/限幅/保护 | 安全关键差异禁止开放 |
| 控制时延 | 实际发布 seq、截止、年龄 | RT/Worker 未过 WCET 门不切写 |
| 故障结果 | 旧、新分别响应断流/NaN/kill/ESTOP | 新链路必须满足签发的独立安全要求 |

**切写流程：** 停止业务和速度→机器人进入经验证的安全形态→确认设备层安全/驱动使能规则→停旧 writer 并撤旧进程 HAL 权限→启新 writer 完成写权限握手→新 Release 自检通过→从 SAFE_HOLD 重新准入→先低能量和单 Action 验收。禁止通过运行中同时启旧/新 publisher“快速比较”。

## D15.6 回滚与现场开关

### 表 D15-5：回滚条件和操作

| 触发 | 立即动作 | 恢复/回滚 |
|---|---|---|
| 新 Release 签名/Schema/Golden 失败 | 不允许激活；旧签名包保持 | 修复包后重新运行验证 |
| 首个新 Action 输出异常/时延超标 | Guard/HAL 保护，禁止继续新 Action | 安全状态停机后恢复旧 writer 和旧签名包 |
| Q2B/Balance HIL/实机未过 | 禁用对应 Graph 边与资产 | 四足能力不受影响，不自动回滚全部运行时 |
| 实机未知危险或硬件急停失效 | 停止全部运动试验，隔离设备 | 根因关闭且安全联签后才继续 |
| OTA 激活后崩溃 | HAL 看门狗安全状态；启动器检测新槽失败 | 原子切回上个已签名完整版本，复位 Epoch |
| 网络安全/密钥泄漏 | 撤销远程控制与资产激活权限 | 轮换凭证并审计，必要时安全状态回滚 |

**回滚不是在两个运行进程之间直接抢关节权。** 任何旧/新系统切换都需要 HAL 安全握手、唯一 writer 身份切换与新的 `boot_id/action_epoch`，不得使用旧控制会话的有效速度或历史动作。

## D15.7 Q14 六要素裁决

| 问题 | 决策 | 理由 | 替代方案 | 代价 | 切换条件 | 验证方法 |
|---|---|---|---|---|---|---|
| Q14 迁移 | 新独立 `motion_runtime`；旧部署只作参考与影子基线；安全态切换单一 writer | 参考旧模型/观测代码但规避单输入、不完整模式与直写关节路径 | 直接旧代码加 switch(model)；全部重写 | 新骨架/发布成本与短期双系统维护 | 所有关键旧功能已迁移且新系统通过独立安全/回放/HIL 后可退旧 | 源码边界审计、shadow same-tick diff、HAL writer ACL、A/B 回滚 |

---

# D16. 给非软件背景决策者的 20 项 Checklist

填写规则：只在有具体可复核的测试报告/签名资产/接口检查证据时选择“是”；没有证据时按“否/待证实”处理。**“设计中已写到”不等于验收完成。**

### 表 D16-1：20 个是/否检查问题与不过风险

| # | 是/否问题 | 证据要求 | 如果不过的风险 |
|---|---|---|---|
| 1 | 是否只有一个 MC 模块有正常 HAL 写关节权限？ | 进程 ACL、HAL 订阅者清单、双写注入 | 两套策略争夺电机控制 |
| 2 | 急停是否不依赖 ONNX、任务引擎、日志线程？ | 逐进程 kill 和硬件急停测试 | 关键时刻无法停车 |
| 3 | MC 全部异常时 HAL/驱动器是否能独立保护？ | 杀 RT、断总线、驱动超时波形 | 无限沿用旧命令 |
| 4 | 每个 Action 是否有唯一 Manifest 和签名版本？ | Release 清单、SHA、签名 | 模型与参数来源不可查 |
| 5 | 关节名称/顺序/方向/零点是否三方确认？ | RobotDescription+标定 Golden | 电机反向或姿态错误 |
| 6 | 模型所有输入/输出名、shape 和 dtype 是否加载前检查？ | 错配模型拒绝测试 | 隐性张量错位 |
| 7 | 每个 Action 是否有逐维 ObsSpec/ActionSpec？ | 训练/软件双签的文件 | 同模型实机行为异常 |
| 8 | 每个 Action 是否至少有一份 Golden Fixture？ | CI diff 与版本记录 | 无法证明训练部署一致 |
| 9 | 旧 Epoch 或过期推理结果是否永远不能下发？ | 故意延迟推理/切换竞态 | 切换后旧策略重新抢电机 |
| 10 | `ActionGraph` 的所有开放边与非法边是否都测试过？ | 图覆盖报告 | 未受控的危险切换 |
| 11 | Q2B/B2Q 是否有逐阶段守卫、超时、退路？ | Phase 表+每阶段故障试验 | 变形中断卡死或倒地 |
| 12 | Overlay 是否有明确互斥 mask 和退出规则？ | 所有组合的 mask 检查/HIL | 承重关节发生双写 |
| 13 | 反馈过期/NaN/缺关节是否一定阻断正常目标？ | 逐源故障注入 | 用错误观测继续控制 |
| 14 | 速度 TTL 到期是否受控归零且有最终停车期限？ | 断流制动轨迹/距离 | 网络断开后继续走 |
| 15 | `switch_ready` 是否只在稳定且可退出时为真？ | 各阶段事件/稳定窗口试验 | 任务错误判断变形完成 |
| 16 | 是否有完整每拍黑匣子并可回放故障前后 30/10 秒？ | `.mcbx` 导出/回放差异报告 | 故障无法定位及复现 |
| 17 | RT/Worker 是否有 WCET 预算及超期动作？ | 24h 压力测试、ftrace、Watchdog | 高负载下控制中断 |
| 18 | 越权/重放/伪造速度是否被拒绝？ | STRIDE 注入与 ACL 记录 | 外部攻击控制机器人 |
| 19 | OTA 是否验证整包签名并支持安全回滚？ | 篡改/断电/双槽演练 | 错版资产导致危险输出 |
| 20 | 每条实机 Action 边是否有本体/运控/软件/安全/测试签收？ | 开放边证据包和责任人签字 | 未验证能力被误当量产能力 |

**建议会议使用方法：** 将第 1–3、5、9、11、13、17、20 项定义为**高风险硬门槛**，任何一项答否则暂停对应实机动作；其他项答否列出整改人和截止时间。不能以“软件架构已经评审”代替这些实测记录。

---

# 最终交付自评与主动补全

## 六部分验收矩阵

| 章节 | 核心工件是否存在 | 尚不能视为物理实证的内容 |
|---|---|---|
| D0–D2 | 12 决策、上下文/进程/部署/类图、三状态机、14 问题前 3 项 | Collie 本体/平台未冻结 |
| D3–D4 | IRunner 签名、八接口卡、三时序、切换伪代码、Graph、Bundle、状态字段 | Q2B/B2Q/Balance 各 phase 真实阈值 |
| D5–D6 | 逐拍链、100/200 Hz、数据结构、字段级接口、错误码/ACL | Tensor 实际内容、真实时间同步与 HAL 模式 |
| D7–D8 | 危害/FMEA、八故障走查、独立安全、防护状态、线程/WCET | 安全回退物理证明、WCET 实测 |
| D9–D12 | YAML/JSON Schema、示例、黑匣子、Golden/CI、STRIDE | 发布资产、签名、公钥、现场 HIL 证据 |
| D13–D16 | 16 ADR、16 风险、路线图、20 检查项、评分 | 项目资源和产品安全签署 |

## 自评分（按任务评分 rubric）

| 维度 | 满分 | 自评分 | 评分说明 |
|---|---:|---:|---|
| 完整性 D0–D16 | 15 | 15 | 所有章节有实质设计与表/图/接口 |
| 决策明确 | 15 | 14 | 14 个问题均有默认选项，真实硬件仍待签发 |
| 接口可实施 | 15 | 14 | 字段/单位/时效/失败语义已写，最终 IDL 要生成与验证 |
| 安全 | 15 | 14 | 八故障、FMEA、独立性路径已写；尚不能证明实际硬件安全 |
| 实时/并发 | 10 | 9 | 线程/预算/队列/超期明确；未获得实际 WCET 测量 |
| 可测试 | 10 | 10 | Golden、Graph 覆盖、故障矩阵和验收门槛明确 |
| 可运维 | 5 | 5 | 预算、黑匣子、追踪、Dashboard、回放 |
| 一致性 | 5 | 4 | 统一术语/时间/进程，但仍需最终接口生成校验 |
| 证据使用 | 5 | 5 | T1/Collie 事实严格区分，输入编号可追溯 |
| 可读性 | 5 | 5 | 决策者 5 分钟版、20 项是/否和风险说明 |
| **总计** | **100** | **95** | **对架构设计稿的自评，不代表实机安全验收** |

### 主动补全的三个最大缺口

**缺口 1：把安全“内核 + Lease”和“OutputGuard + HAL”整合为真正独立的失效链。** 原输入方案分别强调安全策略或输出限幅，但单一进程挂死时仍可能丢失控制。本方案定义 Worker/RT/Safety 隔离、许可期限、HAL 超时、硬件急停，并给出逐层故障走查；**仍需电气/驱动器实测证明**。

**缺口 2：明确正常策略接管的原子所有权。** ActionGraph 的合法路径、旧 Runner 的 `can_exit()`、新 Runner 的 `enter()` 原本容易被误当成控制已完成。本方案加入准备候选、预留 Epoch、RT 拍边界提交、旧 Epoch 永久失效和 `switch_ready` 物理稳定判据，避免双写与控制空窗。

**缺口 3：把“模型可以运行”扩展为可签收、可回放、可回滚的资产契约。** 引入逐维 ObsSpec/ActionSpec、模型名/shape/dtype、训练 Golden、Release 签名、完整黑匣子、故障注入和自动 Graph 覆盖，使算法、软件、HAL、测试可以分别签收而不是只看机器人“能走”。

## 最终架构结论

Collie MC 的可交付代码边界是：**一个独立仓库，包含 Gateway/PolicyManager、Runner Worker、实时关节出口、运动安全内核、统一配置与回放工具**。普通新 Action 优先交付配置+资产+Golden，不改 HAL/RT 公共链；但新增 Runner 实现类、新控制模式、新关节拓扑、新安全包络仍需要代码/接口/安全复审，不能保证“任何新策略都无需改代码”。

**可立即启动：** 领域接口、IPC schema、Runner 骨架、单一出口约束、校验器、离线回放和影子模式。

**必须阻断直至验证：** 动态双足、Q2B/B2Q、复杂地形/载荷/特技，以及尚未证实 HAL 独立看门狗与硬件急停的任何量产运动。

**Part 6 本部分完成度：100%（D13–D16 及全套设计稿交付）；待补：项目签名的硬件/策略/安全/时间预算实测证据，并据此形成 V1.0 Approved Baseline。**

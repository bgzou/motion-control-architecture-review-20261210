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

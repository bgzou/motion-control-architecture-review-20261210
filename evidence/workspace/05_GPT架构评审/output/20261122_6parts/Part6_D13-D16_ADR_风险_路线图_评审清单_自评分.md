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

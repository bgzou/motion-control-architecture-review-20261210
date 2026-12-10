# 第2篇 核心模块

# 第10章 InferenceBackend 与 ActionCodec

> **本章位置**：R0w：Worker 内算法计算与解码两段。本章沿用已确认的 Stage 1 C/R/X 结点编号和接口 E/I 编号；产品接口不在此重新定义字段。

> **Reading Example**：上电 `INIT/UNKNOWN` 后，task_engine 经 E01 申请 `quad_stand`；成功受理不等于站稳。随后 Nav/RC 经 E03/E05 申请有效速度输入，而 Q2B/B2Q、Balance 仍未开放。以下只描述已批准的设计合同，不宣称 Collie 硬件通过。

## 10.1 一句话职责

**InferenceBackend 在 Worker 内按已验证的张量合同执行 ONNX/其他已批准算法后端；ActionCodec 按 Manifest 的 ActionSpec 把 raw output 转成机器人规范坐标中的关节候选。**两者不产生第二条 HAL 出口，也不在 RT 5 ms 线程同步运行。

## 10.2 在总图的位置（“你在这里”裁图）

本图只截取第1篇同一张静态或运行面主图的有关主节点，保留 **C0/C1/C2/R0/R1** 代码和原有含义。黄色节点为本章焦点；一个 R0w/R0t 框里的多个逻辑模块不是多个线程。

```mermaid
flowchart LR
 MAN["C2 Action + RunnerManifest"] -.->|instantiates 预加载后生成| WORK
 subgraph RUN["运行面 R0：第1篇运行主图裁图"]
  WORK["R0 Worker + Runner"]
  RT["R0 mc_rt：Snapshot / Arbiter / Switch / Mux / Guard"]
  HAL["R0 HAL/device_hal"]
  RT -->|I10/I11：快照/参考| WORK
  WORK -->|I12/I13：候选/退出| RT
  RT -->|I18：唯一 normal writer| HAL
 end
 classDef focus fill:#fff2c1,stroke:#ba7a12,stroke-width:3px,color:#1b1b1b
 class WORK focus
```

**读图三句**：横向表示相邻定义或运行主体的已批准关系；纵向表示一处主节点内部的逻辑职责。实线表示运行数据或定义面读/查，虚线表示引用、实例化或许可（不是同步调用）；旁路保护不参与普通 Action 切换。失败时本章只拒绝/失效自己的结果，后继 RT/HAL 仍按自身设备安全合同保护。

## 10.3 做什么／不做什么

| 本章逻辑模块 | 负责 | 明确不负责 |
| --- | --- | --- |
| InferenceBackend | 验证命名 tensor、dtype/shape、后端 ABI/provider/opset、输出有限性，并在 15 ms Worker 总预算内执行推理。 | 不决定关节索引、硬件驱动方向或切换 Epoch；未通过 IO 校验不能猜模型输出含义。 |
| ActionCodec | 按 ActionSpec 的 activation→clip→sign→default+scale→mode/gain 规则映射到规范关节目标，输出 I12 的一部分。 | 不在解码层再次乘 RobotDescription 的电机方向，不替代 OutputGuard 的物理限位。 |


## 10.4 内部设计

### 10.4.1 状态与数据所有权

| 逻辑模块 | 本模块拥有的数据、只读引用与生命周期 |
| --- | --- |
| InferenceBackend | 加载时冻结的 model/session/backend 版本、命名 tensor layout、运行耗时与故障计数。 |
| ActionCodec | 逐维 ActionSpec 的只读查表、预分配关节目标与 owns_mask/mode 结果。 |


### 10.4.2 正常运行路径（同一个“站起来”示例）

1. `quad_stand` 的每拍输入由第9章按 I24 ObsSpec 构造；InferenceBackend 读取已批准模型权重和固定 shape，产 raw 张量，不对输出额外做隐式重排。

2. ActionCodec 按 ActionSpec 明确公式将 raw 变为标准关节方向/模式/增益；这还是候选 I12，RT 的 JointMux/Guard/HAL 有各自独立准入。

3. 对于 CLASSICAL/PLAYBACK 形式，Runner 可走同一候选合同但不一定经过 ONNX；不能因为都输出 I12 就假装背后有神经网络。

### 10.4.3 失败路径与隔离边界

1. 模型输出 NaN/Inf、端口名称不一致、推理超时或后台设备 reset，则当拍整个受影响 Candidate 无效；不能只用上一次“看起来正常”数值填充失败的 raw。

2. Codec sign 和 HAL motor direction 是两个不同的变换边界；前者为训练到规范关节，后者为规范关节到电机。二者各一次，重复符号处理可造成反向运动。

3. 未支持的关节 mode、增益非有限、输出索引缺失或 mask 外写入必须失败；OutputGuard 还会复核最终物理限额。

### 10.4.4 线程、周期与内存

| 职责 | 真实位置 | 周期/时效 | 内存及故障隔离 |
| --- | --- | --- | --- |
| InferenceBackend | mc_runner_worker.step | 50 Hz / 20 ms | 模型计算与 Obs/Codec/Runner 合计 15 ms 预算；目标平台 WCET 待测。 |
| ActionCodec | 同一 Worker.step | 同一 Worker tick 中推理返回后 | 固定预分配数组，无动态串行化到 RT。 |
| Loader 验收 | mc_runner_worker.loader | 加载/预热/Golden | 不能在 RT 调后端或读模型文件。 |

**时序证据等级**：Collie 50 Hz Worker/20 ms、15 ms 预算，200 Hz RT/5 ms、ZOH、25 ms 候选与退出决策年龄、100 Hz Safety/30 ms Lease、HAL 独立 watchdog 建议 15 ms，均是【设计/建议】。未提供 Collie 真机 WCET 或独立驱动器 HIL 波形；T1 100 Hz 只能作另外平台的对照。

## 10.5 上游接口（逐模块子表）

**10.5.1 InferenceBackend 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I10](../03_INTERFACES.md#i10) | RobotStateSnapshot | RT SnapshotBuilder → Worker | 只读ring/SHM | 使用既有合同的输入/证据；RT200Hz；Worker50Hz取样。失败：时间/关节/IMU invalid保护。 |
| [I24](../03_INTERFACES.md#i24) | RunnerManifest/ObsSpec/ActionSpec | Release → Registry/Loader | 签名只读资产 | 使用既有合同的输入/证据；启动/发布时。失败：SHA/spec/schema/后端不符拒绝。 |

**10.5.3 ActionCodec 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I24](../03_INTERFACES.md#i24) | RunnerManifest/ObsSpec/ActionSpec | Release → Registry/Loader | 签名只读资产 | 使用既有合同的输入/证据；启动/发布时。失败：SHA/spec/schema/后端不符拒绝。 |
| [I10](../03_INTERFACES.md#i10) | RobotStateSnapshot | RT SnapshotBuilder → Worker | 只读ring/SHM | 使用既有合同的输入/证据；RT200Hz；Worker50Hz取样。失败：时间/关节/IMU invalid保护。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 10.6 下游接口（逐模块子表）

**10.6.1 InferenceBackend 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I12](../03_INTERFACES.md#i12) | Candidate/JointTargetArray | Worker → RT | SPSC ring/SHM | 只给 Worker raw output；由 ActionCodec 和 Worker 形成 I12，本后端无独立 IPC publisher。；50Hz；tick+15ms deadline，hold≤25ms。失败：旧epoch/NaN/mask/过期丢弃。 |

**10.6.3 ActionCodec 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I12](../03_INTERFACES.md#i12) | Candidate/JointTargetArray | Worker → RT | SPSC ring/SHM | 把 raw 解码为标准关节候选，由 WorkerScheduler 包装、发布 I12。；50Hz；tick+15ms deadline，hold≤25ms。失败：旧epoch/NaN/mask/过期丢弃。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 10.7 与 MC 框架的连接

| 框架切面 | 只引用既有 E/I ID | 本章遵守的合同 |
| --- | --- | --- |
| 资产合同 | I24/I26 | 模型名/shape/backend 与 Codec 配方逐维校验。 |
| Worker/RT | I10/I12 | raw→规范目标，RT 仍独立验证。 |
| 设备方向 | I25/I18 | HAL 执行电机坐标方向转换，Codec 不重复。 |

**接口事实源**：第3篇 `03_INTERFACES.md` 对所有 ID 的生产者、消费者、数据字段、单位、超时、拒绝和权威源作一次定义。模块表只给参与责任；不在模块章新增 RPC、消息或字段。不允许以“同章”“同进程”为理由绕过已经分配好的边界。

## 10.8 关键不变量、失败模式与审核阻断

| 不可破坏的不变量 | 典型故障注入 | 必须发生的结果 |
| --- | --- | --- |
| 后端 raw 与 Codec 语义分离 | 把 raw[3] 按电机 3 号直接发令 | 未通过 ActionSpec/JointMux 的目标必须拒绝。 |
| 变换次数严格一次 | Codec 用 motor direction 再变号 | 方向测试报错；由 HAL 设备边界转换。 |
| 全部张量端口闭合 | 忽略第二输出 tensor 或隐式转换 dtype | 加载前拒绝。 |
| Worker 预算独立于 RT | 模型耗时 18ms 仍标 15ms 内完成 | 丢候选并记录超期，RT 不等模型。 |

**P0 上机阻断仍有效**：当前 V1.3 的 `can_exit` 在 `step()` 前封存 `READY`，然后模型可能挂死、NaN 或推进到不可中断 phase；RT 仍可能使用 25 ms 内的旧判断提交新 Epoch。本章没有修改该代码或协议，故不能把“已设计保护”说成“切换已安全”。涉及转态/动态平衡/实机运行的批准必须先关闭 P0，并在真实设备上分别验证 HAL/Safety 保护。

## 10.9 配置、资产、测试与证据

| 测试切面 | 输入/注入 | 通过条件或不能声称 |
| --- | --- | --- |
| Tensor IO/Golden | 命名多输入多输出、dtype/shape/mismatch | 逐维 raw 与 golden 符合签发 tolerance。 |
| Codec 数值 | 正负 sign、scale/default、torque feedforward、clip | 每维生成与 ActionSpec 预期一致。 |
| 非法输出 | NaN/Inf、index 越界、unsupported mode | 无有效候选，Guard 不收到非法 normal。 |
| 时效/后端 reset | GPU/NPU sync/hang、CPU 热节流 | 15/20ms 预算失败可检测；不阻塞 RT。 |

**验收级别**：Schema、CI、Golden 和 SIL 只能证明软件合同；驱动器独立 watchdog、实时截止、真实摩擦/支撑、急停停止方式需设备 HIL/实际签发证据。资产示例中任何非 Collie 16 关节夹具均不可用于真实关节发令。

## 10.10 常见误解：回到 Running Example

1. “ONNX 输出就是 HAL 的关节命令。”——raw 必须经 ActionSpec 解码、RT 合成/Guard 和 HAL 检查。

2. “符号位在很多地方都反一下没关系。”——Codec sign 与 HAL direction 处于不同坐标边界，只能各做一次。

3. “有 200 Hz RT 就有 200 Hz 模型推理。”——模型仍按 Worker 50 Hz 一次/20 ms。

4. “Golden 通过就说明姿态稳定。”——它只检查计算/配置一致性，不能证明真实动力学。

**本章收口**：读者应能在 `quad_stand` 请求中指出本章实际位置、上游及下游 E/I ID、失败导致哪个“正常运动不准入”结果，并能说明为何这仍不构成实机批准。

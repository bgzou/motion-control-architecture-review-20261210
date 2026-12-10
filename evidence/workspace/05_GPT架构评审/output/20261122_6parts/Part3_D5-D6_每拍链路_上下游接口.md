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

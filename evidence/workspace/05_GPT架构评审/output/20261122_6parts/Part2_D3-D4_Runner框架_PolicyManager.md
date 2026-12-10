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

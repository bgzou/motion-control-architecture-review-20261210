# Collie 运控服务软件架构 V1.1 定点修订（Part A–E）

> **文档类型**：V1.0 → V1.1 的**替换稿/增量变更单**，不是 D0–D16 全文重写。日期：2026-11-22。基线：`Collie_MC_Part1_D0-D2.md` 至 `Collie_MC_Part6_D13-D16.md`。原始任务书：`bgzou/motion-runner-arch-review-20261122/01_PROMPT_FOR_GPT.md`（已核对）。
>
> **证据分层**：【事实】指 V1.0/T1 证据或原接口可核实的内容；【建议】指 V1.1 软件设计与初始参数；【假设】指依赖未冻结的 Collie 条件；【待定】指需要责任方签收的产品/硬件参数；【未验证】指没有完成实机或独立设备测试。文中“通过”若无额外说明，特指本次交付的 **SIL 合同检查**，不代表真实硬件安全。
>
> **配套规范**：`SCHEMA_CANON.md` 是字段和样例权威；`HAL_CONTRACT.md` 是新增 **D6.8** 关节设备合同；`proto/collie_mc_v11.proto` + `schemas/*.schema.json` + `examples/` 是可机器校验的接口包；`tests/` 是可直接执行的 SIL 验收。V1.1 全部替换需**作为一个变更集提交**，不允许只更新一处局部文件。

# Part A：变更总览

| 问题 ID | V1.0 位置 | V1.1 明确决策 | 影响章节 | 兼容性影响 | 验收方法 |
|---|---|---|---|---|---|
| **P0-1** | D3.1/D3.2/D3.5、D4.5、D2.3、D5.2 | 选 **B：Worker 预计算并封存 ExitDecision，RT 只读，不 RPC 等待**；旧决策过期即 WAIT、REFUSE 锁存 | D2/D3/D4/D5/D8/D11 | `ExitDecision` IPC 字段/版本变更；旧退出消息失效 | 50 ms Worker 挂死注入；序号/时效/拒绝锁存 SIL + 5 ms RT 负载实测 |
| **P0-2** | D2.4、D7.4、D7.5 F02/F05、D8.5 | 增加 **INIT/UNKNOWN**；未知支撑默认 HAL_SAFE/disabled，绝不 SAFE_HOLD | D1/D2/D4/D7/D8/D11 | 新 SafetyState 编码和启动门控，旧状态客户端需升级 | 冷启动/急停复位/断反馈注入；未知形态无位置保持 |
| **P0-3** | D1.2/D1.4、D5.6、D6.1/D6.2、D7.3、D8.1/D8.5 | 增补 **D6.8《HAL_CONTRACT》**：唯一 writer token、Epoch 两阶段准备、拒收 ack、设备独立 watchdog | D1/D5/D6/D7/D8/D11/D12 | HAL IPC/驱动契约为破坏性接口变更；不能仅加字段 | 六个必测故障注入 + CRC/模式/撤权 SIL；设备 HIL 单独门禁 |
| **P0-4** | D4.2/D4.6、D5.5、D6.1/D6.2、D8.4、D9.3–D9.6、D10.1 | `SCHEMA_CANON` 固定唯一字段、Graph 根 `nodes`、外部 `timeout_ms`/内部 `deadline_ns`、128 MiB ring、双层资产状态 | D2–D6/D8–D11/D13 | 配置 1.0→1.1 迁移；proto 生成重新编译 | JSON Schema + 16 关节 CSV + 旧字段扫描 + 40 s 容量计算 |
| **P1-1** | D3.3/D3.4、D4.1、D9.3 | `ExecutionKind × BehaviorRole` 双维唯一工厂映射 | D3/D4/D9/D11 | Manifest 必填新字段，旧工厂名保留但不再猜测 | `(kind,role,class_id,backend)` 组合表校验、冲突用例 |
| **P1-2** | D8.1、D7.4 | Safety **独立核 S0 + FIFO92**；共核只允许 Safety≥RT 且实测通过 | D7/D8/D11 | 部署 CPU 隔离/IRQ 亲和性变化 | 续租最大间隔、抖动、失租次数、误停车率及满载热测 |
| **P1-3** | D5.6、D3.4、D8.3、D9.3 | 增加 `ModeTransition`；跨 POSITION/VELOCITY/TORQUE 必须经过获批 ramp/握手，未批准默认拒绝 | D3/D5/D6/D7/D9/D11 | 新模式能力表与相位计划必填，旧资产不能直接上线 | q/dq/τ/kp/kd 逐拍变化包络，HAL 拒收回退注入 |
| **P1-4** | D5.3/D5.5、D9.5 | 补全 transform/history/missing_policy，`sign` 唯一在 Codec 处理；交付完整 16 关节演示 CSV | D5/D9/D11 | Obs/Action CSV schema 1.1，旧缺列配置校验失败 | 16/16 连续索引、张量形状、方向、历史 Golden/校验脚本 |
| **P1-5** | D2.1、D4.4、D6.5、D7.5 | 明确 `ControlLease` 的 7 状态、TTL/seq/持有人/抢占，独立于 Session/SafetyLease | D2/D4/D6/D7/D10/D11/D12 | Velocity/Action 请求增加 `control_lease_id`，status 增租约状态 | 竞争、续租失败、失联、撤权四类状态/输出测试 |

**边界一句话**：V1.1 保留 V1.0 的 **Behavior→Action→Bundle→Runner、Gateway/Worker/RT/Safety/HAL 进程划分、单一关节出口、Epoch 原子切换、SafetyLease、Manifest/ObsSpec/ActionSpec**，只补齐九处会影响编码正确性的合同和验收，不改变既定架构方向。

## A.1 修订落点（跨文档替换索引）

| Part | 必须替换/增加的节 | 唯一可复制文本所在位置 |
|---|---|---|
| Part 1 | D1.2/D1.4 的 HAL 描述；D2.1 ControlLease；D2.3 退出判据；**D2.4 完整状态机** | 本文 B-P0-1、B-P0-2、B-P1-5；`HAL_CONTRACT.md` §7 |
| Part 2 | **D3.1** 方法表，**D3.2** 决策类型，**D3.3** 类图，**D3.4** 接口卡，D3.5 计算次序；**D4.1/D4.2/D4.4/D4.5/D4.6** | B-P0-1、B-P0-4、B-P1-1、B-P1-5；`SCHEMA_CANON.md` §2–4 |
| Part 3 | **D5.2/D5.3/D5.5/D5.6**，**D6.1/D6.2/D6.5**；新增 **D6.8** | B-P0-3、B-P0-4、B-P1-3、B-P1-4、B-P1-5；两个合同文件 |
| Part 4 | D7.4、D7.5 F02/F05/F08、D7.6；**D8.1/D8.3/D8.4/D8.5** | B-P0-2、B-P1-2；D6.8 的 HAL 启动约定 |
| Part 5 | **D9.3–D9.6**、**D10.1**、D11.2/D11.4、D12.3 | B-P0-4、B-P1-1、B-P1-4；`SCHEMA_CANON.md` §4–7 |
| Part 6 | D13 ABI/安全/工厂 ADR 补充，D14 HAL 责任人，D15 迁移门禁，D16 checklist 和自评引用 | 本文 C–E 和 A.2 增量 ADR |

### A.2 新增/更新的 ADR（取代原相同主题的模糊文字）

| ADR | 决策 | 理由 | 替代方案与成本 | 切换条件 | 验证 |
|---|---|---|---|---|---|
| ADR-17 | `can_exit` Worker 预计算 sealed + RT 纯只读 | 不给 RT 任何 Worker 依赖 | RT 纯函数方案需要把 Runner 私有 phase/历史复制到 RT，接口和一致性成本更高 | Exit 判据完全静态且可证明常数时间，才考虑 RT 纯函数 | 挂死 Worker、乱序/过期/ABA 注入 |
| ADR-18 | 冷启动 INIT + Form UNKNOWN/disabled | 未知支撑不能强制关节保持 | 直接 SAFE_HOLD 有倾倒/误加力风险 | 仅产品完整验证上电支撑与设备阻尼条件后，才能改变启动输出 | 冷启动+急停复位无保持命令 |
| ADR-19 | HAL token+设备 watchdog+Epoch 预备 | 单写者必须在设备侧可验证 | 只有 RT 单进程约定无法抵御进程死亡/双写 | 固件不支持则加可信设备代理，但仍要设备级失联保护 | HAL-01..08 |
| ADR-20 | schema 由 proto+JSON Schema 生成；黑匣子 128 MiB | 消除跨文档字段漂移 | 手填多份成本低但版本冲突高 | 单向生成链通过 CI 后可用其他编译器替换 | Example/Schema CI |
| ADR-21 | Runner `(ExecutionKind,BehaviorRole)` 唯一工厂 | 避免“WheelDrive”与“RL”二选一歧义 | 按字符串猜实现会在换模型时误路由 | 新机制/角色新增，先更新白名单与 ABI major | Factory 全组合负测 |
| ADR-22 | Safety S0 隔离并高于 RT 的共享核等级 | Safety 失调度会失租与误停车 | Safety 和 RT 同核节省硬件但竞争风险上升 | 核数不足且共核 WCET/IRQ/热测 PASS 后批准 | 连续续租与错误停车测试 |
| ADR-23 | ModeTransition 统一 ramp+HAL ack；未发布模式切换拒绝 | 未受控的增益/模式突变会产生力矩跳变 | 默认直接切换实现最简单但风险不可接受 | 设备原子无冲击模式切换有独立测试证据 | 力矩/速度变化包络 + 失败回滚 |
| ADR-24 | ControlLease 独立来源所有权 | Session 身份与占用运动资源不同 | 单靠 Priority 无法确定谁能在何时发速度 | 调度系统换实现只要保留 Lease 合同 | 多来源/失联/过期/撤销测试 |

# Part B：逐项修订（可直接替换）

## B-P0-1：`can_exit` 的 RT 非阻塞合同

**问题**：V1.0 D3.1 在 Worker 计算 `can_exit()`，但 D4.5 的 RT→Worker 同步问答箭头没有给出截止时间和快照对应关系，不能证明 5 ms 线程无等待。

**决策**：【建议】选 **B**。`can_exit` 只由 Worker 本实例线程每 10 ms tick **在 `step` 前**计算并写入预分配 `SealedExitDecision` 邮箱；`mc_rt` 5 ms tick 只做固定时间的读取、校验和决策，从不调用 Runner，不等待新决策，也没有重试 RPC。`REFUSE` 是“本次 Runner 进入的不可普通退出锁存”，只能由下一次合法 `enter()` 重置，安全抢占不受此锁存阻挡。

**替代与代价**：A（RT 本地纯函数）可以不依赖 Worker 新鲜决策，但需要把 Runner 相位、历史/退出物理判据以及 Manifest 的部分运行状态镜像到 RT，容易出现双权威；本次不采用。B 需新增固定大小 mailbox、身份/时效检验与 WAIT 超时处理，代价是 Worker 挂死时普通切换会 WAIT 直至请求超时，但 RT 不停拍。

### 替换 D3.1 方法表中 `can_exit` 行及线程说明

| 方法 | 允许调用线程 | 前置/后置/时效 | 失败语义 |
|---|---|---|---|
| `can_exit(snapshot,reference)` | **Worker 的 RunnerInstance 单线程，每个 Worker tick 的 `step()` 之前** | 仅读 Worker 已冻结的输入与 Runner 内部相位，不做 I/O；输出 sealed 的 `kind/reason/snapshot_seq/valid_until_ns/retry_not_before_ns`；耗时计入 7.6 ms Worker 总预算 | 非有限快照、判据不可计算→`REFUSE` 并锁存；暂时不满足物理退出条件→`WAIT`；决策未送达/过期由 RT 转 `WAIT`；不得同步 IPC |
| `step()` | Worker 同一实例执行线程 | 在退出判据封存后运行推理/经典控制；不能修改已封存决策 | 推理挂死不会拖住 RT，下一 Worker tick 不产新判据 |
| `enter()` | Worker 同一实例执行线程 | 成功时重置 REFUSE 锁存并创建新 `runner_generation`；RT 不因此自动提交 Epoch | 失败保留旧 Epoch 或安全保护 |

### 对 D5.2 `RobotStateSnapshot` 增补一行（不得另建第二套快照字段）

V1.0 D5.2 原有 `boot_id_hi,boot_id_lo,tick_id,snapshot_robot_time_ns` **保持不变**。在 `tick_id` 后增补唯一字段 `uint64_t snapshot_seq`，不引入 `RobotStateSnapshot.stamp_robot_ns` 这一别名：

```cpp
// D5.2 现有 RobotStateSnapshot 字段列表的精确增量
uint64_t boot_id_hi, boot_id_lo, tick_id;
uint64_t snapshot_seq;           // 单调序号；每个5ms RT snapshot恰好加1
uint64_t snapshot_robot_time_ns; // robot monotonic ns；RT单一时钟域
```

`boot_id` 变化时 `snapshot_seq` 可以从零重新开始，决策必须先验证 boot_id；在同一 boot 内序号不得回绕或重置。本设计中 `snapshot_seq == tick_id`，**两字段不代表两条独立时钟**：`tick_id` 用于链路追踪，`snapshot_seq` 专用于快照版本校验，二者由同一 RT 构造函数一次赋值。每 5 ms 发布快照是【建议】的目标频率，尚非 Collie 测量事实。Worker 不得修改序号或时间戳。

### 替换 D3.2 `ExitDecision` 类型与 D3.5 伪代码

```cpp
// Fixed-size IPC payload; production layout generated from canonical proto.
enum class ExitKind : uint8_t { READY, WAIT, REFUSE };
struct ExitDecision {
    ExitKind kind;
    uint32_t reason_code;
    uint64_t snapshot_seq;        // 与用于计算的 RT Snapshot 精确对应
    uint64_t valid_until_ns;     // 当前 robot monotonic 时钟；超过即 WAIT
    uint64_t retry_not_before_ns;// Worker 下次计算的最早时刻，不是 RT 的 sleep 时间
};
struct SealedExitDecision {
    Uuid boot_id; uint64_t action_epoch; Uuid runner_instance_id;
    uint64_t seal_seq; uint64_t snapshot_stamp_ns;
    ExitDecision data;
};

// Worker: per Runner instance, no blocking calls in can_exit.
void RunnerWorker::on_10ms_tick(const StepInput& in) noexcept {
    const auto now = in.state.snapshot_robot_time_ns;
    ExitDecision d;
    if (refuse_latched_) {
        d = {ExitKind::REFUSE, REASON_LATCHED, 0, 0, 0};
    } else if (last_exit_.kind == ExitKind::WAIT &&
               now < last_exit_.retry_not_before_ns) {
        // 继续发布新鲜的WAIT，不重新求Runner退出判据；物理准入仍由RT另检。
        d = {ExitKind::WAIT, last_exit_.reason_code, 0, 0,
             last_exit_.retry_not_before_ns};
    } else {
        d = runner_.can_exit(in.state, in.reference);
    }
    d.snapshot_seq = in.state.snapshot_seq;
    d.valid_until_ns = min(now + 10'000'000ULL,
                           config_.exit_decision_ttl_deadline_ns(in.state));
    d.retry_not_before_ns = (d.kind == ExitKind::WAIT)
        ? max(d.retry_not_before_ns, now + 10'000'000ULL) : 0;
    if (d.kind == ExitKind::REFUSE) refuse_latched_ = true;
    last_exit_ = d;
    publish_sealed_exit(boot_id_, active_epoch_, instance_id_, ++seal_seq_, d,
                        now);  // SPSC, 非阻塞，固定大小
    (void)runner_.step(in, preallocated_output_); // 后续可能挂死，不影响 RT
}

// RT: each 5ms cycle, no Worker call, no lock, no IPC wait.
ExitKind SwitchCoordinator::read_exit_nonblocking(const RtSnapshot& s,
                                     const PreparedSwitch& p, TimeNs now) noexcept {
    SealedExitDecision e;
    if (!exit_mailbox_.try_read_sealed(e)) return ExitKind::WAIT; // 最多固定2次读
    if (e.boot_id != boot_id_ || e.action_epoch != active_.epoch ||
        e.runner_instance_id != active_.runner_id) return ExitKind::WAIT;
    if (e.data.snapshot_seq > s.snapshot_seq ||
        (s.snapshot_seq - e.data.snapshot_seq) > 2ULL) return ExitKind::WAIT;
    if (now > e.data.valid_until_ns || now < e.snapshot_stamp_ns ||
        (now - e.snapshot_stamp_ns) > 10'000'000ULL) return ExitKind::WAIT;
    if (active_.exit_refuse_latched) return ExitKind::REFUSE;
    if (e.data.kind == ExitKind::REFUSE) { active_.exit_refuse_latched = true;
        return ExitKind::REFUSE; }
    if (e.data.kind == ExitKind::WAIT) return ExitKind::WAIT;
    return current_rt_support_guard(s) && target_preflight_valid(p,s)
        ? ExitKind::READY : ExitKind::WAIT;
}
```

【建议】快照 `snapshot_seq` 是 RT 每 5 ms 递增的全局序号。由于 Worker 每 10 ms 读取一次，**最多落后 1 个 Worker tick = 2 个 RT 序号**；**同时**约束 `age≤10 ms` 和 `now≤valid_until_ns`，不能只比 seq（重启/卡停时 seq 可能不变）。`seal_seq` 与 `boot_id/epoch/runner_instance_id` 用来防旧 mailbox 数据 ABA。`can_exit` 的失败判据计算必须有 Worker 侧有界错误码；`REFUSE` 锁存只阻止**普通切换**，急停/断流保护绕过。

### 替换 D2.3 和 D4.5 的转移条件

- `WAIT_EXIT → ENTERING` **仅当** RT 读到当前 Epoch/Runner 的 sealed `READY`，三重时效/身份条件成立，HAL 已异步完成 pending_epoch/tx_id 准备，目标 `enter` 和首候选均合法、SafetyLease 当前有效；RT 在同一拍继续校验 OutputGuard 才提交。
- `WAIT_EXIT → WAIT_EXIT`：`WAIT`、过期、邮箱缺包、序号超过窗口或 `retry_not_before_ns` 未到。RT **不进行主动 retry、sleep、同步 RPC**；由 Worker 到下一拍重新计算。等待时旧 Action 仍需合法新鲜候选，不满足则走保护。
- `WAIT_EXIT → FAULT/SAFE`：`REFUSE`、请求 `deadline_ns` 到期、旧 Runner 失效或安全约束升级。`REFUSE` 锁存至旧 Runner 下一次 `enter`，对本切换请求立刻给明确 `FAILED(reason_code)`；安全抢占可直接执行。
- `RUNNING→REQUESTED` 表示**PolicyManager 全局切换事务**进入新请求，不表示重用旧 `ActionExecution`。每次请求新建 `execution_id`。

### 替换 D4.5 时序图：无 RT→Worker 同步箭头

```mermaid
sequenceDiagram
 autonumber
 participant W as Worker (100Hz)
 participant M as SealedExitMailbox
 participant R as mc_rt (200Hz)
 participant H as HAL
 W->>W: tick t: read frozen snapshot; can_exit() before step()
 W->>M: seal(snapshot_seq,valid_until,kind,epoch,runner_id)
 W->>W: step/inference (可以慢或挂死)
 loop 每5ms RT tick
   R->>M: try_read (固定时间，不等待Worker)
   M-->>R: newest sealed decision / EMPTY
   R->>R: check boot/epoch/runner + seq差≤2 + age≤10ms + valid_until
   alt EMPTY/old/WAIT
      R->>R: WAIT_EXIT; 继续旧合法输出或保护
   else REFUSE
      R->>R: 锁存REFUSE,普通切换FAILED
   else READY + 本地Guard/Lease/HAL pending_epoch
      R->>R: 在拍边界原子提交新Epoch
      R->>H: 新Epoch首个有效HalCommand
   end
 end
 Note over R,W: RT从不等待Worker；Worker挂死50ms不会阻塞RT
```

**验收**：`python tests/check_examples.py` 中 `test_exit_worker_hang_50ms_rt_not_block`、`test_exit_stale_decision_auto_wait`、`test_exit_fresh_ready_and_refuse_latch` 必须 PASS；再以真实 5 ms RT trace 对 Worker 注入 `SIGSTOP`/睡眠 50 ms，验证 10 个 RT tick 仍有发起与完成记录、**RT→Worker 同步调用数=0**、出口判据年龄过期自动变 WAIT、无跨 epoch 提交。真实控制周期门槛是每 tick 截止 ≤5 ms，调度抖动门槛需目标系统 WCET 试验签发；出现任一阻塞路径即 FAIL。

---

## B-P0-2：新增 INIT/UNKNOWN，修正 SAFE_HOLD 启动逻辑

**问题**：V1.0 D2.4/D7.4 将上电起点设为 `SAFE_HOLD`，但支撑/形态/反馈未确认时位置保持可能主动施加危险扭矩。

**决策**：【建议】安全状态新增 `INIT`；上电、重启和**急停复位后均从 INIT 开始**，`Form=UNKNOWN`，RT 不发正常运动；HAL 采取 `HAL_SAFE_OUTPUT`，默认 `enabled=false` 或**经过设备证明**的低能量/阻尼输出。确认物理支撑和姿态后才可进入 SAFE_HOLD；NORMAL 仅产品启动策略显式许可且所有准入通过。

**替代与代价**：直接从 SAFE_HOLD 启动能减少就绪时间，但需要假设上电形态和接触均可信，风险不可接受。引入 INIT 增加冷启动采样和自检阶段，并可能降低“上电即保持”的体验；启动时间应被产品接受，而不能用无证据位置指令换取缩短。

### 整段替换 D2.4/D7.4 的状态机

```mermaid
stateDiagram-v2
 [*] --> INIT: 上电/进程重启/硬件复位后的软件重新初始化
 INIT --> DAMPING: 支撑未知/反馈不完整/标定未就绪
 INIT --> SAFE_HOLD: 支撑+姿态+反馈可信, 可验证稳定保持
 INIT --> NORMAL: 仅显式允许boot_motion且全部准入通过
 DAMPING --> INIT: 授权重新自检,且硬件不在急停
 SAFE_HOLD --> NORMAL: 完整许可与运动准入
 NORMAL --> DEGRADED: 可控异常
 DEGRADED --> NORMAL: 恢复窗口+许可
 NORMAL --> SAFE_HOLD: 可验证安全停车与支撑
 DEGRADED --> SAFE_HOLD: 已停稳且可保持
 NORMAL --> DAMPING: 失稳/反馈不足/不可保持
 DEGRADED --> DAMPING: 风险升级
 SAFE_HOLD --> DAMPING: 支撑/反馈失效
 NORMAL --> ESTOP: 严重故障/硬件急停
 DEGRADED --> ESTOP: 严重故障/硬件急停
 SAFE_HOLD --> ESTOP: 严重故障/硬件急停
 DAMPING --> ESTOP: 严重故障/硬件急停
 INIT --> ESTOP: 硬件急停/严重故障
 ESTOP --> INIT: 物理复位+维护授权+重新自检
 SAFE_HOLD --> RECOVERY: 环境/形态/资产/人工许可
 DAMPING --> RECOVERY: 仅确认当前形态/支撑后允许
 RECOVERY --> SAFE_HOLD: 恢复动作完成+支撑确认
 RECOVERY --> DAMPING: 失败/失去反馈
 RECOVERY --> ESTOP: 严重故障
```

### 替换 D2.4/D7.4 安全状态表

| 状态 | 正常 Runner 是否允许 | 输出及前置事实 | 迁移、锁存与复位 |
|---|---|---|---|
| `INIT` | **否** | Form=UNKNOWN，默认 normal `enabled=false`；只允许 HAL 提供已验证保护模式，不发保持位置 | 冷启动/重启/急停复位必入；自检未完成不清 fault |
| `NORMAL` | 是，按能力表 | 支撑/反馈/形态/许可均已确认、HAL ACTIVE，实时 Guard 通过 | 失效立即离开；恢复需重新准入 |
| `DEGRADED` | Action 白名单 | 速度/力矩/动作受限，支撑仍可信 | 故障计数和回滞，不能借此开放过渡动作 |
| `SAFE_HOLD` | 否 | **只有** `support_confirmed && form_confirmed && feedback_fresh && hold_controller_approved` 时发保持目标 | 条件失效立即退出；不得作为 UNKNOWN 兜底 |
| `DAMPING` | 否 | 仅经 HAL 能力表验证的阻尼/减能；设备不支持时执行 `HAL_SAFE_OUTPUT`，不能假造阻尼控制律 | 故障锁存；授权后先回 INIT 再重查形态 |
| `ESTOP` | 否 | 硬件独立停止/切断；RT、Runner 不再发正常命令 | 硬件复位+软件授权后 **ESTOP→INIT**，不得自动回 NORMAL/RECOVERY |
| `RECOVERY` | 仅已获批准的恢复 Runner | 当前形态已知、反馈完整、环境安全、Recovery 资产批准 | 成功可进入 SAFE_HOLD，失败进入 DAMPING/ESTOP；不能 UNKNOWN 直接启动 |

**Form=UNKNOWN 禁止进入**：`q2b`、`b2q`、`biped_balance`/全部 `BalanceRunner`、`RecoveryRunner`、全部 `TransitionRunner`、正常四轮移动/受力姿态/Overlay；禁止通过上一次请求目标推断 Form。只可启动 HAL/传感器无运动自检和独立保护操作。若 `DAMPING` 为软件安全状态但 HAL 未证明阻尼可用，物理输出仍为设备受保护的 disabled，不会自动变成位置保持。**软件逻辑正确不等于机械不跌倒**。

### 替换 D8.5 启动流程，补充复位路径

```mermaid
sequenceDiagram
 autonumber
 participant H as HAL / 固件
 participant E as 估计器
 participant S as mc_safety
 participant R as mc_rt
 participant W as Worker
 participant G as Gateway
 H->>H: power on→HAL_SAFE_OUTPUT; writer=none
 S->>S: SafetyState=INIT, Form=UNKNOWN, no normal lease
 R->>H: 非阻塞REQUEST_OWNERSHIP; ack后GRANTED (不代表可运动)
 E-->>S: feedback/calibration/support/form + validity
 alt 全部可信且经验证可保持
   S->>S: INIT→SAFE_HOLD
 else 支撑未知/信号缺项
   S->>S: INIT→DAMPING; HAL保持安全低能量输出
 end
 W->>W: 仅预载校验/Golden，不能自行驱动
 G->>G: 未获normal准入前所有正常Action拒绝
 opt 产品显式允许的自动运动启动
   S->>S: 完整准入→NORMAL + SafetyLease
   R->>H: 有效初始epoch命令; HAL ACTIVE
 end
 Note over H,G: 急停复位/MC进程重启重复INIT全流程，不能沿用旧Form/Lease/Epoch
```

**D7.5 F02/F05/F08 替换补充**：F02 反馈过期时取消“保持旧姿态”许可并将 Form 标 UNKNOWN（若形态识别所需源失效）；SAFE_HOLD 失效必须降级为 HAL 安全输出。F05 双足支撑估计失效后不得调用 Balance 或 Recovery，不能用历史双足 Form 证明当前支撑，须执行已验证失稳保护。F08 资产加载失败且无法证明当前支撑时回 INIT/DAMPING 设备保护，不凭历史“旧 Action 还在”直接发正常保持。

**验收**：冷启动（IMU 缺失、关节反馈缺失、支撑检测缺失分别注入）、`SIGKILL` 重启 MC、急停后人工复位、历史 Form=BIPED 重启 5 类；采集 HAL 接收流，要求 UNKNOWN 时间窗 **0 条 `enabled=true && mode=POSITION` 的保持命令**；`SAFE_HOLD` 必须有带版本的 support/form/feedback/hold approval 证据；未知 Form 的四类高风险动作受理率 0%。`python tests/init_and_lease_sil.py` 含 INIT/UNKNOWN、缺反馈、可保持门控、显式自动启动、急停复位 5 条 SIL 用例；硬件上电/复位需另做设备 HIL。

---

## B-P0-3：HAL 合同与唯一 writer 设备闭环

**问题**：V1.0 只有 `JointTargetArray` 的 payload 描述，没有设备对 seq/Epoch/owner/deadline 的接收或拒收协议；“HAL 看门狗”“唯一出口”无法落为进程死亡或双写时的确定行为。

**决策**：【建议】将 `HAL_CONTRACT.md` 作为 **D6.8 的正式替换文本**，不改变 RT 唯一正常命令写者。HAL 用 OS 身份+独占 token 确认 writer，Epoch 经非阻塞 `PREPARE_EPOCH` 准备，再在首条有效新 Epoch 命令中原子切换；所有正常命令必须 ack/reject；15 ms 是设备独立命令 watchdog 的**验证目标【待定】**而不是已支持的硬件事实。

**替代与代价**：仅 RT 软件本地检查可以避免 HAL 驱动改动，但不能防双 writer、进程死亡后继续旧命令以及旧 Epoch 设备接收；不采用。需要 HAL/驱动开发消息合同、只读状态通道、独占设备节点或受信代理、独立 watchdog 与硬件试验。HAL 若不能做 OS 身份，可用**唯一受信任设备代理**但不能代替电机驱动级失联保护。

### 替换 D6.1/D6.2 的下游接口描述

```cpp
struct HalCommand {
    Uuid boot_id; uint64_t writer_id; uint64_t seq;
    uint64_t action_epoch; uint64_t deadline_ns; uint32_t payload_crc;
    uint16_t joint_count;
    FixedArray<HalJoint, MAX_JOINTS> joints; // {name,index,mode,q_rad,dq_radps,tau_nm,kp,kd,enabled}
    uint64_t mode_plan_id; // 0=无模式变更；其余必须先异步准备
};
struct HalStatus {
    uint64_t ack_event_seq, seq_ack; bool accepted;
    HalRejectReason reject_reason; HalWatchdogState watchdog_state;
    uint64_t active_writer; HalState hal_state; uint64_t fault_bits;
    uint64_t active_epoch, last_accepted_seq, last_accept_mono_ns;
    uint64_t prepared_mode_plan_id; bool mode_plan_ready;
    Uuid boot_id; uint64_t status_stamp_mono_ns, last_ack_mono_ns;
    uint64_t pending_epoch; bool epoch_prepared; Uuid epoch_prepare_tx_id;
};
```

**注意**：`JointTargetArray` 是 RT Guard 产生的**逻辑运动目标**，`HalCommand` 是已封装 writer、seq、CRC、deadline 和完整关节数组的**设备指令合同**。两者不是同一个对象，不能把消息有这些字段理解为 HAL 已经具有拒收能力。`HalStatus` 至少在 200 Hz 或设备事件时更新只读镜像；RT 按 `ack_event_seq` 检测拒收，状态镜像读取只能非阻塞。ack 过期、writer/epoch 错误或 HAL 非 ACTIVE 都阻止正常后续命令。

### D6.8 完整写权限状态机（其余细节以 `HAL_CONTRACT.md` 为直接替换正文）

```mermaid
stateDiagram-v2
 [*] --> HAL_SAFE
 HAL_SAFE --> REQUEST_OWNERSHIP: RT身份/设备健康检查
 REQUEST_OWNERSHIP --> GRANTED: OS凭证+独占token通过
 REQUEST_OWNERSHIP --> HAL_SAFE: 身份/自检失败
 GRANTED --> ACTIVE: 首条有效命令被接受
 ACTIVE --> REVOKING: 撤权请求/许可终止
 REVOKING --> HAL_SAFE: 安全输出确认+清token+清pending_epoch
 GRANTED --> HAL_FAULT: watchdog/急停/严重故障
 ACTIVE --> HAL_FAULT: watchdog/急停/严重故障
 REVOKING --> HAL_FAULT: watchdog/急停/严重故障
 HAL_FAULT --> HAL_SAFE: 物理复位+授权自检
```

**正常命令时效**：RT 200 Hz (5 ms)【建议】；HAL `max_accepted_interval_ms=15`【待定】；只有 accepted=true 才续狗，默认不保持最后正常命令。`seq` 不递增、旧/未经准备 Epoch、CRC 不匹配、过期、joint_count/index 不符、mode 不支持均拒收并给原因；RT 不阻塞等待。独立设备保护具体是卸使能还是受控阻尼，按设备已验证能力，而不是把 software `SAFE_HOLD` 写死。

### HAL 关键故障时序（正常/拒收/杀 RT/断总线/双写均在合同正文）

```mermaid
sequenceDiagram
 autonumber
 participant R as mc_rt
 participant H as HAL / firmware
 participant X as second writer
 R->>H: 有效cmd(seq=100,epoch=6,deadline,crc)
 H-->>R: accepted, seq_ack=100, watchdog refreshed
 X->>H: 冒充writer_id=R的command
 H-->>X: reject BAD_WRITER_TOKEN; active_writer仍为R
 R->>H: 错Epoch命令(seq=101)
 H-->>R: reject EPOCH_MISMATCH; 不续看门狗
 Note over R: 假设RT此刻被SIGKILL
 H->>H: 无已接受新命令满15ms→故障锁存/撤权
 H->>H: HAL_SAFE_OUTPUT,不无限重复上次正常指令
 Note over H: 若设备总线同时断开，驱动器需有独立总线失联保护
```

### D1/D5/D8 的替换段（可逐行粘贴）

| 位置 | 替换文本 |
|---|---|
| D1.2/D1.4 | `mc_rt` 是唯一正常关节 writer；HAL 用 OS 身份+token/受信代理核实独占权限，并提供 `PREPARE_EPOCH` 异步事务 ACK、接受/拒收 ACK 与设备独立失联保护。设备安全能力未经 Collie HIL 证明前，仅为合同要求，不能称已具备。 |
| D5.6 | JointMux→OutputGuard→`JointTargetArray`→RT 封装 `HalCommand`→HAL；RT 在下个 tick 读取 `HalStatus`，拒收/失联触发保护；第二 writer 不能通过普通 ROS/DDS 命令直接驱动设备。 |
| D8.1/D8.2 | RT 与 HAL 的实时通道使用预分配单写者邮箱和只读状态镜像；Epoch 准备与 ACK 均异步；RT 不等待 HAL，HAL 不依赖 RT 续发保护命令才能在断流时安全停。 |
| D8.5 | HAL_SAFE/INIT 自检→唯一 writer GRANTED→确认支撑/反馈/安全授权→首次正常命令 ACTIVE；撤权或急停复位需完整重握手。 |
| D12.3 | `writer_id` 是标识不是凭证；必须有 OS/驱动强制写权限与短期能力 token，审计所有申请/撤权/拒收，不允许只靠 CRC 做安全鉴权。 |

**验收**：已提供可运行 `python tests/hal_contract_sil.py`，覆盖 HAL-01..08 的合同状态（另测 CRC32C 标准向量）。设备 HIL 的六种必测注入：杀 RT、断电机总线、双 writer、旧 seq、错 Epoch、过期 deadline，分别必须出现 HAL 已定义保护/拒收与可观测 ACK，**硬件失联输出时间与安全效果必须由 HAL/电气团队单独实测并签字**。如独立设备 watchdog/双写权限不具备，软件 SIL 全绿也**禁止上机**。

---

## B-P0-4：统一 schema、命名、时间与黑匣子预算

**问题**：V1.0 的 Graph 根、请求时间、状态结构、`sign`、资产状态和黑匣子容量存在两套表达，阻碍代码生成、校验和回放统一。

**决策**：【建议】`proto/collie_mc_v11.proto` 为消息字段唯一源，`schemas/*.schema.json` 为配置唯一源，物理参数由经产品/硬件签发的 `safety_limits.yaml` 提供；**不手写第二版 C++ 领域结构**。Graph 统一根 `nodes`；安全态不作为节点；`RequestHeader.timeout_ms` 仅外部 RPC，相位 `max_duration_ms` 仅配置，调度只使用 `deadline_ns`；黑匣子 128 MiB。

**替代与代价**：保留 YAML/表/C++ 各自解释成本低但会继续漂移；不采用。选择单源需要 proto 代码生成、schema 版本迁移、CI 跨文件检查，旧客户端必须通过版本化 Adapter 转换，不能静默接受旧语法。

### 替换 D4.2 和 D9.6 的 `action_graph.yaml` 示例

```yaml
schema_version: '1.1'
nodes: [quad_stand, quad_drive, quad_stop, q2b, biped_balance, b2q]
edges:
  - from: quad_drive
    to: quad_stop
    cost: 1
    guard: [feedback_fresh]
    max_duration_ms: 1500
    on_timeout: DAMPING
  - from: quad_stop
    to: q2b
    cost: 3
    guard: [support_valid, clearance_token_fresh]
    max_duration_ms: 2000
    on_timeout: DAMPING
```

【假设】这里的边持续时间是结构示例，不是 Collie 测量；这些动作均不得因 Graph 存在就认为 `APPROVED`。`nodes` 只含 Action，不含 `INIT/SAFE_HOLD/DAMPING/ESTOP/RECOVERY`；保护出口由 Guard/HAL 处理，不入普通 Action 图。

### 替换 D6.1/D6.2 的时间结构

```cpp
struct RequestHeader { Uuid request_id, session_id; uint32_t source_id;
    uint64_t issued_utc_ns; uint32_t timeout_ms; Digest32 payload_digest; };
struct ActionRequest { RequestHeader header; StringId action_id;
    ValidatedParams validated_params; PreemptMode preempt_mode; Uuid control_lease_id; };
struct ScheduledAction { ActionRequest request; uint64_t deadline_ns; };
// 仅一次转换，重试不能延长deadline；单调时钟不能跨未同步的计算单元比较。
```

**Request 超时**与**Graph 边相位时长**分别命名，不保留任何旧毫秒截止别名请求字段。D6.1 表里原两条请求接口均写 `header.timeout_ms`（相对）以及 `ScheduledAction.deadline_ns`（内部）；不允许在接口表单列一个不同名字的毫秒截止。

### 替换 D4.6/D6.2 的 MotionStatus 字段定义

```cpp
// 生成代码的字段表与 proto/collie_mc_v11.proto 必须一一对应。
struct MotionStatus {
    Uuid boot_id, request_id, execution_id, session_id;
    uint64_t seq, action_epoch, stamp_robot_ns;
    uint32_t source_id;
    StringId current_action, target_action;
    SwitchPhase phase; uint32_t transition_phase;
    Form form; bool stable, switch_ready, action_done;
    StringId active_primary;
    FixedArray<StringId, MAX_OVERLAYS> active_overlays;
    Velocity3 effective_velocity; // vx_mps,vy_mps,wz_radps
    uint32_t effective_velocity_source_id, effective_velocity_age_ms;
    SafetyState safety_state; uint32_t latched_fault_code;
    uint32_t feedback_age_max_ms, inference_age_ms;
    StringId release_id; Digest32 manifest_sha256;
    Uuid control_lease_id; ControlLeaseState control_lease_state;
    HalState hal_state; uint64_t hal_last_ack_seq;
    HalRejectReason hal_last_reject_reason;
};
```

`MotionStatus` 每 20 ms (50 Hz) 发送快照，变更时另发事件。`age_ms=UINT32_MAX` 表示未知，不得填 0；设备离线标 `hal_state=UNKNOWN`（跨进程状态编码需增加 `HAL_UNKNOWN` 哨兵或存在显式 `hal_valid` 字段，二者只选一种并固化：**V1.1 选择 `HAL_UNKNOWN` 枚举**）。`switch_ready` 仅当已有新鲜 sealed READY 和 RT 本地准入成立时为真；受理 ACK 不等于稳定。`ActionExecution` 的 phase 与 Form 的物理证明必须分别记录。D4.6 表从该结构生成，不手写删减子集。

### 替换 D4.1/D9.3 的双层资产状态

| 层 | 唯一枚举 | 写入时机 | 允许进入正式控制的判据 |
|---|---|---|---|
| `release.status` | `DISABLED/CANDIDATE/APPROVED` | 发布包签发时，只读不可在运行中修改 | **只有 APPROVED** 可继续运行检查 |
| `runtime.asset_state` | `UNLOADED/LOADING/AVAILABLE/ACTIVE/BROKEN` | 启动加载、预热、验证、RT 提交、故障时 | `AVAILABLE` = 通过 Schema+Hash+Golden+兼容性；`ACTIVE` = RT 已提交 Epoch；两者均不代表物理稳定 |

加载/失败迁移：`UNLOADED→LOADING→AVAILABLE→ACTIVE→AVAILABLE`；`LOADING/AVAILABLE/ACTIVE→BROKEN`（验签、运行故障），`BROKEN→UNLOADED` 需显式重新加载/审计，不是自动恢复。`release.status=CANDIDATE` 即使 Golden 通过，也不得获得真实正常控制许可。**D7.5 F08** 的 `BROKEN` 是 runtime 状态，`NOT_RELEASED` 是审批失败，两者不得并列成同一枚举。

### 替换 D8.4 与 D10.1 的容量与预算

**唯一默认：128 MiB = 134,217,728 字节【建议】。** 记录预算为**所有活跃 Worker 合计** `8192 B×100 Hz = 819200 B/s`，RT `256 B×200 Hz = 51200 B/s`，总计 `870400 B/s = 0.8301 MiB/s`。40 s（故障前 30 s + 后 10 s）原始数据约 **33.20 MiB**；另保留 16 MiB 做索引、事件和容量预留，则 128 MiB 最坏准入速率 `≤2.8 MiB/s`。在基准速率下总窗约 154 s，保留 16 MiB 后约 135 s。超过 `2.8 MiB/s` 必须扩容/修订资源预算并重新审核，不能静默丢掉完整回放记录。

### D9.4/D9.5 新 Manifest 和示例引用

- `runner` 强制增加 `execution_kind,behavior_role,backend_id`，旧 `class_id` 保留但必须与工厂双维表匹配。
- `entry/exit/completion` 的相位限制统一使用 `max_duration_ms`，运行时转换 `phase_deadline_ns`；不得与 RPC `timeout_ms` 混用。
- Obs/ActionSpec 逐列以 `SCHEMA_CANON.md` §5 和 `examples/demo16_*.csv` 为准；不再允许“其余关节省略”的示例冒充可通过验收。
- `runner_manifest.schema.json` 和 `action_graph.schema.json` 可用 JSON Schema 2020-12 验证；`mcctl validate` 还必须跨模型 Hash、限位、关节名、后端可用性、Golden 检查。

**验收**：`python tests/check_examples.py` 和 `python tests/check_doc_contracts.py` 验证 JSON Schema、实际 CSV 16/16 对应、Graph 安全态禁入、文档示例一致、工厂匹配、示例资产非 APPROVED、128 MiB/40 s 预算；CI 还执行 `protoc`（若已安装）、生成代码差异检查、活动配置代码旧字段搜索 0 命中。**单纯校验配置结构不能给模型或实机运动批准。**

---

## B-P1-1：Runner 执行机制与行为角色的二维选择

**问题**：V1.0 把 `RlLocomotionRunner`（ONNX 实现）和 `WheelDriveRunner`（轮式移动角色）平铺在同一分类，注册四轮 ONNX 策略时无法唯一选择类。

**决策**：【建议】Manifest 用 `ExecutionKind` 与 `BehaviorRole` 两个正交字段，`RunnerFactoryRegistry` 严格通过 `(kind,role)→class_id` 唯一表选择，再校验 `backend_id` 与 owns_mask。沿用八个 C++ 类名以保留已有接口卡，但类名不能独自决定算法或设备动作。

**替代与代价**：只按 `class_id` 工厂选择易用但容许运行机制和角色写错；动态工厂按 `supports()` 搜索会产生两个候选和加载顺序相关行为。本次选显式静态注册；新组合需要更新白名单并新增测试。

### 替换 D3.3 的类图（IRunner 和适配件不变）

```mermaid
classDiagram
 class RunnerManifest { +ExecutionKind execution_kind +BehaviorRole behavior_role +String class_id +String backend_id +JointMask owns }
 class RunnerFactoryRegistry { +resolve(kind, role) FactoryRef +validate(manifest, robot) Status }
 class IRunner { <<interface>> +load() +enter() +can_exit() +step() +exit() }
 class ExecutionKind { <<enumeration>> ONNX CLASSICAL PLAYBACK COMPOSITE }
 class BehaviorRole { <<enumeration>> LOCOMOTION TRANSITION BALANCE POSE RECOVERY OVERLAY }
 class RlLocomotionRunner
 class WheelDriveRunner
 class TransitionRunner
 class BalanceRunner
 class ClassicalPoseRunner
 class RecoveryRunner
 class PlaybackRunner
 class OverlayRunner
 class ObservationBuilder
 class InferenceBackend
 class ActionCodec
 RunnerManifest --> RunnerFactoryRegistry
 RunnerFactoryRegistry --> ExecutionKind
 RunnerFactoryRegistry --> BehaviorRole
 RunnerFactoryRegistry --> IRunner : creates uniquely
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
```

### 执行机制 × 行为角色矩阵（`—` = 默认不开放）

| ExecutionKind ↓ / BehaviorRole → | LOCOMOTION | TRANSITION | BALANCE | POSE | RECOVERY | OVERLAY |
|---|---|---|---|---|---|---|
| `ONNX` | `RlLocomotionRunner` | `TransitionRunner` | `BalanceRunner` | — | `RecoveryRunner` | `OverlayRunner` |
| `CLASSICAL` | `WheelDriveRunner` | `TransitionRunner` | `BalanceRunner` | `ClassicalPoseRunner` | `RecoveryRunner` | `OverlayRunner` |
| `PLAYBACK` | — | `TransitionRunner` | — | `PlaybackRunner` | — | `OverlayRunner` |
| `COMPOSITE` | — | `TransitionRunner` | — | — | — | `OverlayRunner` |

`WheelDriveRunner` 是**经典执行机制下轮式移动的具体类名**；如果四轮行走使用 ONNX，则选择 `(ONNX, LOCOMOTION)→RlLocomotionRunner`，`behavior_id=quad_wheel_drive` 仍保持四轮角色，但类名不再叫 WheelDrive。`BalanceRunner`、`TransitionRunner` 等保留角色命名，由 `execution_kind/backend_id` 决定具体执行算法。未开放的格子直接 `MANIFEST_UNSUPPORTED_COMBINATION`，不自动退化到同一角色的另一算法。

### 替换 D4.1 注册表与 D3.4 接口卡的选择规则

```cpp
struct RunnerKey { ExecutionKind execution_kind; BehaviorRole behavior_role; };
Status RunnerFactoryRegistry::validate(const RunnerManifest& m,
                                       const RobotDescription& robot) noexcept {
    auto* f = factories_.find_exact({m.runner.execution_kind,m.runner.behavior_role});
    if (!f) return error(MANIFEST_UNSUPPORTED_COMBINATION);
    if (f->class_id != m.runner.class_id || !f->supports(m.runner.backend_id))
        return error(MANIFEST_CLASS_MISMATCH);
    if (!robot.resolve_exact_owns(m.owns, m.bundle.owns_mask))
        return error(OWNERSHIP_MISMATCH);
    if (!f->supports_modes(m.action_spec, robot.hal_capabilities))
        return error(HAL_MODE_UNSUPPORTED);
    return ok(); // no search, no fuzzy classname matching
}
```

D3.4 每张接口卡新增公共三列 `execution_kind/behavior_role/backend_id`。例如轮式 RL=`ONNX/LOCOMOTION/onnxruntime_cpu`，经典轮式=`CLASSICAL/LOCOMOTION/classical_builtin`，Q2B 回放=`PLAYBACK/TRANSITION/trajectory_engine`，动态平衡 RL=`ONNX/BALANCE/onnxruntime_cpu`；各类仍按原 D3.4 输入参考、守卫、输出控制语义执行，**默认未批准真实动作**。

**验收**：对矩阵全部许可格子做唯一命中测试；禁止格子拒绝；注入 `(ONNX,LOCOMOTION,WheelDriveRunner)` 应直接报 `MANIFEST_CLASS_MISMATCH`；给定 ActionManifest 必须唯一得到类+backend+owns mask，禁止工厂降级猜测。`tests/check_examples.py::test_runner_manifest_and_16_joint_specs` 含一条正例，目标 CI 需用上述矩阵生成全组合用例。

---

## B-P1-2：Safety 调度优先级、续租抖动与失租率

**问题**：V1.0 给 HAL FIFO95、RT FIFO90、Safety FIFO88，若核绑定受限、系统抢占或 IRQ 风暴，Safety 可能迟到并造成频繁的 30 ms 失租。

**决策**：【建议】Safety `mc_safety.monitor` 固定隔离核 **S0**，FIFO **92**；RT 独立 R0、FIFO **90**；HAL 独立 H0、FIFO **95**（若是独立设备固件，不与 OS 线程比较）。在实际 CPU 核不足时，**不能默默共享**：若必须共享，强制 Safety≥RT，做相同 WCET/IRQ/热节流试验后签字；共享核默认不准入量产发布。

**替代与代价**：同核 Safety+RT 可以减少核占用，但会争用调度窗口；选择隔离核增加一个实时核的资源成本，需要配置 CPU affinity、IRQ affinity、cgroup RT budget、频率/电源模式和热管理。

### 替换 D8.1 表中三行并增补指标

| 线程 | 周期/调度 | 核/优先级 | 可执行门槛（初始设计目标，需平台签发） | 失效处理 |
|---|---|---|---|---|
| HAL bus / 独立设备 | 设备周期【待定】，软件示例 1 kHz | H0 / FIFO95（仅在同 OS 时） | 设备 watchdog ≤已签发门槛；独立于 RT | 自主进入 HAL_SAFE_OUTPUT |
| `mc_safety.monitor` | 10 ms（100 Hz） | **S0 独立核 / FIFO92** | `renew_interval_max≤15 ms`；激活态 `lease_miss=0`，在批准压力工况下 `false_stop=0` | 检测下一次续租不可满足时**提前撤权**；被饿死时 Lease 自然过期 |
| `mc_rt.control_publish` | 5 ms（200 Hz） | R0 独立核 / FIFO90 | RT 预算 2.1 ms，周期 5 ms；不等 Safety/Worker | Lease 不合法即禁止正常候选；HAL 设备 watchdog 兜底 |

**续租数学约束**：SafetyLease TTL **30 ms【建议】**、目标续租间隔 10 ms。准入要求 `max_renewal_interval≤15 ms`（含调度和工作耗时）；这样可留出设备/线程间延迟与一次 RT 拍检查余量。监护进程需要记录：`wake_jitter_ns`（目标 p99.99≤3 ms、绝对观测最大≤5 ms）、`renewal_interval_max_ns`（≤15 ms）、`missed_renewals`（0/1,000,000 次在批准压力测试中）、`unwanted_protective_stops`（0 次/不少于 2 h 满载压力试验）、`early_revocations`（负载不可满足时可以 >0，属于**正确保护**，与误停车区分）。这些数值是**初版验收目标，不是已验证的 WCET/ASIL/PL 证据**。

**过载/IRQ/热节流规则**：隔离 S0 的非安全 IRQ、一般业务线程与 Worker 禁止绑定；保留并记录设备必要 IRQ 的最大观测占时；锁频/温控在支持平台执行并记录运行电压/频率。如果测到 `renewal_interval` 逼近 15 ms，Safety 可提前撤销正常许可并进入可验证保护，不允许“为了不误停”延长 30 ms TTL。对于**不受限的硬件 IRQ 风暴**，软件不能保证不被饿死；必须依赖 Lease 自然过期与 HAL 独立 watchdog 且标为**未验证硬件保证**。

**验收**：目标平台执行 2 h CPU 满载 + 批准上限的 IRQ 注入 + 热节流 HIL，记录每次 Safety 触发/发租时间，按上述四项门槛判定。故意暂停 Safety 35 ms，RT 必须不晚于 Lease 到期后的下一 5 ms tick 拦截正常控制；故意暂停 RT，由 HAL 合同执行 15 ms 建议 watchdog。不能以 p99 合格代替绝对最大超期证明。

---

## B-P1-3：ModeTransition 无突变控制模式切换

**问题**：V1.0 的 Guard 校验 mode/gain 是否合法，却没有定义 POSITION↔VELOCITY↔TORQUE 或增益变化的过渡；模式突变可能导致力矩阶跃，即使关节位置没有跳变。

**决策**：【建议】在 `JointMux` 和 `OutputGuard` 之间新增 **ModeTransitionEngine**（仍属于 `mc_rt`，不增加进程、仍只有 RT 写 HAL）。每个关节模式切换必须使用已签发 `ModeTransitionPlan`（旧模式、新模式、窗口、q/dq/τ/kp/kd 最大变化率、阶段允许表、回退模式），并经 HAL ACK。**默认只开放同模式连续目标的整形**；未经 Collie HAL/负载测试的 POSITION↔VELOCITY↔TORQUE 交接直接拒绝 Action 预加载或切换。

**替代与代价**：直接按目标模式发下一拍能简化 RT，但力矩不连续；不采用。统一 ramp 增加 per-joint 小状态机、预留切换窗口和可观测数据；有些相位不能安全把增益降到零，因此没有 `ModeTransitionPlan` 时禁止相位运行而不是强行 ramp。

### D5.6 新增节 `D5.6.1 ModeTransition`

```cpp
struct ModeTransitionPlan {
    uint64_t mode_plan_id; // HAL PREPARE_MODE 和新模式首帧同一标识
    JointMask joint_mask;
    ControlMode from_mode, to_mode;
    uint64_t window_ns;              // 切换总窗口，经过资产/设备签发
    float max_command_q_rate_radps;  // |dq_cmd/dt|，转动关节 rad/s
    float max_command_dq_rate_radps2;// |d(dq_cmd)/dt|，rad/s²
    float max_tau_rate_nmps;         // |dτ_eff/dt|，N·m/s
    float max_kp_rate_per_s;         // N·m/(rad·s)
    float max_kd_rate_per_s;         // N·m/(rad·s²)
    uint32_t stable_window_ms;
    ControlMode approved_rollback_mode;
    uint32_t phase_id;              // Q2B/B2Q 必须声明所处 phase
};
struct ModeTransitionState {
    enum Phase { HOLD_OLD, RAMP_DOWN, NEUTRAL_TRANSFER, RAMP_UP,
                 VERIFY, ACTIVE_NEW, ROLLBACK, FAULT } phase;
    uint64_t begin_ns; uint64_t last_hal_accepted_seq;
};
```

**切换前置条件**：当前 `Form/support/feedback` 均有效；`from_mode/to_mode` 在 HAL 能力表中明确；目标相位批准此模式对；同关节 `owns_mask` 已锁定；有电流/力矩（或经过验证的替代）反馈用于评估实际作用；`window_ns>0` 且最大变化率来自签发参数。未知模式/无反馈/承重支撑未验证 → `MODE_TRANSITION_NOT_APPROVED`，保持旧合法模式（如旧输出仍安全）或撤权保护。

**连续函数**：设 `u=clamp((t−t0)/window_ns,0,1)`、`r(u)=3u²−2u³`。仅对有物理意义的**命令目标与增益**执行 `q/dq/kp/kd` 的 ramp；逐 5 ms tick 再强制 `|Δq_cmd|≤v_q_max Δt`、`|Δdq_cmd|≤a_cmd_max Δt`、`|Δτ_eff|≤τ_rate_max Δt`、`|Δkp|≤kp_rate_max Δt`、`|Δkd|≤kd_rate_max Δt`，若任一约束不能同时满足，停止推进并进入 ROLLBACK/保护。`τ_eff` 的估计必须使用本机已确认的 HAL 控制语义与测量；**不能把两个不同驱动模式下的 kp/kd 线性插值就断言物理力矩连续**。

**模式位只在 `NEUTRAL_TRANSFER` 阶段切换**：旧模式已经进入经验证的交接包络；跨 Action 且首帧换模式时，必须在旧 Epoch 下先完成 RAMP_DOWN，并将 HAL `pending_epoch` 和 `pending_mode_plan_id` 同时准备好（`switch_tx_id` 同事务绑定），RT 才允许原子提交新 Epoch，HAL 通过**非阻塞 PREPARE_MODE** 在状态镜像中报告 `mode_plan_ready`；首个新模式 HalCommand 携同一 `mode_plan_id`，被 HAL 原子接受并 ACK 才进入 RAMP_UP；起始力矩连续性仍需监测；`VERIFY` 连续窗口观测实际扭矩/速度变化与支撑稳定。任何 HAL `UNSUPPORTED_MODE`/拒收/无 ACK：未提交新模式且旧模式仍有效时 ROLLBACK 至旧模式；否则 HAL_SAFE_OUTPUT/DAMPING。**已经进入未知支撑的故障不能用“回滚到旧模式”掩盖**。

```mermaid
stateDiagram-v2
 [*] --> HOLD_OLD
 HOLD_OLD --> RAMP_DOWN: plan批准+旧模式有效
 HOLD_OLD --> FAULT: 模式/支撑/反馈不符
 RAMP_DOWN --> NEUTRAL_TRANSFER: 旧力矩/增益入交接包络
 NEUTRAL_TRANSFER --> RAMP_UP: HAL确认新模式配置+首目标不超包络
 NEUTRAL_TRANSFER --> ROLLBACK: 拒收/超期且旧模式仍安全
 NEUTRAL_TRANSFER --> FAULT: 支撑失效或旧模式不可恢复
 RAMP_UP --> VERIFY: rate/反馈在包络内
 VERIFY --> ACTIVE_NEW: 连续稳定窗口成立
 RAMP_DOWN --> ROLLBACK: 守卫失败且旧模式有效
 RAMP_UP --> FAULT: mode已交接但反馈失效
 VERIFY --> FAULT: 实际τ/dq超包络
 ROLLBACK --> HOLD_OLD: 旧模式已被HAL确认+守卫成立
 ROLLBACK --> FAULT: 回退失败
 FAULT --> [*]: 安全路径，禁止继续普通交接
```

**Q2B/B2Q 相位合同补充 D3.4**：`ADMIT/PRELOAD/TRANSFER/UPRIGHT/STABILIZE` 与 `ADMIT/LOWER/TRANSFER/CONTACT/STABILIZE` 每个 Phase 都新增 `mode_before,mode_after,mode_transition_plan_ref`，默认 `mode_before=mode_after`，**未知的 mode 计划标 `UNVERIFIED`，该 Phase/Action 不批准运动**。需要从关节 POSITION 切到 TORQUE 的 phase 必须有专用计划/守卫；不能由上游认为“进入双足阶段自然切模式”。HAL 不能支持目标模式时，默认**拒绝加载**；只有另有获批 `fallback_mode_plan` + Golden + HAL HIL 证据，才能启动一个独立版本 Action 替代，不在实时控制环临时换语义。

**验收**：在 HAL HIL + 可测电流/力矩下枚举各许可的 mode 对，切换时逐 5 ms 记录 `q_cmd,dq_cmd,tau_eff,kp,kd,mode,hal_ack,actual_tau,actual_dq`；任何样本超过签发的 `max_*_rate×Δt` 即 FAIL。逐 phase 注入模式拒收、ACK 丢失、反馈失效，验证旧模式可保持时回滚，否则进入保护；未批准的 mode 对接受次数=0。`r(u)` 连续/端点数学检查在 `tests/check_examples.py`。

---

## B-P1-4：ObsSpec/ActionSpec 严格字段与完整 16 关节示例

**问题**：V1.0 虽讨论逐维配置，但 `transform/history_order/include_current/missing_policy_ref` 未同时进入正式 CSV，`sign` 也没有在 Codec 中真正执行。

**决策**：【建议】ObsSpec 的逐列公式、历史规则与缺失策略全显式签发；ActionSpec 的 `sign` 放在 clip 后、scale 前，且仅完成**训练输出→机器人规范关节坐标**的方向变换；HAL 的 `RobotDescription.direction` 只完成**规范关节→电机坐标**的方向变换一次。

**替代与代价**：从模型维度猜历史/方向会少写配置，但张量错位不会在基本类型校验时暴露；不采用。完整逐维 CSV 增加资产交付工作，但可在训练导出流程中自动生成，并通过 Golden 定量签收。

### 替换 D5.3/D9.5 的 ObsSpec 格式与变换规则

```text
tensor_name,index,block,element,source,source_field,joint_or_axis,unit,frame,transform,offset,scale,clip_min,clip_max,filter_id,history_lag,history_order,include_current,initial_fill,missing_policy_ref,dtype
```

`CENTER_SCALE_CLIP`: `y=clip((x−offset)×scale,clip_min,clip_max)`；其余类型 `IDENTITY/SCALE_CLIP/ANGLE_WRAP_SCALE_CLIP/QUAT_TO_GRAVITY_SCALE_CLIP` 均要求注册函数和 Golden。历史顺序只能 `OLDEST_TO_NEWEST`/`NEWEST_TO_OLDEST`，是否含当前帧由 boolean `include_current` 唯一表达，`history_lag=0` 表示当前 Worker tick。缺失策略通过 `missing_policy_ref` 指向发布配置，不能在发现 NaN 时自行填零。历史更新必须在完整 step 成功后提交，不接受时历史不前进。

### 替换 D5.5 的 ActionCodec 解码核心

```cpp
for (size_t i=0; i<spec.action_dims; ++i) {
    const auto& ch=spec.channels[i]; // joint_name,index,mode,sign,scale,default等完全签发
    float a0 = activate(raw[i], ch.activation);
    float a1 = clamp(a0, ch.raw_clip_min, ch.raw_clip_max);
    float a2 = float(ch.sign) * a1; // 仅一次: 模型输出方向→规范关节方向
    float value = ch.default_value + ch.scale * a2;
    switch(ch.mode) {
      case POSITION: out[ch.index].q_rad = value; break;
      case VELOCITY: out[ch.index].dq_radps = value; break;
      case TORQUE: out[ch.index].tau_nm = value + ch.tau_ff; break;
      default: return error(UNSUPPORTED_MODE);
    }
    out[ch.index].mode = ch.mode;
    out[ch.index].kp = ch.kp; out[ch.index].kd = ch.kd;
    out[ch.index].enabled = ch.owns;
}
// RobotDescription.direction仅在HAL适配电机命令/反馈边界应用一次，
// 不在这里或RT OutputGuard中再次乘以 direction。
```

**双方向实测点**：`sign=-1` 测例：raw=+0.5、clip未触发、scale=2、default=0.1 → 规范目标 `−0.9 rad`；若该关节 HAL.direction=−1，最终电机轴命令对应 +0.9（还须加已签发机械零点），而规范回读仍应是 −0.9。两个 sign 的作用域必须分别追踪，不允许“刚好负负得正”就跳过任一步骤。

### D9.5：16 关节完整样例（均为结构测试夹具【假设】，**不是 Collie 实际拓扑/增益/限位**）

以下两个 CSV 不省略任何一维；实际机型必须从 **RobotDescription + 模型图**重新导出。文件版本为 `examples/demo16_obsspec.csv` 与 `examples/demo16_actionspec.csv`，内容以这些机器校验文件为准。

**ObsSpec（16 行，示例模型 `demo_obs` 的 shape `[1,16]`）**：

```csv
tensor_name,index,block,element,source,source_field,joint_or_axis,unit,frame,transform,offset,scale,clip_min,clip_max,filter_id,history_lag,history_order,include_current,initial_fill,missing_policy_ref,dtype
demo_obs,0,joint_position,0,joints,q,fl_hip,rad,joint,CENTER_SCALE_CLIP,0.0,1.0,-100.0,100.0,none,0,OLDEST_TO_NEWEST,true,REPEAT_FIRST,STRICT_INVALID,FLOAT32
demo_obs,1,joint_position,1,joints,q,fl_thigh,rad,joint,CENTER_SCALE_CLIP,0.0,1.0,-100.0,100.0,none,0,OLDEST_TO_NEWEST,true,REPEAT_FIRST,STRICT_INVALID,FLOAT32
demo_obs,2,joint_position,2,joints,q,fl_calf,rad,joint,CENTER_SCALE_CLIP,0.0,1.0,-100.0,100.0,none,0,OLDEST_TO_NEWEST,true,REPEAT_FIRST,STRICT_INVALID,FLOAT32
demo_obs,3,joint_position,3,joints,q,fr_hip,rad,joint,CENTER_SCALE_CLIP,0.0,1.0,-100.0,100.0,none,0,OLDEST_TO_NEWEST,true,REPEAT_FIRST,STRICT_INVALID,FLOAT32
demo_obs,4,joint_position,4,joints,q,fr_thigh,rad,joint,CENTER_SCALE_CLIP,0.0,1.0,-100.0,100.0,none,0,OLDEST_TO_NEWEST,true,REPEAT_FIRST,STRICT_INVALID,FLOAT32
demo_obs,5,joint_position,5,joints,q,fr_calf,rad,joint,CENTER_SCALE_CLIP,0.0,1.0,-100.0,100.0,none,0,OLDEST_TO_NEWEST,true,REPEAT_FIRST,STRICT_INVALID,FLOAT32
demo_obs,6,joint_position,6,joints,q,rl_hip,rad,joint,CENTER_SCALE_CLIP,0.0,1.0,-100.0,100.0,none,0,OLDEST_TO_NEWEST,true,REPEAT_FIRST,STRICT_INVALID,FLOAT32
demo_obs,7,joint_position,7,joints,q,rl_thigh,rad,joint,CENTER_SCALE_CLIP,0.0,1.0,-100.0,100.0,none,0,OLDEST_TO_NEWEST,true,REPEAT_FIRST,STRICT_INVALID,FLOAT32
demo_obs,8,joint_position,8,joints,q,rl_calf,rad,joint,CENTER_SCALE_CLIP,0.0,1.0,-100.0,100.0,none,0,OLDEST_TO_NEWEST,true,REPEAT_FIRST,STRICT_INVALID,FLOAT32
demo_obs,9,joint_position,9,joints,q,rr_hip,rad,joint,CENTER_SCALE_CLIP,0.0,1.0,-100.0,100.0,none,0,OLDEST_TO_NEWEST,true,REPEAT_FIRST,STRICT_INVALID,FLOAT32
demo_obs,10,joint_position,10,joints,q,rr_thigh,rad,joint,CENTER_SCALE_CLIP,0.0,1.0,-100.0,100.0,none,0,OLDEST_TO_NEWEST,true,REPEAT_FIRST,STRICT_INVALID,FLOAT32
demo_obs,11,joint_position,11,joints,q,rr_calf,rad,joint,CENTER_SCALE_CLIP,0.0,1.0,-100.0,100.0,none,0,OLDEST_TO_NEWEST,true,REPEAT_FIRST,STRICT_INVALID,FLOAT32
demo_obs,12,joint_position,12,joints,q,fl_wheel,rad,joint,CENTER_SCALE_CLIP,0.0,1.0,-100.0,100.0,none,0,OLDEST_TO_NEWEST,true,REPEAT_FIRST,STRICT_INVALID,FLOAT32
demo_obs,13,joint_position,13,joints,q,fr_wheel,rad,joint,CENTER_SCALE_CLIP,0.0,1.0,-100.0,100.0,none,0,OLDEST_TO_NEWEST,true,REPEAT_FIRST,STRICT_INVALID,FLOAT32
demo_obs,14,joint_position,14,joints,q,rl_wheel,rad,joint,CENTER_SCALE_CLIP,0.0,1.0,-100.0,100.0,none,0,OLDEST_TO_NEWEST,true,REPEAT_FIRST,STRICT_INVALID,FLOAT32
demo_obs,15,joint_position,15,joints,q,rr_wheel,rad,joint,CENTER_SCALE_CLIP,0.0,1.0,-100.0,100.0,none,0,OLDEST_TO_NEWEST,true,REPEAT_FIRST,STRICT_INVALID,FLOAT32
```

**ActionSpec（16 行，示例输出 `demo_act` 的 shape `[1,16]`；前 12 为位置，后 4 为轮速）**：

```csv
tensor_name,tensor_index,joint_name,mode,unit,scale,default,raw_clip_min,raw_clip_max,activation,kp,kd,tau_ff,limit_profile,owns,sign
demo_act,0,fl_hip,POSITION,rad,1.0,0.0,-1.0,1.0,IDENTITY,10.0,1.0,0.0,demo_leg_limit,true,1
demo_act,1,fl_thigh,POSITION,rad,1.0,0.0,-1.0,1.0,IDENTITY,10.0,1.0,0.0,demo_leg_limit,true,1
demo_act,2,fl_calf,POSITION,rad,1.0,0.0,-1.0,1.0,IDENTITY,10.0,1.0,0.0,demo_leg_limit,true,1
demo_act,3,fr_hip,POSITION,rad,1.0,0.0,-1.0,1.0,IDENTITY,10.0,1.0,0.0,demo_leg_limit,true,-1
demo_act,4,fr_thigh,POSITION,rad,1.0,0.0,-1.0,1.0,IDENTITY,10.0,1.0,0.0,demo_leg_limit,true,1
demo_act,5,fr_calf,POSITION,rad,1.0,0.0,-1.0,1.0,IDENTITY,10.0,1.0,0.0,demo_leg_limit,true,1
demo_act,6,rl_hip,POSITION,rad,1.0,0.0,-1.0,1.0,IDENTITY,10.0,1.0,0.0,demo_leg_limit,true,1
demo_act,7,rl_thigh,POSITION,rad,1.0,0.0,-1.0,1.0,IDENTITY,10.0,1.0,0.0,demo_leg_limit,true,1
demo_act,8,rl_calf,POSITION,rad,1.0,0.0,-1.0,1.0,IDENTITY,10.0,1.0,0.0,demo_leg_limit,true,1
demo_act,9,rr_hip,POSITION,rad,1.0,0.0,-1.0,1.0,IDENTITY,10.0,1.0,0.0,demo_leg_limit,true,1
demo_act,10,rr_thigh,POSITION,rad,1.0,0.0,-1.0,1.0,IDENTITY,10.0,1.0,0.0,demo_leg_limit,true,1
demo_act,11,rr_calf,POSITION,rad,1.0,0.0,-1.0,1.0,IDENTITY,10.0,1.0,0.0,demo_leg_limit,true,1
demo_act,12,fl_wheel,VELOCITY,rad/s,1.0,0.0,-1.0,1.0,IDENTITY,0.0,0.0,0.0,demo_wheel_limit,true,1
demo_act,13,fr_wheel,VELOCITY,rad/s,1.0,0.0,-1.0,1.0,IDENTITY,0.0,0.0,0.0,demo_wheel_limit,true,1
demo_act,14,rl_wheel,VELOCITY,rad/s,1.0,0.0,-1.0,1.0,IDENTITY,0.0,0.0,0.0,demo_wheel_limit,true,1
demo_act,15,rr_wheel,VELOCITY,rad/s,1.0,0.0,-1.0,1.0,IDENTITY,0.0,0.0,0.0,demo_wheel_limit,true,1
```

`runner_manifest` 引用上述两个文件 Hash，并写 `release.status=CANDIDATE`；示例没有合法 ONNX 模型和硬件签发参数，**即使结构校验 PASS 也绝不能运行真机**。完整 Manifest 在 `examples/demo16_runner_manifest.yaml`。ObsSource 的 16 个 joint.q 在这里是演示模型的所有输入，不能用来推断真实 Collie 策略只需要关节角。

**验收**：执行 `python tests/check_examples.py`，对 CSV 逐行 Schema、端口 index 连续 0..15、`joint_name` 精确 16/16、`owns_mask` 全等、`history_order/include_current`、Hash 和 sign 检查。训练侧必须再提供同一输入快照的 Golden 浮点值/逐维误差和真实 ONNX shape；目前示例只算**格式/配线 SIL PASS**，不是模型语义 PASS。

---

## B-P1-5：ControlLease 生命周期、来源竞争与动作失租

**问题**：V1.0 提到 ControlLease 但未定义 owner、seq、续租、抢占和到期后的动作处理；来源 priority 不能代替排他的运动资源占用权。

**决策**：【建议】`ControlLease` 由 Task Engine/本地获授权仲裁者签发，是**针对某个运动资源的独占控制权**；使用 `lease_id,session_id,owner_source_id,boot_id,seq,scope,ttl_ms,expires_mono_ns,priority,state`。正常进入/继续运动同时要求：**有效 Session 身份 + 有效 ControlLease + 当前 SafetyLease + HAL normal writer lease**。四种许可彼此独立，任何一个失败不能靠另一个自动续命。

**替代与代价**：直接由最高来源 priority 抢占速度可以减少状态，但会有“旧来源仍持续发包”的双控制窗口；本次不采用。Lease 增加签发/续租/撤权消息和测试成本，换来确定的所有权与失联策略。

### 替换 D2.1/D4.4/D6.5 的合同

```cpp
struct ControlLease {
    Uuid lease_id, session_id, boot_id;
    uint32_t owner_source_id; uint64_t seq; StringId scope;
    uint32_t ttl_ms; uint64_t expires_mono_ns;
    uint32_t priority; ControlLeaseState state;
};
// 授权判定：principal来自可信会话认证；client填的source_id不能自证身份。
bool control_valid(const ControlLease& l, const AuthenticatedPrincipal& who,
                   Uuid session_id, Uuid presented_lease_id,
                   ResourceScope requested_scope, TimeNs now) noexcept {
    return (l.state==GRANTED || l.state==RENEWING) &&
        l.owner_source_id==who.source_id &&
        l.session_id==session_id && l.boot_id==boot_id &&
        l.scope.contains(requested_scope) && now<l.expires_mono_ns &&
        presented_lease_id==l.lease_id;
}
// BodyVelocityRef 另外校验每source单调seq+消息TTL；ActionRequest
// 使用(request_id,payload_digest)幂等，不存在自造的ActionRequest.seq。
```

**状态及触发**：`IDLE` 无 owner；`REQUESTED` 排队/授权中不可发正常速度；`GRANTED` 持有唯一 scope 可控制；`RENEWING` 续租中仍有效直至原过期时刻（只有签发方 ACK 新 seq/expiry 后才延长）；`REVOKING` 撤权已经发出，**立刻禁止该来源新速度/新 Action**，当前动作走安全停车/阶段回退；`REVOKED` 记录撤权终态；`EXPIRED` TTL 到达/来源失联，等价于禁止新正常命令。离开 REVOKED/EXPIRED 需重新 `IDLE→REQUESTED` 申请**新 lease_id**，不能恢复旧令牌。

```mermaid
stateDiagram-v2
 [*] --> IDLE
 IDLE --> REQUESTED: 身份验证+申请资源scope
 REQUESTED --> GRANTED: 仲裁授予唯一owner+expiry
 REQUESTED --> REVOKED: 无权限/超额/更高优先申请拒绝
 GRANTED --> RENEWING: owner续租seq增加
 RENEWING --> GRANTED: 签发方ACK新expiry
 GRANTED --> REVOKING: owner主动撤销/获批准高优先级抢占
 RENEWING --> REVOKING: 主动撤销/抢占
 GRANTED --> EXPIRED: now≥expires_mono_ns/来源断联
 RENEWING --> EXPIRED: ACK前旧expiry到达
 REVOKING --> REVOKED: 已禁新cmd+停车/保护确认
 REVOKING --> EXPIRED: 旧TTL先到
 REVOKED --> IDLE: 新申请前清理记录
 EXPIRED --> IDLE: 清理旧lease与source速度
```

**Lease TTL 初值**：【建议】【未实测】`ttl_ms=500`，要求持有人在 ≤150 ms 内发起续租；对外部单调时钟不一致的来源，Gateway 只以本地接收时刻/续租签发结果确定 `expires_mono_ns`。上限和续租节奏由产品/网络压测签发。`BodyVelocityRef.ttl_ms` 另管**单条速度消息**，建议遥控 100 ms、导航 250 ms（仍待 Collie 验证），必须同时满足消息 TTL 和 ControlLease TTL；Lease 500 ms 不等于允许把 100 ms 以前的非零速度持续使用。

### 替换 D4.4 来源优先级表的关键列与 D6.5 权限矩阵

| 来源/场景 | 授权条件 | 抢占与失租结果 |
|---|---|---|
| 物理急停 / PlatformSafety | 无普通 ControlLease；硬件急停最高 | 立即绕过普通仲裁撤销运动许可，不等待 `can_exit` |
| 授权本地遥控，priority 90 | 物理操作者身份 + 独占 body_velocity lease；高优先级抢占须先撤旧租 | 旧来源新 seq 一律拒绝；停车/保护后新来源获新 lease_id |
| Task Engine，priority 60 | 对 `action_primary`/具体 overlay scope 申请并签发任务级 lease | 普通 Action 仅在租约有效时推进；失租依 Action 退出/phase fallback |
| 导航/跟随，priority 50 | Task Engine 已委派 body_velocity scope，来源 seq/消息 TTL 有效 | Lease 失效立即禁新参考；现有移动采用获批制动，不继续最后非零速度 |
| App/SDK，priority 40 | 只能经 Gateway+Task 的 Session 和 lease | 直发或重放不产生运动 |
| 未授权/调试 | 无有效 Session 或 lease | `SOURCE_UNAUTHORIZED`，记录审计 |

**撤权的原子规则**：同一 `scope` 任一时刻最多一个 `GRANTED/RENEWING` owner；高优先来源不能直接覆盖旧速度。签发方先发 `REVOKE(old_lease, new_grant_intent)`，RT 将旧 source 置无效并进入当前 Action 的可验证制动/退出，返回 `REVOKED/PROTECTIVE` ACK，之后授予新 owner；安全紧急抢占不用等这个握手。来源断联由本地 expiry 独立检测；抢占过程中若新 lease 签发失败，不恢复旧非零参考。

**动作失租的确定降级**：①四轮连续行走：禁止采纳新外部速度，采用当前 Action 签发的制动包络减到零，达不到停车窗口即升级安全；②已完成的 ONE_SHOT：保持或停车只有在支撑确认、SAFE_HOLD 有效时允许，否则 HAL_SAFE_OUTPUT；③Q2B/B2Q 等不可中断 phase：不执行危险中断或旧策略续跑，按 `fallback_by_phase` 执行经验证保护，缺该资产则 HAL 保护，不能盲目逆向回退；④动态 Balance：ControlLease 失效**不等于立即关闭稳定控制所需的力矩**，进入由 SafetyLease 授权、**独立于常规 Worker/ONNX 推理且已验证的 RT/HAL** 安全平衡/受控降能路径，未批准时标残余失稳风险并使用设备保护，且不得发新的正常用户 Action。

**验收**：在同一 `scope` 注入两个已认证来源争用、续租 seq 回退、来源失联超过 500 ms、ACTIVE 主动撤租、高优先抢占、Q2B phase 中失租、SafetyLease 同时撤销；每次测试要求**0 次两个 owner 同时有效、0 条旧来源新速度获 RT 采纳、0 次无授权普通动作接管**；事件记录旧/新 lease_id、过期本地时刻、停车/保护原因。失租处理不能直接变为旧关节目标无限保持。`python tests/init_and_lease_sil.py` 提供来源竞争、过期、续租 seq、撤权、接管和过渡失租的 SIL 状态检查；设备制动时长仍需 HIL。

# Part C：一致性矩阵

**读法**：列出的消息字段、单位和默认参数是 V1.1 的**唯一规范**；凡 V1.0 表格、C++ 片段、Mermaid 与本表冲突，按本表和文件 `SCHEMA_CANON.md`/`HAL_CONTRACT.md` 替换。物理数值均标注为【建议】，没有 Collie 实机 WCET 或硬件签名。

| 规范对象 | 唯一字段/结构或数值 | 唯一权威位置 | 受影响原章节/检查 |
|---|---|---|---|
| `ActionRequest` | `header{request_id,session_id,source_id,issued_utc_ns,timeout_ms,payload_digest},action_id,validated_params,preempt_mode,control_lease_id`；时间 ms 仅相对请求 | `proto/collie_mc_v11.proto` + `SCHEMA_CANON.md` §2 | D4.4、D6.1/D6.2/D6.4 |
| `BodyVelocityRef` | `session_id,control_lease_id,source_id,seq,stamp_robot_ns,ttl_ms,frame_id,vx_mps,vy_mps,wz_radps`；m/s,rad/s，过期不续旧速度 | proto + Canon §2 | D4.4、D6.1/D6.2/D6.5 |
| `MotionStatus` | 32 字段（四 ID、seq/epoch/时刻、阶段/形态、active 组合、速度、反馈/推理年龄、安全/故障、lease、HAL ack/拒收、版本） | proto `message MotionStatus` + Canon §2 | D4.6 与 D6.2 必须同源生成；D10.1 日志镜像 |
| `JointTargetArray` | `boot_id,action_epoch,tick_id,snapshot_seq,deadline_ns,joint_count,joints[name,index,mode,q_rad,dq_radps,tau_nm,kp,kd,enabled]`；RT 逻辑输出 | proto + Canon §2 | D3.2、D5.6、D6.1、D9.5 |
| `RobotStateSnapshot` | 保留 V1.0 D5.2，新增 `snapshot_seq`；`snapshot_robot_time_ns` 为 monotonic ns，`snapshot_seq==tick_id`（同一次 RT 赋值） | D5.2 + Canon §2 | D3.2/D3.5、D5.2、D11.4 |
| `ExitDecision` | `kind,reason_code,snapshot_seq,valid_until_ns,retry_not_before_ns`；sealed 外壳 `boot_id/epoch/runner_instance_id/seal_seq/snapshot_stamp_ns` | proto + 本文 B-P0-1 | D2.3、D3.1/D3.2/D3.5、D4.5 |
| `RunnerManifest` | `runner{execution_kind,behavior_role,class_id,backend_id,abi_version,period_ms,worker_budget_ms}`、asset/spec/guards/release；`entry/exit/completion.max_duration_ms` | `schemas/runner_manifest.schema.json` + Canon §4 | D3.3、D4.1、D9.3–D9.5 |
| `ActionGraph` | 根 `schema_version,nodes,edges`；nodes **仅** Action；edge `max_duration_ms`，安全出口不入图 | `schemas/action_graph.schema.json` + `examples/action_graph.yaml` | D4.2、D9.6 |
| `release.status` | `DISABLED/CANDIDATE/APPROVED` | RunnerManifest schema / 签名包 | D4.1、D9.3/D9.4、D7.5 F08 |
| `runtime.asset_state` | `UNLOADED/LOADING/AVAILABLE/ACTIVE/BROKEN` | Registry runtime enum / Canon §4 | D4.1、D7.5 F08、D9.7 |
| `ControlLease` | `lease_id,session_id,boot_id,owner_source_id,seq,scope,ttl_ms,expires_mono_ns,priority,state`；独立于 Session/SafetyLease | proto + B-P1-5 | D2.1、D4.4、D6.5、D7.5 |
| `HalCommand/Status` | writer/token/seq/epoch/deadline/CRC、每关节模式、异步 prepare 事务与 ack/reject/watchdog/fault | `HAL_CONTRACT.md` §1–4、§2.2 | 新 D6.8、D1/D5/D7/D8 |
| Runner 推理 | **100 Hz = 10 ms** 周期【建议】 | D8.1/D8.3 | D3.1、D5.7、D8.1 |
| RT 发布 | **200 Hz = 5 ms** 周期【建议】 | D8.1/D8.3 | D4.5、D5.7、D6.1、D8.1 |
| Safety 续租 | **100 Hz = 10 ms**，Lease **30 ms**【建议】 | B-P1-2 + D7.4 | D2.4、D7.4、D8.1 |
| HAL watchdog | 有效命令最大间隔 **15 ms**【待定】；不保持旧正常命令 | `HAL_CONTRACT.md` §3 | D1.4、D6.8、D8.1、D11 |
| RT 5 ms 计算总预算 | **2.1 ms**【建议】；剩余 2.9 ms | D8.3 表 D8-2 | D5.7、D8.1/D8.3 |
| Worker 10 ms 计算总预算 | **7.6 ms**【建议】；剩余 2.4 ms | D8.3 表及 Canon RunnerManifest 校验 | D3.1、D5.7、D9.3 |
| 黑匣子 ring | **128 MiB**（`134217728 bytes`）【建议】，**30+10 s**，`recorded_max_bytes_per_s≤2.8 MiB/s`（预留16 MiB） | Canon §6 | D8.4、D10.1、D13 Q11 |
| ObsSpec / ActionSpec | CSV 21/16 列、公式/历史/缺失/一次方向转换；完整 16 joint 示例 | `schemas/*spec.row.schema.json` + `examples/demo16_*.csv` + Canon §5 | D5.3/D5.5、D9.5 |

**跨文档一致性门禁（D11.4 可复制文本）**：`protoc`/schema 生成功能和文档例子属于同一 PR；CI 对活动 `proto/、schemas/、examples/、runner/config/、docs/V1.1` 执行 `schema validate`、完整示例导入、禁止旧 Graph 根字段、禁止旧请求截止别名、只允许 128 MiB 默认 ring，以及所有枚举/单位/字段的差异检查；禁止在 `runner` 对外绕过 FactoryRegistry 直接用 class ID 猜 backend。**V1.0 存档可保留原文，但不得被当作 V1.1 活动配置/代码示例生成目标。**

# Part D：剩余待定与评审问题

## D.1 必须由事实关闭的七项【待定】

| 待定项 | 关闭办法（必须交付的证据） | 责任方 | 阻断什么 | 不能替代的证据 |
|---|---|---|---|---|
| **Collie 关节拓扑、方向、零点和限位** | RobotDescription 版本化关节表、机械/电控验收报告、每关节方向往返映射和限位签字；16 关节演示不算 | 结构/电控/运控 | 真实 `ActionSpec/JointMux/HAL` 驱动以及所有运动上机 | T1 或演示机器的关节列表 |
| **双足支撑机制和重心域** | 确认静态锁止或动态平衡；支撑传感器覆盖与失效模式、形态判定状态图、可重复 HIL/支架实验 | 机械/运控/安全 | BalanceRunner、Q2B/B2Q、Recovery、SAFE_HOLD 在双足姿态使用 | 仅靠 IMU 能站住一次 |
| **HAL 能力与硬件独立保护** | `HAL_CONTRACT` 设备能力表；owner/token/ack、控制模式、独立 watchdog、断总线、电气安全输出逐项 HIL PASS | HAL/固件/电气 | 单写者安全声明、设备实机运动、模式切换 | 软件模拟器 SIL 通过 |
| **Q2B/B2Q 动作资产** | 每个 phase 的模式计划、支撑/净空判据、完成包络、fallback、轨迹/模型 Hash、Golden 和失稳试验 | 运控算法/机械/测试 | 变形 Action 放开、双足串联路径 | T1 过渡图或线性关节插值 |
| **目标平台 WCET、热/IRQ 边界** | 工控 OS/SoC 固定版本；RT/Worker/Safety 的 worst observed + 负载上界、优先级/隔核、trace 归档；校核 5/10/30/15ms 合同 | 系统/性能/实时控制 | RT/Safety/HAL 时序量产结论、持续开放运行 | 单次轻载平均延迟或 p99 |
| **适用的功能安全/认证路径** | 产品场景危险分析、标准适用性结论、功能安全概念、所需 PL/SIL 或非适用的书面决策 | 产品安全/合规 | “已符合安全标准”声明、量产/公开运行 | Guard/Lease/看门狗软件实现 |
| **密钥与签发管理** | 设备身份根、发布签名、公钥轮换、撤权/回滚策略、工厂/现场注入流程、泄露响应演练 | 平台安全/安全运营 | OTA/正式 Release APPROVED、生产部署 | 仅用 SHA256 或 CRC |

## D.2 评审会必须回答的十个问题

1. **冷启动的姿态与支撑完全未知时，HAL 具体执行何种电气输出？** 担任签收的电气负责人能否用电流/使能/制动测试数据证明不是旧位置保持？
2. **哪个独立硬件计时器在 `mc_rt` 被 SIGKILL 后停止继续执行正常指令？** 从最后一次 accepted 命令到设备安全输出的实测最大时间是多少？
3. **HAL 怎样在系统权限层阻止第二 writer？** 是内核设备节点独占、SO_PEERCRED 受信代理，还是仅仅一个可伪造的 writer_id？
4. **Epoch 准备成功但首条新 Epoch 命令被拒收时，谁掌握已经发生的物理提交事实？** 是否能在不回旧策略的条件下确定进入保护？
5. **每个 Runner 的 `can_exit` 判据与 Snapshot 版本如何对应？** Worker 延迟 50 ms 时有无任何 RT 同步 IPC、旧 READY 误提交或缓存 ABA？
6. **四轮 RL 与四轮经典控制在 FactoryRegistry 是否会得到完全不同且唯一的 class/backend？** 一个 ActionManifest 是否能由校验器直接拒绝歧义？
7. **ModeTransition 对每个承重关节的实际扭矩连续性靠什么反馈证明？** Q2B/B2Q 哪些 phase 会改变模式，HAL 是否确认这一模式对？
8. **Safety 独立核在热节流与 IRQ 冲击下的最坏续租间隔是多少？** 30 ms TTL 内给了多少可测调度裕量、误停车与早撤权如何区分？
9. **ControlLease 到期恰好发生在动态双足支撑转移中时，哪一个已经签发的保护控制继续保持稳定？** 若没有资产，是否明确锁死该 Action？
10. **完整每拍日志在所有并发 Runner 下能否满足 30+10 s 且总速率 ≤2.8 MiB/s？** 真实模型输入量、日志对齐/索引开销是否已按 release 逐个计算，签发者是谁？

**决议门槛**：任一问题回答为“没有设备/模型/试验可核实证据”，应明确 `OPEN`、指定 owner 和阻断的 Action/阶段；允许继续做纯软件编码，但不能用“技术方案合理”替代上机签收。

# Part E：V1.1 自评

## E.1 与 V1.0 相比的变化及未消除的问题

| 维度 | 修订前缺口 | V1.1 完成的**软件交付** | 仍然缺少的事实/测试 |
|---|---|---|---|
| RT 无阻塞 | can_exit 时序同步歧义 | Worker sealed + 5ms RT 仅读；含时间/序号/Epoch/REFUSE 锁存；50ms 挂死 SIL | Collie 实时核上完整 5ms trace/WCET |
| 启动安全 | UNKNOWN 用 SAFE_HOLD 隐式接管 | INIT/UNKNOWN 状态机、禁 Action 白名单、复位路径、默认 disabled | HAL 实际低能量输出及支撑识别 HIL |
| HAL 合同 | 无 ACK/拒收/撤权/双写流程 | 新 D6.8、状态机、6+ 注入清单、可运行 SIL 合同测试 | 固件/HAL 能力实现与电机独立 watchdog 测试 |
| 跨文档 schema | 重名字段、资产状态和容量冲突 | proto+JSON Schema、双层资产状态、Graph nodes、128MiB 容量、样例 CI | 旧服务/客户端真实迁移、现场哈希/Golden |
| Runner 选择 | 类名在两条维度混用 | 二维矩阵和禁止模糊匹配工厂 | 全部 Runner 后端实现/ABI 性能测试 |
| Safety 排程 | Safety FIFO88 低于 RT | S0 隔离 + FIFO92，续租失租与误停目标 | 平台核数、热/IRQ 条件和实际失租曲线 |
| 控制模式 | mode 位和 gain 变化无 ramp | ModeTransition状态机、变化率包络和 HAL ack 门控 | 每个机型模式/力矩关系和相位 HIL |
| 资产逐维 | transform/history/sign 未合同化 | 16×16 完整结构示例与格式测试 | 真正模型 tensor/训练端 Golden/电机方向验证 |
| 控制来源 | ControlLease 无生命周期 | 7 状态资源租约、抢占、失联/过渡失租处理 | Task Engine 与物理遥控授权落地 |

### E.2 按原任务书 rubric 的自评分（自评，非外部验收）

| 维度 | 满分 | V1.1 自评 | 理由及扣分 |
|---|---:|---:|---|
| 完整性（D0–D16） | 15 | **14** | 原结构保留且 9 处修正，局部替换需集成至工程仓库 |
| 决策明确 | 15 | **14** | 九项均选定默认，硬件保护输出不能代设备做决定 |
| 接口可实施 | 15 | **13** | proto/JSON Schema/字段时效和拒收明确；真实 HAL 模式能力未交付 |
| 安全 | 15 | **12** | INIT 和独立 HAL 合同闭环到软件；电气和动态失稳验证未完成 |
| 实时与并发 | 10 | **7** | 5/10/30/15ms 合同、隔核和 jitter 目标清楚，但 WCET 未测 |
| 可测试 | 10 | **8** | SIL 可运行且含六种 HAL 注入合同；目标 HIL/实机证据缺失 |
| 可运维 | 5 | **4** | blackbox 预算及 HAL/Lease/ExitDecision 观测点明确；数据规模待测 |
| 一致性 | 5 | **4** | 唯一 schema 已定义，落入真实工程生成代码和 V1.0 存档同步检查待实施 |
| 证据使用 | 5 | **5** | T1 仅作为架构参考，虚构 16 关节明示非 Collie |
| 可读性 | 5 | **5** | 修订位置、责任、阻断条件和测试方法可直接用于编码拆分 |
| **合计** | **100** | **86** | **可启动软件编码；尚不能据此开放真实运动上机** |

## E.3 验收结果与工程结论

已执行的纯软件检查（本交付包）：`python tests/check_examples.py` **12/12 PASS**、`python tests/hal_contract_sil.py` **9/9 PASS**、`python tests/init_and_lease_sil.py` **11/11 PASS**、`python tests/check_doc_contracts.py` **4/4 PASS**，共 **36/36**。它们证明样例 Schema/维度/基本状态与 HAL 合同模拟器行为满足 V1.1 约定，**没有证明** Linux RT 抢占、HAL MCU、驱动器失联、负载模式切换、双足支撑和实体安全。

**明确结论**：

- **可进入编码**：YES。可以直接拆 `ExitDecision` 封存与 RT 消费、FactoryRegistry 双维表、proto/schema 生成、ControlLease、ModeTransition/OutputGuard、HAL 合同代理和 SIL 注入任务；禁止把示例参数作为真机策略。
- **仍需评审**：YES。接口 ABI/版本、HAL 独立 watchdog 与 writer token、未知支撑电气输出、ModeTransition 包络、Safety 资源隔离、产品风险等级需要各责任方签收，列入 D14/D15 阶段门。
- **不可上机**：YES。任何真实正常运动、Q2B/B2Q、动态双足与 Recovery 均未通过 HAL HIL/物理支撑/真实模型 Golden/实时截止/安全评审，**不能**以本稿或 SIL PASS 解锁。

**编码交付门**：P0-1~4 的接口和测试纳入同一 PR、CI 通过、旧字段在活动代码配置中零命中，才批准 V1.1 代码合入；**上机门**独立执行 HAL-01..08 真实设备试验与 D11 风险等级签收，缺一阻断。不存在“自动认为上机安全”的状态。

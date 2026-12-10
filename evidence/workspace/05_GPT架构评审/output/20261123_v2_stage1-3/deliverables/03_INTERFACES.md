# 第3篇 接口：产品单一外部 API 与 MC 内部合同

> **本篇是接口字段唯一编辑位置**。第4–17章只引用 E/I ID；本文不增加 Stage 1 以外的 Topic、Service、IPC 或概念。产品 E01–E14 由产品架构与正式 `robot_msgs` 定义，内部 I01–I30 由冻结的 Stage 1、V1.3 `proto/schema/HAL Contract` 定义。尚未拿到签发的产品实际 IDL 的字段，均标明【产品拟定/待签发】，不能当作已经部署的 SDK 字段。

> **版本固定**：GitHub `bgzou/motion-runner-arch-review-20261122`，commit `a93d5897055d7db2cf54af33415ef06b7d5989b3`；本地输入 `00_OUTLINE_AND_MAP_v2.md`、`01_OVERVIEW.md` 和已通过的第7/11章。仓库 `architecture/architecture-design.md`、`architecture/task-engine-and-state-machine.md`、`architecture/security-module-architecture.md` 是产品接口语义的对照输入。

> **运行参数【设计】**：策略/Worker **50 Hz/20 ms**，Worker 预算 **15 ms/20 ms**，RT **200 Hz/5 ms**，默认 ZOH（非插值），候选/退出决策时效上限 **25 ms**；Safety **100 Hz**、SafetyLease **30 ms**，HAL 设备 watchdog **15 ms 建议待验证**；设备本地 1 kHz 是目标而非已证实能力。T1 100 Hz 仅是对照事实。

## 第18章 产品接口总览与兼容 Adapter


### 18.1 E01–E14 产品接口总矩阵

| E ID | 产品唯一 Topic/Service | 类型 | 方向 | Adapter/归属 | 频率/超时 | 失败 | 来源等级 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| [E01](#e01) | /robot/mc/set_action | Service | task_engine → MC | Gateway.ProductApiAdapter→PolicyManager | RPC事件；`timeout_ms`按产品合同 | 空 source/未知 ID/门控失败→拒绝；受理≠完成 | 【SDK 原文对标消息】+【产品接口拟定】 |
| [E02](#e02) | /robot/mc/get_action | Service | Task/HMI ← MC | Gateway.ProductStatePublisher | RPC按需；返回最新状态年龄 | 状态过期→NOT_READY/UNKNOWN，不造正常 | 【SDK 原文对标消息】+【产品接口拟定】 |
| [E03](#e03) | /robot/mc/set_input_source | Service | task_engine/技能执行器/RC → MC | Gateway.InputSourceAdapter | RPC事件；优先级0–100，静默默认1000ms | 无权/非法操作拒绝；超时移除源并撤内部权 | 【SDK 原文对标】+【产品接口拟定】 |
| [E04](#e04) | /robot/mc/get_current_input_source | Service | 外部 → MC → 外部 | Gateway.InputSourceAdapter | RPC按需 | 过期/源不存在→明确 NONE/UNKNOWN | 【SDK 原文对标】+【产品接口拟定】 |
| [E05](#e05) | /robot/mc/locomotion/velocity | Topic | Nav/RC/跟随 → MC | Gateway.VelocityAdapter→RT | Topic，建议≥10Hz；指令有自己的 TTL | 无当前源权/过期/seq倒退丢弃并制动 | 【SDK 原文对标】+【产品接口拟定】 |
| [E06](#e06) | /robot/mc/common/state | Topic | MC → task_engine/HMI/平台 Safety | Gateway.ProductStatePublisher | Topic 50Hz；过期标UNKNOWN | 缺状态发布 UNKNOWN/valid；不默认 switch_ready | 【依产品架构拟定字段】；50 Hz 为 T1 对标并作为 Collie 设计目标 |
| [E07](#e07) | /robot/mc/set_preset_motion | Service | Task/HMI → MC | Gateway.ProductApiAdapter→PolicyManager | RPC事件；启动/取消有内部deadline | mask冲突/主动作未稳定/未开放→拒绝 | 【SDK 原文对标】+【产品接口拟定】 |
| [E08](#e08) | /robot/mc/set_motion | Service | Task/HMI → MC | Gateway.ProductApiAdapter→PolicyManager | RPC事件；异步预加载，完成看状态 | 类型/资产/发布不匹配→拒绝，不模糊猜算法 | 【SDK 原文对标】+【产品接口拟定】 |
| [E09](#e09) | /robot/system/state | Topic | state_machine → MC/平台 | Gateway.SystemGateAdapter | Topic，事件+约1Hz心跳【依A拟定】 | NOT_READY/过期禁止新动作及正常运动准入 | 【产品系统章节拟定】IF-TS-05 |
| [E10](#e10) | /robot/safety/trigger_estop | Service | App/RC/SDK → platform Safety | platform Safety（不是 MC API） | Service事件；受理不等于迁移完成 | 认证/幂等，任何保护不等待回包 | 【本产品新造】IF-SEC-01 |
| [E11](#e11) | /robot/safety/release_estop | Service | App/人工确认 → platform Safety | platform Safety（不是 MC API） | Service事件；人工确认，不自动恢复 | 缺人工确认拒绝；仍需 INIT/自检 | 【本产品新造】IF-SEC-02 |
| [E12](#e12) | /robot/system/migrate | Service | platform Safety/运维 → state_machine | state_machine（不是 MC API） | Service事件；异步确认通过E09 | 非法迁移拒绝；受理≠成功 | 【产品系统章节拟定】IF-TS-06 |
| [E13](#e13) | /robot/mc/set_safety_limit | Service | platform Safety → MC | Gateway.SafetyAdapter→mc_safety | Service事件 | 越权放宽拒绝；不替代E_STOP | 【本产品新造】IF-SEC-06 |
| [E14](#e14) | /robot/safety/status | Topic | platform Safety → MC/Task | Gateway.SafetyAdapter | Topic事件+1Hz心跳【依A拟定】 | 失联按本地安全门控保护，不自解锁 | 【本产品新造】IF-SEC-03 |

**名称权威**：`/robot/...` 为产品 canonical external API。`ActionRequest/SetBehavior`、`BodyVelocityRef`、`ControlLease`、`MotionStatus` 是 MC 内部对象；任何对外 SDK 不得直接调用 I01/I02/I03/I05/I22。E10/E11/E12 属于平台安全与系统状态机，列入矩阵是为了说明消费与权威，不意味着这些 Service 由 `mc_gateway` 实现。

### 18.2 E→I Crosswalk（仅映射，不复制数据结构）

| E ID | 产品接口 | 产品语义→内部唯一连接 | 错误/不确定处置 |
| --- | --- | --- | --- |
| E01 | /robot/mc/set_action | I01 → I07/I08 → I09；动作结果由 I22/I23 回填 | 空 source/未知 ID/门控失败→拒绝；受理≠完成 |
| E02 | /robot/mc/get_action | I22 + 产品动作反向映射；历史关联来自 I01 的 ActionExecution | 状态过期→NOT_READY/UNKNOWN，不造正常 |
| E03 | /robot/mc/set_input_source | I30 → 内部 I05 资源授权；不直接投递 I02/I03 | 无权/非法操作拒绝；超时移除源并撤内部权 |
| E04 | /robot/mc/get_current_input_source | 查询 I30；I05 只用于诊断，不能取代产品源 | 过期/源不存在→明确 NONE/UNKNOWN |
| E05 | /robot/mc/locomotion/velocity | I30 + I05 检查 → Nav/Follow I02 或 RC I03 | 无当前源权/过期/seq倒退丢弃并制动 |
| E06 | /robot/mc/common/state | I22 + I30 + task_engine/状态估计来源 → E06 单一产品状态 | 缺状态发布 UNKNOWN/valid；不默认 switch_ready |
| E07 | /robot/mc/set_preset_motion | I01 → I07/I08 → I09；最终由 Worker I12 和 RT I18 | mask冲突/主动作未稳定/未开放→拒绝 |
| E08 | /robot/mc/set_motion | PRELOAD: I07/I08；EXECUTION: I01/I09 + I12 | 类型/资产/发布不匹配→拒绝，不模糊猜算法 |
| E09 | /robot/system/state | I29 Gateway/SystemGate 镜像；RT 每拍复核 | NOT_READY/过期禁止新动作及正常运动准入 |
| E10 | /robot/safety/trigger_estop | platform Safety → E12 → E09；本地反射 I06，物理 I21 独立 | 认证/幂等，任何保护不等待回包 |
| E11 | /robot/safety/release_estop | 人工确认 → E12 → E09 → I29；MC 重新准入 | 缺人工确认拒绝；仍需 INIT/自检 |
| E12 | /robot/system/migrate | state_machine 受理 → E09，MC 消费 I29 | 非法迁移拒绝；受理≠成功 |
| E13 | /robot/mc/set_safety_limit | Gateway SafetyAdapter → I06；系统门由 I29 独立检查 | 越权放宽拒绝；不替代E_STOP |
| E14 | /robot/safety/status | Gateway SafetyAdapter → I06/I29（只读事实投影） | 失联按本地安全门控保护，不自解锁 |

**入口分流不可改变**：来自 `task_engine` 的 E01/E07/E08 经 ProductApiAdapter→PolicyManager；E03 交 InputSourceAdapter，E05 的 Nav/Follow 和授权 RC 经 VelocityAdapter→RT。E02/E06 是产品状态回读；平台 E09/E10/E11/E12 由系统域拥有。

### 18.3 产品字段与校验：每个 E 接口只在这里定义一次

<a id="e01"></a>
**E01 — `/robot/mc/set_action`（Service）**

| 字段/产品语义 | 入口检查 | 失败及权限边界 | 权威源/证据 |
| --- | --- | --- | --- |
| SetMcAction: header；source；command.action.value（产品 McAction 数值）；action_desc；响应 CommonTaskResponse（task_id、受理 state）。产品外层 timeout 若无此字段，则由 Gateway 的有界请求策略确定；不能虚构产品 timeout_ms。 | SystemGate、Session、兼容 McAction 唯一映射、Graph、Release、内部 ControlLease | 空 source/未知 ID/门控失败→拒绝；受理≠完成 | 【SDK 原文对标消息】+【产品接口拟定】 |

<a id="e02"></a>
**E02 — `/robot/mc/get_action`（Service）**

| 字段/产品语义 | 入口检查 | 失败及权限边界 | 权威源/证据 |
| --- | --- | --- | --- |
| GetMcAction: header → info（current_action、source、status、switch_ready）；status 兼容 0=IDLE、100=RUNNING、200=TRANSITION（产品/T1 参考，不等于已稳定）。 | 权限、I22 新鲜度、外部反向 McAction 映射唯一性 | 状态过期→NOT_READY/UNKNOWN，不造正常 | 【SDK 原文对标消息】+【产品接口拟定】 |

<a id="e03"></a>
**E03 — `/robot/mc/set_input_source`（Service）**

| 字段/产品语义 | 入口检查 | 失败及权限边界 | 权威源/证据 |
| --- | --- | --- | --- |
| SetMcInputSource: header；action（ADD/MODIFY/DELETE/DISABLE/ENABLE）；input_source（name、priority 0–100、timeout 默认 1000 ms）；响应 header/task_id/state。 | 身份与允许的来源、操作状态、优先级范围、续租依据；与 I05 分离 | 无权/非法操作拒绝；超时移除源并撤内部权 | 【SDK 原文对标】+【产品接口拟定】 |

<a id="e04"></a>
**E04 — `/robot/mc/get_current_input_source`（Service）**

| 字段/产品语义 | 入口检查 | 失败及权限边界 | 权威源/证据 |
| --- | --- | --- | --- |
| GetCurrentInputSource: header → response、input_source；应明确 NONE、UNKNOWN 和状态年龄的产品映射（待 IDL 冻结）。 | 查询者权限、I30 的来源时效，不能以 I05 owner 代替产品源 | 过期/源不存在→明确 NONE/UNKNOWN | 【SDK 原文对标】+【产品接口拟定】 |

<a id="e05"></a>
**E05 — `/robot/mc/locomotion/velocity`（Topic）**

| 字段/产品语义 | 入口检查 | 失败及权限边界 | 权威源/证据 |
| --- | --- | --- | --- |
| LocomotionVelocity: source；forward_velocity、lateral_velocity（m/s）；angular_velocity（rad/s）；pitch_velocity；level。产品原文未保证包含 seq/ttl/session/lease；内部 I02/I03 的相关元数据由可信 Adapter 从已认证会话、接收序号和策略配置形成并审计，不能伪称外部消息自带。 | 来源当前有效且已登记、SystemGate、产品源 seq/本地接收次序、I05、速度有限性/坐标/单包 TTL | 无当前源权/过期/seq倒退丢弃并制动 | 【SDK 原文对标】+【产品接口拟定】 |

<a id="e06"></a>
**E06 — `/robot/mc/common/state`（Topic）**

| 字段/产品语义 | 入口检查 | 失败及权限边界 | 权威源/证据 |
| --- | --- | --- | --- |
| McCommonState: header、input_source、action_info、form_state、fsm_state、posture、is_moving、is_fallen、lift_state、task_info、held_state、runtime_model、motion_status；具体字段与 I22 的归属及证据见本章 18.5 的唯一映射表。 | I22/I30 来源鲜度和有效性、产品编码表、外部字段来源可信度 | 缺状态发布 UNKNOWN/valid；不默认 switch_ready | 【依产品架构拟定字段】；50 Hz 为 T1 对标并作为 Collie 设计目标 |

<a id="e07"></a>
**E07 — `/robot/mc/set_preset_motion`（Service）**

| 字段/产品语义 | 入口检查 | 失败及权限边界 | 权威源/证据 |
| --- | --- | --- | --- |
| SetMcPresetMotion: header、source、area（产品位掩码，如左右手/头/腰）、motion、interrupt、ani_path；响应 task_id/state。area 的枚举仅是产品兼容合同，实际关节 owns_mask 由 Manifest 冻结。 | Task 来源、Overlay slot、关节所有权互斥、主动作状态、Release | mask冲突/主动作未稳定/未开放→拒绝 | 【SDK 原文对标】+【产品接口拟定】 |

<a id="e08"></a>
**E08 — `/robot/mc/set_motion`（Service）**

| 字段/产品语义 | 入口检查 | 失败及权限边界 | 权威源/证据 |
| --- | --- | --- | --- |
| SetMcMotion: header、source、type、motion、model、resource、interrupt、operation（PRELOAD/EXECUTION）；响应 task_id/state。模型类型与实际 RunnerKind 的关系必须由 Registry 精确判定，不靠字符串猜。 | Task 来源、PRELOAD/EXECUTION 合法次序、模型/轨迹 SHA、Graph、Release | 类型/资产/发布不匹配→拒绝，不模糊猜算法 | 【SDK 原文对标】+【产品接口拟定】 |

<a id="e09"></a>
**E09 — `/robot/system/state`（Topic）**

| 字段/产品语义 | 入口检查 | 失败及权限边界 | 权威源/证据 |
| --- | --- | --- | --- |
| SystemState: header、cur_state、cur_status、next_state（仅迁移中有效）；SystemState/E_STOP 的唯一生产者是 state_machine。心跳和事件时效需由产品签发。 | state_machine 身份、事件顺序、心跳时效；失效按 NOT_READY | NOT_READY/过期禁止新动作及正常运动准入 | 【产品系统章节拟定】IF-TS-05 |

<a id="e10"></a>
**E10 — `/robot/safety/trigger_estop`（Service）**

| 字段/产品语义 | 入口检查 | 失败及权限边界 | 权威源/证据 |
| --- | --- | --- | --- |
| TriggerEStop: source/token（非空）、请求幂等身份、受理结果；E_STOP 是否真正到达只看 E09，不以 RPC 返回成功代替。 | 授权与幂等，硬急停及 MC 本地保护不能等待受理 | 认证/幂等，任何保护不等待回包 | 【本产品新造】IF-SEC-01 |

<a id="e11"></a>
**E11 — `/robot/safety/release_estop`（Service）**

| 字段/产品语义 | 入口检查 | 失败及权限边界 | 权威源/证据 |
| --- | --- | --- | --- |
| ReleaseEStop: 人工确认与授权来源；平台安全服务受理后依 E12 请求状态迁移；重启 MC 自检重新进入 INIT，不自动恢复动作。 | 人工确认与白名单迁移许可，硬件急停物理复位另判 | 缺人工确认拒绝；仍需 INIT/自检 | 【本产品新造】IF-SEC-02 |

<a id="e12"></a>
**E12 — `/robot/system/migrate`（Service）**

| 字段/产品语义 | 入口检查 | 失败及权限边界 | 权威源/证据 |
| --- | --- | --- | --- |
| SystemMigrate: header、目标系统态（含 E_STOP/STANDBY）与授权上下文；返回受理结果；状态落地只看 E09。 | 迁移白名单/身份，响应只说明受理 | 非法迁移拒绝；受理≠成功 | 【产品系统章节拟定】IF-TS-06 |

<a id="e13"></a>
**E13 — `/robot/mc/set_safety_limit`（Service）**

| 字段/产品语义 | 入口检查 | 失败及权限边界 | 权威源/证据 |
| --- | --- | --- | --- |
| SetSafetyLimit: 经身份验证的安全限制/档位、版本和有效期（实际消息布局待产品 IDL 签发）；只允许按权限收紧；不是重设全局 SystemState。 | 平台 Safety 鉴权、限制只收紧、版本顺序和 TTL | 越权放宽拒绝；不替代E_STOP | 【本产品新造】IF-SEC-06 |

<a id="e14"></a>
**E14 — `/robot/safety/status`（Topic）**

| 字段/产品语义 | 入口检查 | 失败及权限边界 | 权威源/证据 |
| --- | --- | --- | --- |
| SafetyStatus: 平台安全等级/事实、时间与有效性（具体 IDL 待产品签发）；不是第二个 E_STOP 事实源。 | 安全事实签名来源、状态年龄和单调顺序 | 失联按本地安全门控保护，不自解锁 | 【本产品新造】IF-SEC-03 |


### 18.4 输入源与内部 ControlLease 的分层合同

**两条 Lease 都存在，但控制对象不同，不能被一个 expires 字段合并。** 产品输入源表与 MC 资源独占两类授权各自失效。

| 属性 | InputSourceLease（E03→I30） | ControlLease（I05） | 单帧速度消息（E05→I02/I03） |
| --- | --- | --- | --- |
| 授权对象 | 产品 source 的当前持权资格与优先级 | MC 运动资源 scope 的排他 owner | 一条速度参考在输入缓冲中的有效期 |
| 谁持有 | InputSourceAdapter；RT 只读镜像 | ControlLeaseArbiter；RT 只读镜像 | VelocityAdapter/RT 来源最新值 |
| 周期/时效 | 默认静默 1000 ms；经**合法且有效**速度帧喂狗 | 默认 TTL 500 ms；续租间隔≤150 ms【设计】 | 按来源策略配置的短 TTL，绝不把 1000 ms 作为速度保持期 |
| 抢占及取消 | ADD/MODIFY/DELETE/DISABLE/ENABLE；优先级 0–100、等优先级先到先用 | scope 内先撤旧 owner/停车或保护确认再授新 | seq 倒退、过期或 source 不符即丢弃 |
| 失效 | 当前 source 被撤/降序；必须通知内部撤租路径 | RT 立即停止继续使用该 owner 的新参考和动作 | 提前制动；产品 source 可能尚显示已登记 |
| 典型反例 | E03 ADD 成功 ≠ I05 GRANTED | I05 GRANTED ≠ SafetyLease / HAL writer | 上一帧还在 E03 有效期内 ≠ 当前速度有效 |

**具体时间例子【设计】**：E05 静默 300 ms 后，产品 source 仍在默认 1000 ms 窗口内；但单帧速度 TTL 已超限，或者 I05 未得到有效续租而先失权，RT 必须制动，而不是等产品源到 1000 ms 才停止。新的来源抢占时还需 I05 明确撤权与停车/保护窗口，不能只有优先级数字。

### 18.5 McCommonState ↔ MotionStatus：唯一产品状态字段映射

**对外唯一 canonical**：E06 `McCommonState`，发布者 `ProductStatePublisher`，50 Hz【设计】。I22 `MotionStatus` 完全是 MC 内部视图；`posture/lift_state/held_state` 等产品派生字段不自动扩写到 I22 的 proto。实际 `robot_msgs` 是否提供 valid/optional 与 UNKNOWN 枚举待产品签发；无法表达无效时先阻断不可靠状态发布，而不是伪造数值。

| McCommonState 字段 | I22 或其他内部来源 | 事实生产者/权威 | 是否必需（拟定） | 字段证据 | 缺失/失败 |
| --- | --- | --- | --- | --- | --- |
| header.stamp/seq | I22 stamp_robot_ns/seq/boot_id | Gateway ProductStatePublisher + RobotClock | 必需 | 【依A拟定】+【本章新造时基映射】 | 无时钟映射→状态无效/不发布伪新值 |
| input_source.name/priority/timeout | I30 product source mirror；I22 control_lease 是另一字段 | InputSourceAdapter（product source表） | 必需，可为 NONE | 【依A拟定】；source/pri/1000ms语义对标SDK | 不可读→UNKNOWN；不使用内部 ControlLease 冒充 |
| action_info.current_action | I22 current_action→外部 McAction 值 | PolicyManager/RT；McActionMap 对外反向映射 | 必需；未知可 UNKNOWN | 【SDK原文枚举对标】+【本章新造映射表】 | 无唯一映射→UNKNOWN/错误；不得猜数字 |
| action_info.source | I22 source_id/session_id→产品 source | Gateway Session/PolicyManager | 必需；缺失 UNKNOWN | 【依A拟定】 | 无法关联来源→UNKNOWN |
| action_info.status | I22 phase→产品 0/100/200 兼容码 | RT SwitchCoordinator/Gateway 状态聚合 | 必需 | 【SDK原文对标状态值】+【本章新造翻译】 | 100=RUNNING 不代表动作完成；状态过期 UNKNOWN |
| action_info.switch_ready | I22 switch_ready | RT 稳定窗+退出判据+Safety+当前 Epoch | 必需 | 【依A拟定】 | P0未修时不得为危险切换发布可信 READY |
| form_state | I22 form | RT/姿态与接触估计器（经认证的 form） | 必需；允许 UNKNOWN | 【依A拟定】；生产者【本章规划】 | UNKNOWN 禁 Q2B/B2Q/Balance/Recovery |
| fsm_state | I22 local motion phase / local MC FSM 映射 | MC Runner/SwitchCoordinator，非state_machine | 必需；UNKNOWN可用 | 【SDK原文对标内部FSM】+【依A拟定字段】 | 不得把本地 ESTOP 编码成全局 SystemState |
| posture（roll/pitch/yaw） | I10 Snapshot IMU/estimator → I22 姿态摘要【建议增加内部状态投影，非 proto 改动】 | HAL IMU/状态估计 → RT | 必需但可 invalid | 【依A拟定】，投影【本章新造】 | 无有效 IMU/时标→invalid；不能默认姿态零 |
| is_moving | I10 观测运动估计 + I22 effective_velocity（参考仅辅助） | RT/状态估计器 | 必需但可 unknown | 【依A拟定】、判据【待定】 | 不可用实际速度时 UNKNOWN，不以 vx_command=0 证明静止 |
| is_fallen | 估计器跌倒/接触/姿态事实 → McCommonState | 姿态估计/MC SafetyKernel（输入从本体） | 必需但可 unknown | 【依A拟定】、阈值【待定】 | 不能反向用 action_done 推断未跌倒 |
| lift_state | 接触/提起估计事实，非 MotionStatus 既有必填字段 | 本体/估计器/感知 → Gateway 状态聚合 | 可选或有效性位必需 | 【依A拟定】；估计器合同【待定】 | 源不存在→UNKNOWN/无效，不填虚构概率 |
| task_info.task_id | I22 execution_id/request_id 的任务关联映射 | task_engine（task_id 权威）+ Gateway 关联表 | 必需；无任务0需另定义 | 【依A拟定】；映射【本章新造】 | 关联丢失不复用过期 task_id |
| held_state | 握持/牵手传感与交互事实（不从 MotionStatus 推导） | 传感/交互模块，Gateway 聚合 | 可选/需 valid | 【依A拟定】、源接口【待定】 | 没来源→UNKNOWN；不由速度零推断 |
| runtime_model | I22 release_id/manifest_sha256/active_primary | Registry/Loader + RT Epoch | 必需，若未运行可NONE | 【依A拟定】+【本章新造映射】 | 资产哈希不符/未知→NOT_READY |
| motion_status | I22 safety_state/latched_fault_code/stable/action_done 等投影 | RT + MC SafetyKernel；字段结构待产品签发 | 必需，枚举待冻结 | 【依A拟定】；映射【待定】 | 不可把本地 PROTECT 写为全局 E_STOP |
| 产品系统态（不属于McCommonState） | E09 `/robot/system/state` → I29 | state_machine 独家发布 | 另外必须订阅 | 【依A拟定】IF-TS-05 | 过期/NOT_READY 门控；不能从 MC FSM 反向重构 |

**产品状态不是系统全局状态**：`fsm_state` 是 MC 本地 FSM；`state_machine` 独家拥有 E09 的 `SystemState.E_STOP`。`action_info.status=100` 只表示兼容 RUNNING，不能代表已经稳定；`switch_ready` 还要按 RT 实际退出守卫和 P0 风险判断，不能由 Gateway 乐观填 true。

### 18.6 McAction 兼容数值 → Action/Manifest/Graph 的唯一映射

**一张签发的兼容表、一张生效的 ActionGraph。**产品 McAction 数值来自 T1 SDK 对照片段，Collie 可用动作尚未签发；`action_id`、Manifest 路径和节点为 Stage 1 的【本设计提议】而不是已存在文件。

| McAction.value（T1片段） | T1 枚举名 | 建议 action_id | 拟定 Manifest 引用 | 唯一 Graph node | Collie 准入 |
| --- | --- | --- | --- | --- | --- |
| 101 | QUADRUPED_STAND_DEFAULT | quad_stand | manifests/quad_stand.yaml | quad_stand | 四足站立，需本体/限额证据 |
| 102 | QUADRUPED_LOCOMOTION_DEFAULT | quad_drive | manifests/quad_drive.yaml | quad_drive | 四足/轮式移动，形态匹配待确认 |
| 115 | QUADRUPED_READY_STAND_DEFAULT | quad_ready_stand | manifests/quad_ready_stand.yaml | quad_ready_stand | 预备站立；是否独立资产待定 |
| 10 | QUADRUPED_TO_BIPED | q2b | manifests/q2b.yaml | q2b | 变形，未开放 |
| 11 | QUADRUPED_TO_BIPED_ROTATE | q2b_rotate | manifests/q2b_rotate.yaml | q2b_rotate | 带旋转变形；不能静默归并普通 q2b |
| 20 | BIPED_TO_QUADRUPED | b2q | manifests/b2q.yaml | b2q | 变形，未开放 |
| 21 | BIPED_TO_QUADRUPED_ROTATE | b2q_rotate | manifests/b2q_rotate.yaml | b2q_rotate | 带旋转回形，未开放 |
| 201 | BIPED_STAND_DEFAULT | biped_stand | manifests/biped_stand.yaml | biped_stand | 实际需 Balance/静态锁止判定；未开放 |
| 202 | BIPED_LOCOMOTION_DEFAULT | biped_locomotion | manifests/biped_locomotion.yaml | biped_locomotion | 未开放 |
| 300 | BIPED_LOCOMOTION_WBC | biped_wbc | manifests/biped_wbc.yaml | biped_wbc | WBC/动态平衡资产未开放 |

**CI 机器不变量（拟议）**：唯一 `mc_action_compat.yaml` 包含产品 value、action_id、manifest_id/version、release_id、graph_node、enabled；检查数值唯一、双向 Get/Set 唯一、Graph 节点存在、Manifest.action_id 匹配、Release APPROVED 才可 enabled，未批准的变形和双足默认 DISABLED。不能在 Collie 再运行两套独立的 T1 `actions_transfer` 与 `action_ruler` 迁移事实。CI 失败必须阻断构建/发布，而不是运行时“取最近的一个”。

**示例**：E01(value=101) 只能作为拟定 `quad_stand` 的兼容翻译，不产生额外的中间动作列表；中间边由唯一 Graph 决定。E01(value=10) 对应 q2b 仍未开放，直接 ACTION_NOT_RELEASED，绝不退化为普通站立。

### 18.7 SystemState、平台 Safety、全局 E_STOP 的单一权威

| 对象/边界 | 唯一权威 | MC 的职责 | 不能发生 |
| --- | --- | --- | --- |
| E09 SystemState / IF-TS-05 | state_machine | 经 Gateway SystemGateAdapter 形成 I29，RT 每拍复核 NOT_READY | MC 发布另一份全局状态 |
| E10 TriggerEStop / IF-SEC-01 | platform Safety 入口 | 接收 I06 本地反射时立即撤普通运动许可 | 把 E10 RPC 成功解释为 E_STOP 已落地 |
| E11 ReleaseEStop / IF-SEC-02 | platform Safety 受理人工确认 | 反射复位前置条件，仍需 INIT、自检、新许可 | 自动恢复旧 Action/旧 Epoch |
| E12 SystemMigrate / IF-TS-06 | state_machine | 仅消费 E09 的迁移后结果 | 在 MC 内重建 E_STOP 迁移白名单 |
| I21 物理急停 | 电气/驱动链 | 独立保护，反馈供诊断 | 硬急停必须等待软件通信/状态 Topic |


## 第19章 内部接口总矩阵及共用规则


### 19.1 I01–I30 内部接口总矩阵

| I ID | 合同 | 生产者→消费者 | 传输 | 频率/时效 | 关键校验 | 失败 | 权威源 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| [I01](#i01) | ActionRequest / SetBehavior（领域请求） | Gateway.Adapter → PolicyManager | 内部定长RPC/队列 | 事件；外部timeout_ms转内部deadline_ns | ACL/Session/幂等、系统门、Release/Graph、资源租约 | Session/ACL/lease/Graph不通过拒绝 | V1.3 Schema Canon / proto + Stage 1 I 定义 |
| [I02](#i02) | BodyVelocityRef — Nav/Follow | Gateway.VelocityAdapter → RT Arbiter | DDS Adapter→固定IPC | 约10–50Hz；独立单包TTL | 来源/时基/frame/单包TTL/seq/有限值/ControlLease | source/seq/frame/lease/TTL错丢弃/制动 | V1.3 Schema Canon / proto + Stage 1 I 定义 |
| [I03](#i03) | BodyVelocityRef — RC | Gateway.VelocityAdapter → RT Arbiter | 产品Adapter→固定IPC | 约50Hz；独立短TTL | 同 I02，再核 RC 授权和可控停车 | 高优先输入不等于安全权，失效制动 | V1.3 Schema Canon / proto + Stage 1 I 定义 |
| [I04](#i04) | Session/身份令牌 | 平台身份/SessionMgr → Gateway | 可信RPC | 建立/续期/撤销 | 身份来源/nonce/凭证有效期/撤销 | 过期拒新动作 | V1.3 Schema Canon / proto + Stage 1 I 定义 |
| [I05](#i05) | ControlLease（内部资源独占） | Gateway Arbiter → RT只读镜像 | 特权IPC/只读SHM | TTL500ms/续租≤150ms【设计】 | scope 独占、seq 单调、owner 有效、续租不延旧权限 | 撤旧资源权/过期保护，不等同I30 | V1.3 Schema Canon / proto + Stage 1 I 定义 |
| [I06](#i06) | SafetyEvent/限制（本地域） | platform Safety/Gateway → mc_safety | 可信事件/IPC | 异步，安全事件优先 | 安全事件只收紧，重复严重故障锁存 | 收紧/撤许可，不发布全局E_STOP | V1.3 Schema Canon / proto + Stage 1 I 定义 |
| [I07](#i07) | PrepareAction/LoadRunner | PolicyManager/Registry → Worker Loader | 有界IPC | 事件、准备期限 | 准备期限、Manifest/Release 唯一版本和资源上界 | schema/hash/asset错误拒绝加载 | V1.3 Schema Canon / proto + Stage 1 I 定义 |
| [I08](#i08) | PrepareResult/RunnerReady | Worker Loader → Gateway | 有界IPC | 事件 | 事务对应、Golden/预热结果；准备成功不生 Epoch | 未通过Golden/预热标BROKEN | V1.3 Schema Canon / proto + Stage 1 I 定义 |
| [I09](#i09) | PreparedSwitch/Bundle | PolicyManager → RT | RT控制邮箱 | 事件、绝对deadline_ns | Graph 合法性、Bundle mask、lease、首候选与 HAL 准备 | Graph/mask/新候选不符不提交 | V1.3 Schema Canon / proto + Stage 1 I 定义 |
| [I10](#i10) | RobotStateSnapshot | RT SnapshotBuilder → Worker | 只读ring/SHM | RT200Hz；Worker50Hz取样 | 样本 stamp/seq/valid、拓扑/时间映射、不可变 | 时间/关节/IMU invalid保护 | V1.3 Schema Canon / proto + Stage 1 I 定义 |
| [I11](#i11) | MotionReference | RT VelocityArbiter → Worker | 只读固定IPC | Worker每20ms取有效参考 | 来源当前有效、参考 TTL、坐标与速度包络 | 来源失联/时间过期停车 | V1.3 Schema Canon / proto + Stage 1 I 定义 |
| [I12](#i12) | Candidate/JointTargetArray | Worker → RT | SPSC ring/SHM | 50Hz；tick+15ms deadline，hold≤25ms | 当前 epoch、boot、manifest、deadline、mask、数值有限；不得跨 Epoch 延续 hold | 旧epoch/NaN/mask/过期丢弃 | V1.3 Schema Canon / proto + Stage 1 I 定义 |
| [I13](#i13) | SealedExitDecision | Worker → RT | 封存mailbox | 50Hz，≤25ms；seq差≤4【现行Schema】 | runner/boot/epoch/seal、seq 差≤4、age≤25 ms；P0 尚未解决 | P0未修；pre-step READY 不可作为无条件批准 | V1.3 Schema Canon / proto + Stage 1 I 定义 |
| [I14](#i14) | SafetyLease | SafetyKernel → RT | 只读SHM+撤销标志 | Safety100Hz/Lease30ms【设计】 | boot/safety_epoch/seq/expiry/可用 mode、撤销标志 | 失租禁正常输出 | V1.3 Schema Canon / proto + Stage 1 I 定义 |
| [I15](#i15) | HAL writer ownership/revoke | RT → HAL | 特权IPC | 启动/撤销事件 | OS peer 身份、独占 token、设备 SAFE 与撤权完成 | 非唯一OS/token拒绝 | V1.3 HAL Contract + proto + 设备签发合同【待证】 |
| [I16](#i16) | HalEpochPrepare | RT → HAL | 特权IPC/状态镜像 | 切换前异步，不等待 | new=old+1、tx_id、pending 状态/时效、非阻塞 | 缺prepared回执不得切Epoch | V1.3 HAL Contract + proto + 设备签发合同【待证】 |
| [I17](#i17) | HalModePrepare | RT → HAL | 特权IPC/状态镜像 | 模式变更事件 | HAL 设备能力、计划唯一、旧/新 mode/epoch 绑定、ACK | 模式不支持/未预备拒绝 | V1.3 HAL Contract + proto + 设备签发合同【待证】 |
| [I18](#i18) | HalCommand | 唯一mc_rt → device_hal | 独占设备SHM | 200Hz/5ms，watchdog建议15ms【待验】 | writer token/seq/epoch/deadline/CRC/N/mode/limit/finite/总线 | 旧seq/epoch/CRC/权限/过期拒绝且不续狗 | V1.3 HAL Contract + proto + 设备签发合同【待证】 |
| [I19](#i19) | HalStatus/ACK | device_hal → RT/Safety | 只读状态镜像 | ≥200Hz【设计】 | ACK 事件新旧、身份/epoch、ACK age 与拒收原因 | 拒收/ACK过期/状态故障进入保护 | V1.3 HAL Contract + proto + 设备签发合同【待证】 |
| [I20](#i20) | JointState/IMU/Contact | device_hal → RT Snapshot | 反馈ring/SHM | 200–1000Hz目标，待硬件 | 样本时效/单位/方向、关键关节/IMU/contact 缺失 | 反馈过期/缺失禁相关运动 | V1.3 HAL Contract + proto + 设备签发合同【待证】 |
| [I21](#i21) | 硬件急停直链 | 物理 E-stop → 驱动/电气 | 电气硬线 | 异步/响应待测 | 物理停止独立性/复位确认和 HIL 测量 | 不依赖MC或平台服务 | V1.3 HAL Contract + proto + 设备签发合同【待证】 |
| [I22](#i22) | MotionStatus 内部状态视图 | RT/安全/HAL → Gateway | 只读镜像 | 50Hz+事件 | 内部字段与产品投影不同权威；年龄失效显式 UNKNOWN | 过期标UNKNOWN，Adapter产E06 | V1.3 Schema Canon / proto + Stage 1 I 定义 |
| [I23](#i23) | MotionEvent/FaultEvent | RT/Safety/Gateway → Task/HMI审计适配 | 事件队列 | 状态变化即时 | seq/trace/boot/epoch 关联与丢事件计数；不用于控制 | 按execution_id/seq重建，丢事件计数 | V1.3 JSON Schema/Release/Golden/Blackbox 合同 + Stage 1 |
| [I24](#i24) | RunnerManifest/ObsSpec/ActionSpec | Release → Registry/Loader | 签名只读资产 | 启动/发布时 | schema、签名、SHA、RunnerSpec 工厂及 Tensor 逐维闭合 | SHA/spec/schema/后端不符拒绝 | V1.3 JSON Schema/Release/Golden/Blackbox 合同 + Stage 1 |
| [I25](#i25) | RobotDescription/Calibration | 本体/HAL → Loader/RT | 签名只读配置 | 启动冻结 | 冻结拓扑、Calibration SHA、连续轮/关节类型、方向 | 拓扑/方向/标定不匹配禁正常 | V1.3 JSON Schema/Release/Golden/Blackbox 合同 + Stage 1 |
| [I26](#i26) | Golden fixture | 训练/资产 → Loader/CI | 离线文件 | 预热/发布 | Golden 每维比较、backend/tolerance/asset hash | 逐维比较失败不开放 | V1.3 JSON Schema/Release/Golden/Blackbox 合同 + Stage 1 |
| [I27](#i27) | Blackbox record stream | RT/Worker → 异步Logger | 预分配ring/文件 | RT200Hz + Worker50Hz，30+10s | 不阻塞 RT、故障窗/吞吐容量、incomplete 标志 | 超容量标不完整，不阻塞RT | V1.3 JSON Schema/Release/Golden/Blackbox 合同 + Stage 1 |
| [I28](#i28) | Replay in/out | Blackbox/Golden → ReplayTool | 离线文件/test API | 离线 | 版本/时基/样本完整，回放不能写 HAL | 同Release/快照/输出diff可追踪 | V1.3 JSON Schema/Release/Golden/Blackbox 合同 + Stage 1 |
| [I29](#i29) | SystemGateSnapshot（新增内部只读门） | state_machine E09 + platform Safety → Gateway/RT | Adapter固定只读IPC | 系统事件+约1Hz心跳【产品拟定】 | state_machine 唯一来源、时间序列、NOT_READY/过期禁入 | NOT_READY/过期禁新动作/正常运动 | 产品 SystemState/InputSource 契约 + Stage 1 Adapter 设计 |
| [I30](#i30) | InputSourceLeaseMirror（新增产品源表内部投影） | Gateway.InputSourceAdapter → RT Arbiter/ControlLeaseArbiter | 只读固定IPC | E03操作+有效velocity续源狗，默认1000ms | source 唯一有效、priority [0,100]、watchdog 续租、操作顺序 | 失源移除当前优先级并要求I05撤权 | 产品 SystemState/InputSource 契约 + Stage 1 Adapter 设计 |

**矩阵说明**：有的接口是签名只读资产或离线工具，不是每拍 RPC；多模块章引用一个 I ID 只表示参与该合同，不会新增第二个实际生产者。E 的产品状态与 I22 的内部状态是不同视图，不能按“消息名字差不多”互换权威。

### 19.2 身份、时钟、单位与拒收的统一规则

| 检查域 | 强制规则 | 失败/来源 |
| --- | --- | --- |
| 外部身份 | 产品可信 Session 是身份凭据；source 名称只用于业务来源。E01/E03/E05/E07/E08 均需授权检查。 | I04；身份失效拒绝，不靠请求自报 source。 |
| 时间种类 | 外部 RequestHeader.timeout_ms 为相对 ms（仅内部领域结构）；Gateway 受理时一次转换成本机绝对 deadline_ns；消息的 issued_utc_ns 只审计。产品 Service 如无此字段，不得虚构，使用已批准请求超时策略。 | Schema Canon；跨板 monotonic 需已验证映射。 |
| 状态年龄 | 有效性和年龄分开；age 未知用 UINT32_MAX/明确 UNKNOWN；0 不等于“未测”。 | I10/I13/I19/I22/I29。 |
| Epoch/seq | I12/I13/I18 都必须绑定当前 boot/epoch/runner 或 writer；seq 严格递增，旧 Epoch 不可重放。 | 拒旧包、重放和 ABA。 |
| 坐标和方向 | base_link FLU：x 前、y 左、z 上；速度 m/s/rad/s；关节/力矩 SI。训练 sign 仅 Codec 一次，机器人电机方向仅 HAL 一次。 | I24/I25/I18；坐标/单位错拒绝。 |
| CRC 与认证 | CRC32C 只防损坏，writer_id 仅标识；HAL normal writer 权限必须 OS/受信任设备代理认证 token。 | I15/I18；不能以 CRC 或自填 writer_id 防双写。 |
| 状态与保护 | 系统级 E_STOP 只以 E09 为权威，MC 的 I06/I14 为本地安全；物理 I21 直接保护。 | NOT_READY/过期禁正常，不能自动恢复。 |
| 输入源 vs 资源 | I30 产品 SourceLease 1000ms 与 I05 ControlLease 500/150ms 互不映射 expiry；速度帧另有单包 TTL。 | 较早无效先停车，不能靠产品源登记保运动。 |
| 实时与期限 | Worker 50 Hz/20ms、15ms预算，RT 200 Hz/5ms，候选 hold≤25ms；RT 绝不等 I08/I13/I19 同步回复。 | deadline miss/缺数据按安全方案处理。 |


### 19.3 统一错误分类、背压与幂等

| 分类 | 典型错误与含义 | 调用者和安全响应 |
| --- | --- | --- |
| 协议/参数 1000–1999 | INVALID_ARGUMENT、SCHEMA_MISMATCH、IDEMPOTENCY_CONFLICT | 拒绝请求，保持设备当前安全状态；不得替用户猜字段。 |
| 状态/Graph 2000–2999 | INVALID_ACTION_STATE、EDGE_NOT_ALLOWED、GUARD_WAIT | 返回可解释原因；WAIT 有独立 deadline，安全抢占旁路。 |
| 安全/权限 3000–3999 | SAFETY_DENIED、SOURCE_UNAUTHORIZED、E_STOP_LATCHED | 禁止正常运动；普通任务不能自动解除。 |
| 资源/时效 4000–4999 | RESOURCE_BUSY、DEADLINE_EXCEEDED、ACTION_NOT_RELEASED、OUTPUT_STALE | 有界重试仅限安全批准动作；过期候选不重发。 |
| 设备/内部 5000–5999 | INFERENCE_FAILED、HAL_REJECTED、INTERNAL_ERROR | 锁存并通知 I23；RT/HAL 保护，不继续无依据的旧命令。 |
| HAL 细分拒收 | NOT_OWNER、STALE_SEQ、EPOCH_MISMATCH、DEADLINE_EXPIRED、CRC_MISMATCH、MODE_NOT_PREPARED 等 | I19 保留独立 reject_reason/ack_event_seq；拒收不续 HAL watchdog。 |

**幂等**：I01 使用同来源、同会话、同 request_id 的稳定幂等键；相同负载返回同一执行关联，不同负载拒绝，不能通过重复请求给过期命令延长 deadline。**背压**：Action 每来源最多 8、总 32【设计】；速度每来源只存最新有效 seq；Worker/RT 消息 ring 固定容量；非关键日志可丢并计数，Safety 事件不得静默丢。Gateway/Worker 过载不能阻止 RT 200 Hz 退出安全保护。

### 19.4 数值时间预算与有效性边界（不是又一套字段）

| 时间轴 | 设计/证据 | 一定不能推导 |
| --- | --- | --- |
| Worker 策略 | 50 Hz = 20 ms；整个 Obs/Model/Codec/Runner 目标预算 15/20 ms | T1 100 Hz 已测不等于 Collie 50 Hz 已测。 |
| RT | 200 Hz = 5 ms，接收最新合格候选做 ZOH | 并不意味着每个候选恰好在四个整点各重复一次。 |
| Candidate | I12 从对应 tick 约 15 ms 截止；已接受候选 hold≤25 ms | 25 ms 不是允许旧 Epoch 跨切换继续发令。 |
| ExitDecision | I13 ≤25 ms 与 snapshot_seq 差≤4，身份一致为必要条件 | pre-step READY 竞态 P0 仍未修，时间有效不等于逻辑有效。 |
| SafetyLease | I14 每 10 ms 续，TTL30 ms | 不是物理停止反应时间的已测上界。 |
| HAL | I18 每 5 ms 新命令；独立 watchdog 15 ms 仅建议 | 只有真实设备证据才能宣称 kill RT 后安全。 |


## 第20章 Gateway、PolicyManager、Loader 与资产接口


### 20.1 请求、身份、资源和两个 Gateway 镜像

<a id="i01"></a>
**I01 — ActionRequest / SetBehavior（领域请求）**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | Gateway.Adapter → PolicyManager |
| 传输 | 内部定长RPC/队列 |
| 频率/时效 | 事件；外部timeout_ms转内部deadline_ns |
| 数据字段及单位（仅此处） | ActionRequest.header（request/session/source/timeout 与 payload_digest）；action_id、validated_params、preempt_mode、control_lease_id。Gateway 将相对 timeout_ms 在接收时一次转换为内部绝对 deadline_ns。 |
| 校验 | ACL/Session/幂等、系统门、Release/Graph、资源租约 |
| 失败 | Session/ACL/lease/Graph不通过拒绝 |
| 权威源 | V1.3 Schema Canon / proto + Stage 1 I 定义 |

<a id="i04"></a>
**I04 — Session/身份令牌**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | 平台身份/SessionMgr → Gateway |
| 传输 | 可信RPC |
| 频率/时效 | 建立/续期/撤销 |
| 数据字段及单位（仅此处） | Session 身份上下文：身份凭证、授权来源、会话 ID、有效期、撤销状态；具体鉴权协议由产品身份模块定义，禁止仅信任 source 字符串。 |
| 校验 | 身份来源/nonce/凭证有效期/撤销 |
| 失败 | 过期拒新动作 |
| 权威源 | V1.3 Schema Canon / proto + Stage 1 I 定义 |

<a id="i05"></a>
**I05 — ControlLease（内部资源独占）**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | Gateway Arbiter → RT只读镜像 |
| 传输 | 特权IPC/只读SHM |
| 频率/时效 | TTL500ms/续租≤150ms【设计】 |
| 数据字段及单位（仅此处） | ControlLease：lease_id、session_id、boot_id、owner_source_id、scope、seq、priority、ttl_ms、expires_mono_ns、state。内部 TTL 500 ms/续租≤150 ms【设计】。 |
| 校验 | scope 独占、seq 单调、owner 有效、续租不延旧权限 |
| 失败 | 撤旧资源权/过期保护，不等同I30 |
| 权威源 | V1.3 Schema Canon / proto + Stage 1 I 定义 |

<a id="i29"></a>
**I29 — SystemGateSnapshot（新增内部只读门）**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | state_machine E09 + platform Safety → Gateway/RT |
| 传输 | Adapter固定只读IPC |
| 频率/时效 | 系统事件+约1Hz心跳【产品拟定】 |
| 数据字段及单位（仅此处） | SystemGateSnapshot：E09/E14 经 Adapter 验证后的系统准入、NOT_READY、源序号与时效、全局 E_STOP 反射；只读固定布局，不生产新的 SystemState。 |
| 校验 | state_machine 唯一来源、时间序列、NOT_READY/过期禁入 |
| 失败 | NOT_READY/过期禁新动作/正常运动 |
| 权威源 | 产品 SystemState/InputSource 契约 + Stage 1 Adapter 设计 |

<a id="i30"></a>
**I30 — InputSourceLeaseMirror（新增产品源表内部投影）**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | Gateway.InputSourceAdapter → RT Arbiter/ControlLeaseArbiter |
| 传输 | 只读固定IPC |
| 频率/时效 | E03操作+有效velocity续源狗，默认1000ms |
| 数据字段及单位（仅此处） | InputSourceLeaseMirror：产品 source、priority、timeout、operation/effective 状态、最近被接受 velocity 续狗时刻、version/owner；1000 ms 默认产品静默窗口，不是 I05 内部 Lease。 |
| 校验 | source 唯一有效、priority [0,100]、watchdog 续租、操作顺序 |
| 失败 | 失源移除当前优先级并要求I05撤权 |
| 权威源 | 产品 SystemState/InputSource 契约 + Stage 1 Adapter 设计 |


### 20.2 产品速度 Adapter 到 RT 的内部参考

<a id="i02"></a>
**I02 — BodyVelocityRef — Nav/Follow**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | Gateway.VelocityAdapter → RT Arbiter |
| 传输 | DDS Adapter→固定IPC |
| 频率/时效 | 约10–50Hz；独立单包TTL |
| 数据字段及单位（仅此处） | BodyVelocityRef（Nav/Follow）：source_id、session_id、control_lease_id、seq、stamp_robot_ns、ttl_ms、frame_id、vx_mps、vy_mps、wz_radps；Adapter 来源身份/时间元信息必须可审计。 |
| 校验 | 来源/时基/frame/单包TTL/seq/有限值/ControlLease |
| 失败 | source/seq/frame/lease/TTL错丢弃/制动 |
| 权威源 | V1.3 Schema Canon / proto + Stage 1 I 定义 |

<a id="i03"></a>
**I03 — BodyVelocityRef — RC**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | Gateway.VelocityAdapter → RT Arbiter |
| 传输 | 产品Adapter→固定IPC |
| 频率/时效 | 约50Hz；独立短TTL |
| 数据字段及单位（仅此处） | BodyVelocityRef（RC）：与 I02 相同内部布局，独立 RC 来源及短时效策略；RC 指授权 Remote Controller，不是另一条 HAL 写者。 |
| 校验 | 同 I02，再核 RC 授权和可控停车 |
| 失败 | 高优先输入不等于安全权，失效制动 |
| 权威源 | V1.3 Schema Canon / proto + Stage 1 I 定义 |

**路径约束**：I02/I03 生产者是 Gateway.VelocityAdapter，消费者是 RT VelocityArbiter。产品 E05 并不天然携带内部 ControlLease/seq/TTL 的所有字段；Adapter 应按已批准的来源会话和接收时间形成可信内部封装，不得擅自声称客户端发送了不存在的字段。

### 20.3 Action 准备、加载结果与切换事务

<a id="i07"></a>
**I07 — PrepareAction/LoadRunner**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | PolicyManager/Registry → Worker Loader |
| 传输 | 有界IPC |
| 频率/时效 | 事件、准备期限 |
| 数据字段及单位（仅此处） | PrepareAction/LoadRunner：Action/Manifest/Release 身份、预备事务及超时、需要的资源包引用；不携带运行期关节指令。 |
| 校验 | 准备期限、Manifest/Release 唯一版本和资源上界 |
| 失败 | schema/hash/asset错误拒绝加载 |
| 权威源 | V1.3 Schema Canon / proto + Stage 1 I 定义 |

<a id="i08"></a>
**I08 — PrepareResult/RunnerReady**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | Worker Loader → Gateway |
| 传输 | 有界IPC |
| 频率/时效 | 事件 |
| 数据字段及单位（仅此处） | PrepareResult/RunnerReady：准备事务、实例/资源版本、READY/FAILED、具体错误与预热/Golden 结果；READY 不等于执行许可。 |
| 校验 | 事务对应、Golden/预热结果；准备成功不生 Epoch |
| 失败 | 未通过Golden/预热标BROKEN |
| 权威源 | V1.3 Schema Canon / proto + Stage 1 I 定义 |

<a id="i09"></a>
**I09 — PreparedSwitch/Bundle**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | PolicyManager → RT |
| 传输 | RT控制邮箱 |
| 频率/时效 | 事件、绝对deadline_ns |
| 数据字段及单位（仅此处） | PreparedSwitch/Bundle：execution/目标 Runner、primary+overlay 所有权、准备事务、超时、目标候选可用性要求；RT 最终审核。 |
| 校验 | Graph 合法性、Bundle mask、lease、首候选与 HAL 准备 |
| 失败 | Graph/mask/新候选不符不提交 |
| 权威源 | V1.3 Schema Canon / proto + Stage 1 I 定义 |


### 20.4 静态 Manifest/RobotDescription/Release 引用

<a id="i24"></a>
**I24 — RunnerManifest/ObsSpec/ActionSpec**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | Release → Registry/Loader |
| 传输 | 签名只读资产 |
| 频率/时效 | 启动/发布时 |
| 数据字段及单位（仅此处） | RunnerManifest 和子合同（RunnerSpec、ObsSpec、ActionSpec、AssetRef、GoldenRef、Ownership、Lifecycle）的 path/sha/版本；外部 RobotDescription/Release 的引用；机器校验源以 schema 和签名资产为准。 |
| 校验 | schema、签名、SHA、RunnerSpec 工厂及 Tensor 逐维闭合 |
| 失败 | SHA/spec/schema/后端不符拒绝 |
| 权威源 | V1.3 JSON Schema/Release/Golden/Blackbox 合同 + Stage 1 |

<a id="i25"></a>
**I25 — RobotDescription/Calibration**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | 本体/HAL → Loader/RT |
| 传输 | 签名只读配置 |
| 频率/时效 | 启动冻结 |
| 数据字段及单位（仅此处） | RobotDescription、Calibration：joint_order、joint group/type/limits、motor direction、robot_id、topology/calibration SHA、clock/frame；结构真实值待 Collie 本体冻结。 |
| 校验 | 冻结拓扑、Calibration SHA、连续轮/关节类型、方向 |
| 失败 | 拓扑/方向/标定不匹配禁正常 |
| 权威源 | V1.3 JSON Schema/Release/Golden/Blackbox 合同 + Stage 1 |

**本章编排与合同的交界**：I24 是 Manifest 持有 RunnerSpec/ObsSpec/ActionSpec/AssetRef/GoldenRef/Ownership/Lifecycle 的签名合同，I25 是外部本体事实。Registry 查动作、Loader 验资产、Worker 执行 Runner，不允许三者混为一个执行器；I08 只说明“准备完成”，不是“已稳定”。

## 第21章 Worker、RT 与策略每拍接口


### 21.1 RT→Worker 冻结反馈和 MotionReference

<a id="i10"></a>
**I10 — RobotStateSnapshot**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | RT SnapshotBuilder → Worker |
| 传输 | 只读ring/SHM |
| 频率/时效 | RT200Hz；Worker50Hz取样 |
| 数据字段及单位（仅此处） | RobotStateSnapshot：boot_id、tick_id、snapshot_seq（同 boot 内等于 tick_id）、snapshot_robot_time_ns、joint_count/有序关节样本、IMU、接触/年龄/有效性、form/support/fault。RT 不可变镜像。 |
| 校验 | 样本 stamp/seq/valid、拓扑/时间映射、不可变 |
| 失败 | 时间/关节/IMU invalid保护 |
| 权威源 | V1.3 Schema Canon / proto + Stage 1 I 定义 |

<a id="i11"></a>
**I11 — MotionReference**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | RT VelocityArbiter → Worker |
| 传输 | 只读固定IPC |
| 频率/时效 | Worker每20ms取有效参考 |
| 数据字段及单位（仅此处） | MotionReference：由当拍有效 BodyVelocityRef/来源租约/速度包络确定的参考与时间有效性；同一 Worker tick 固定只读。 |
| 校验 | 来源当前有效、参考 TTL、坐标与速度包络 |
| 失败 | 来源失联/时间过期停车 |
| 权威源 | V1.3 Schema Canon / proto + Stage 1 I 定义 |


### 21.2 Worker→RT 候选与退出判据

<a id="i12"></a>
**I12 — Candidate/JointTargetArray**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | Worker → RT |
| 传输 | SPSC ring/SHM |
| 频率/时效 | 50Hz；tick+15ms deadline，hold≤25ms |
| 数据字段及单位（仅此处） | Candidate/JointTargetArray：boot、epoch、tick_id、snapshot_seq、deadline_ns、manifest_hash、owns_mask、joint_count、逐关节 target、phase/fault；不代表 HAL 已接受。 |
| 校验 | 当前 epoch、boot、manifest、deadline、mask、数值有限；不得跨 Epoch 延续 hold |
| 失败 | 旧epoch/NaN/mask/过期丢弃 |
| 权威源 | V1.3 Schema Canon / proto + Stage 1 I 定义 |

<a id="i13"></a>
**I13 — SealedExitDecision**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | Worker → RT |
| 传输 | 封存mailbox |
| 频率/时效 | 50Hz，≤25ms；seq差≤4【现行Schema】 |
| 数据字段及单位（仅此处） | SealedExitDecision：boot_id、action_epoch、runner_instance_id、seal_seq、snapshot_stamp_ns、ExitDecision（kind、reason_code、snapshot_seq、valid_until_ns、retry_not_before_ns）。现行 pre-step READY 存在 P0。 |
| 校验 | runner/boot/epoch/seal、seq 差≤4、age≤25 ms；P0 尚未解决 |
| 失败 | P0未修；pre-step READY 不可作为无条件批准 |
| 权威源 | V1.3 Schema Canon / proto + Stage 1 I 定义 |

**P0 保留原样**：现行 V1.3 `can_exit` 在 `step()` 前发布 `READY`；RT 可能在 Worker 后续 step 挂死、输出 NaN 或转入不可中断 phase 后仍看到尚未过 25 ms 的 READY。此处只记载事实和设计目标，**没有修改 ABI 或声称完成修复**。拟议验收需 READY→50ms hang、READY→NaN、READY→phase 变更三类故障注入，RT 错误新 Epoch 提交数为 0；在达到前不能开放切换和真实运动。

**ZOH**：RT 每 5 ms 保持“最新有效的 I12”而不是对 50 Hz 的 raw output 插值；一个名义 20 ms 周期对应四个 RT 拍，但真实到达可能晚 15 ms，故不能保证每个候选被发恰好四次。每拍仍独立验证 SafetyLease/epoch/反馈/HAL状态，超过 25 ms 不继续正常重放。

## 第22章 RT、Safety、HAL 与物理设备接口


### 22.1 平台安全反射与本地 SafetyLease

<a id="i06"></a>
**I06 — SafetyEvent/限制（本地域）**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | platform Safety/Gateway → mc_safety |
| 传输 | 可信事件/IPC |
| 频率/时效 | 异步，安全事件优先 |
| 数据字段及单位（仅此处） | SafetyEvent：kind、severity、latched、source、stamp、reason、nonce；SetSafetyLimit 收紧约束作为事件或冻结状态进入 mc_safety；不得替代硬件信号。 |
| 校验 | 安全事件只收紧，重复严重故障锁存 |
| 失败 | 收紧/撤许可，不发布全局E_STOP |
| 权威源 | V1.3 Schema Canon / proto + Stage 1 I 定义 |

<a id="i14"></a>
**I14 — SafetyLease**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | SafetyKernel → RT |
| 传输 | 只读SHM+撤销标志 |
| 频率/时效 | Safety100Hz/Lease30ms【设计】 |
| 数据字段及单位（仅此处） | SafetyLease：boot_id、safety_epoch、seq、issued/expire_mono_ns、permitted_mode_mask；初设 100 Hz Safety 和 30 ms TTL，独立撤销可立即收紧。 |
| 校验 | boot/safety_epoch/seq/expiry/可用 mode、撤销标志 |
| 失败 | 失租禁正常输出 |
| 权威源 | V1.3 Schema Canon / proto + Stage 1 I 定义 |


### 22.2 独占写者、Epoch/Mode 异步准备

<a id="i15"></a>
**I15 — HAL writer ownership/revoke**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | RT → HAL |
| 传输 | 特权IPC |
| 频率/时效 | 启动/撤销事件 |
| 数据字段及单位（仅此处） | HalOwnershipRequest/HalRevokeRequest：可信进程身份、boot、writer/会话能力、请求与回执；writer_id 不是认证凭据，OS/设备代理独占令牌是关键。 |
| 校验 | OS peer 身份、独占 token、设备 SAFE 与撤权完成 |
| 失败 | 非唯一OS/token拒绝 |
| 权威源 | V1.3 HAL Contract + proto + 设备签发合同【待证】 |

<a id="i16"></a>
**I16 — HalEpochPrepare**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | RT → HAL |
| 传输 | 特权IPC/状态镜像 |
| 频率/时效 | 切换前异步，不等待 |
| 数据字段及单位（仅此处） | HalEpochPrepare：boot_id、writer_id、expected_old_epoch、new_epoch、switch_tx_id、expires_mono_ns；异步状态需匹配 pending_epoch/epoch_prepare_tx_id。 |
| 校验 | new=old+1、tx_id、pending 状态/时效、非阻塞 |
| 失败 | 缺prepared回执不得切Epoch |
| 权威源 | V1.3 HAL Contract + proto + 设备签发合同【待证】 |

<a id="i17"></a>
**I17 — HalModePrepare**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | RT → HAL |
| 传输 | 特权IPC/状态镜像 |
| 频率/时效 | 模式变更事件 |
| 数据字段及单位（仅此处） | HalModePrepare：boot_id、writer_id、action_epoch、mode_plan_id、joint_indices、from_modes/to_modes、deadline_ns、payload_crc、switch_tx_id；只在设备支持时批准。 |
| 校验 | HAL 设备能力、计划唯一、旧/新 mode/epoch 绑定、ACK |
| 失败 | 模式不支持/未预备拒绝 |
| 权威源 | V1.3 HAL Contract + proto + 设备签发合同【待证】 |


### 22.3 唯一正常关节命令、设备 ACK、反馈

<a id="i18"></a>
**I18 — HalCommand**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | 唯一mc_rt → device_hal |
| 传输 | 独占设备SHM |
| 频率/时效 | 200Hz/5ms，watchdog建议15ms【待验】 |
| 数据字段及单位（仅此处） | HalCommand：boot_id、writer_id、seq、action_epoch、deadline_ns、payload_crc、joint_count、joints（name/index/mode/q_rad/dq_radps/tau_nm/kp/kd/enabled）、mode_plan_id；唯一正常设备指令。 |
| 校验 | writer token/seq/epoch/deadline/CRC/N/mode/limit/finite/总线 |
| 失败 | 旧seq/epoch/CRC/权限/过期拒绝且不续狗 |
| 权威源 | V1.3 HAL Contract + proto + 设备签发合同【待证】 |

<a id="i19"></a>
**I19 — HalStatus/ACK**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | device_hal → RT/Safety |
| 传输 | 只读状态镜像 |
| 频率/时效 | ≥200Hz【设计】 |
| 数据字段及单位（仅此处） | HalStatus：ack_event_seq、seq_ack、accepted、reject_reason、watchdog_state、active_writer、hal_state、fault_bits、active_epoch、last_accepted_seq、last_accept_mono_ns、prepared_mode_plan_id、mode_plan_ready、boot_id、status_stamp_mono_ns、last_ack_mono_ns、pending_epoch、epoch_prepared、epoch_prepare_tx_id。 |
| 校验 | ACK 事件新旧、身份/epoch、ACK age 与拒收原因 |
| 失败 | 拒收/ACK过期/状态故障进入保护 |
| 权威源 | V1.3 HAL Contract + proto + 设备签发合同【待证】 |

<a id="i20"></a>
**I20 — JointState/IMU/Contact**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | device_hal → RT Snapshot |
| 传输 | 反馈ring/SHM |
| 频率/时效 | 200–1000Hz目标，待硬件 |
| 数据字段及单位（仅此处） | 设备反馈：有序关节位置/速度/力矩、电流/电压/温度、IMU、接触及独立样本时标/valid；关节方向/单位在 HAL 适配端仅转换一次。 |
| 校验 | 样本时效/单位/方向、关键关节/IMU/contact 缺失 |
| 失败 | 反馈过期/缺失禁相关运动 |
| 权威源 | V1.3 HAL Contract + proto + 设备签发合同【待证】 |


### 22.4 物理急停直链

<a id="i21"></a>
**I21 — 硬件急停直链**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | 物理 E-stop → 驱动/电气 |
| 传输 | 电气硬线 |
| 频率/时效 | 异步/响应待测 |
| 数据字段及单位（仅此处） | 物理急停电气输入、驱动安全停止与物理复位状态；独立于网络、ROS、RT、推理。设备级触发/释放性能仅以实测合同确认。 |
| 校验 | 物理停止独立性/复位确认和 HIL 测量 |
| 失败 | 不依赖MC或平台服务 |
| 权威源 | V1.3 HAL Contract + proto + 设备签发合同【待证】 |

**物理与逻辑的分界**：`mc_rt` 是唯一正常写入者，HAL 的设备拒收/独立看门狗是下层合同；I21 物理急停更下层独立工作。全局 `SystemState.E_STOP` 的权威仍在 state_machine，而不是 HAL 或 MC SafetyKernel 的本地保护态。`HAL_SAFE_OUTPUT` 的机械有效性、15 ms 设备 watchdog、1 kHz 驱动环和 torque/mode 变化率都必须由真实 HAL/电气与本体验收，不得用 SIL 模拟测试代替。

## 第23章 状态、事件、Golden、Blackbox 与 Replay 接口


### 23.1 内部 MotionStatus 与异步事件

<a id="i22"></a>
**I22 — MotionStatus 内部状态视图**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | RT/安全/HAL → Gateway |
| 传输 | 只读镜像 |
| 频率/时效 | 50Hz+事件 |
| 数据字段及单位（仅此处） | MotionStatus 完整内部视图：boot/request/execution/session、seq/epoch/stamp、current/target action、phase/transition_phase/form、stable/switch_ready/action_done、primary/overlays、effective_velocity/source/age、safety/fault、feedback/inference age、release/manifest hash、control_lease、HAL ack/reject。完整具体字段以 Schema Canon/proto 为准。 |
| 校验 | 内部字段与产品投影不同权威；年龄失效显式 UNKNOWN |
| 失败 | 过期标UNKNOWN，Adapter产E06 |
| 权威源 | V1.3 Schema Canon / proto + Stage 1 I 定义 |

<a id="i23"></a>
**I23 — MotionEvent/FaultEvent**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | RT/Safety/Gateway → Task/HMI审计适配 |
| 传输 | 事件队列 |
| 频率/时效 | 状态变化即时 |
| 数据字段及单位（仅此处） | MotionEvent/FaultEvent：execution_id、from/to phase、reason、trace_id、seq、boot/epoch 等关联身份；事件顺序及可重建性必须明确。 |
| 校验 | seq/trace/boot/epoch 关联与丢事件计数；不用于控制 |
| 失败 | 按execution_id/seq重建，丢事件计数 |
| 权威源 | V1.3 JSON Schema/Release/Golden/Blackbox 合同 + Stage 1 |


### 23.2 Golden 离线发布验收

<a id="i26"></a>
**I26 — Golden fixture**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | 训练/资产 → Loader/CI |
| 传输 | 离线文件 |
| 频率/时效 | 预热/发布 |
| 数据字段及单位（仅此处） | Golden fixture：固定输入/观测 tensor/raw output/codec 对照、dtype/shape/tolerance、模型/Spec/hash；离线测试资产，不是正常运行输入。 |
| 校验 | Golden 每维比较、backend/tolerance/asset hash |
| 失败 | 逐维比较失败不开放 |
| 权威源 | V1.3 JSON Schema/Release/Golden/Blackbox 合同 + Stage 1 |


### 23.3 黑匣子与 Replay

<a id="i27"></a>
**I27 — Blackbox record stream**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | RT/Worker → 异步Logger |
| 传输 | 预分配ring/文件 |
| 频率/时效 | RT200Hz + Worker50Hz，30+10s |
| 数据字段及单位（仅此处） | Blackbox 记录：snapshot/ref/obs/raw/candidate/guard/epoch/ack/fault 等带 boot/epoch/tick/时间/哈希的固定记录及完整性信息；128 MiB 建议、30+10 s 窗口需容量证明。 |
| 校验 | 不阻塞 RT、故障窗/吞吐容量、incomplete 标志 |
| 失败 | 超容量标不完整，不阻塞RT |
| 权威源 | V1.3 JSON Schema/Release/Golden/Blackbox 合同 + Stage 1 |

<a id="i28"></a>
**I28 — Replay in/out**

| 合同要素 | 内容 |
| --- | --- |
| 生产者→消费者 | Blackbox/Golden → ReplayTool |
| 传输 | 离线文件/test API |
| 频率/时效 | 离线 |
| 数据字段及单位（仅此处） | Replay 输入/输出：同 Release 的黑匣子、Golden/锁定 raw、按相同 timestamp 重算的 diff 与完整性结论；纯离线，不接设备 writer。 |
| 校验 | 版本/时基/样本完整，回放不能写 HAL |
| 失败 | 同Release/快照/输出diff可追踪 |
| 权威源 | V1.3 JSON Schema/Release/Golden/Blackbox 合同 + Stage 1 |

**采样容量示例【设计】**：Worker 所有活跃实例合计按 8,192 B×50 Hz ≈ 409,600 B/s；RT 按 256 B×200 Hz ≈ 51,200 B/s；合计 460,800 B/s（≈0.4395 MiB/s），40 秒约 17.58 MiB。128 MiB 环建议仍须保留 16 MiB 索引/事件并证明真正全活跃 Runner 最坏吞吐；否则 `incomplete/UNAVAILABLE` 必须可见。RT 永不写盘；Replay 离线不可得到 HAL writer。

**发布规则**：本篇 E01–E14 的产品字段以最终签发 `robot_msgs` 为准；此时仍有依产品架构拟定的字段和 Gate 投影。I01–I30 的内部消息字段以 V1.3 proto、Schema Canon、HAL Contract 及已批准 Stage 1 为准。任何“字段补充/额外接口”要先走 Stage 1 E/I 注册及合约评审，不能在某个模块章里私自增加。

### 23.4 Stage 3 接口篇检查

| 核对项 | 结果 |
| --- | --- |
| 产品 E01–E14 | 14/14：产品 E 只有产品 canonical，明确 Adapter 和平台归属。 |
| 内部 I01–I30 | 30/30：每条列出生产者、消费者、传输、频率、字段、校验、失败、权威源。 |
| Crosswalk | E01–E14 全部含路径；set_action/get_action、source、velocity、McCommonState、preset/whole body、SystemState/E_STOP 完整。 |
| 双租约 | 产品默认 1000 ms 与 MC 内部 500/150 ms 拆开；速度帧 TTL 为第三个时间。 |
| 状态/数值 | McCommonState↔I22 字段归属一张表；McAction↔action_id/Manifest/Graph 一张签发前映射表。 |
| 实时和风险 | 50 Hz Worker、200 Hz RT、ZOH、15/20 ms、25 ms，P0 明确未修，T1 100 Hz 只作对照。 |
| 真实性 | 软件合同不是实机测试；HAL/HIL/签名资产/真实拓扑尚未关闭。 |


### 23.5 Stage 3 交付状态（只检查文档，不代表实现）

**完成度：13/13**（其余12个模块章 + 本接口篇；连同已通过的第7章、第11章，模块章合计14/14）。

**已读取**：已通过的 `00_OUTLINE_AND_MAP_v2.md`、`01_OVERVIEW.md`、第7章、第11章；固定 commit `a93d5897055d7db2cf54af33415ef06b7d5989b3` 的 V1.3 全文、评审、ADR-25、HAL 合同、Schema Canon，以及产品架构第3、5、12章对应源文件。独立 `quadruped-feature-spec` 附件未发现，相关内容来自仓库可读的三个产品架构源。

**未决**：P0 pre-step READY、产品正式 `robot_msgs` 字段与有效性表达、Collie McAction 兼容表签发、双层租约切换流程、真实 RobotDescription/Release/Golden、WCET、HAL 15ms watchdog/设备 1kHz、安全停止方式。

**本阶段未做**：`04_CROSS_CUTTING.md`、`05_TRACEABILITY.md`、`06_REVIEW.md`、整本总装、源代码实现、SIL/HIL 和真实上机。

**下一阶段前置**：评审 14/14 模块章与 E01–E14、I01–I30 生产者/消费者和权限边界一致，确认产品对外唯一状态 E06、P0 阻断及设备未验证清单。

**不要声称**：Collie 实机通过、`can_exit` P0 已修、50Hz WCET 已实测、HAL 独立安全已签收、T1 参数等于 Collie 事实或可以上机。

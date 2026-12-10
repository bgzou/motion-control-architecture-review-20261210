# 第2篇 核心模块

# 第4章 Gateway

> **本章位置**：C0a→C1p：产品/系统接口进入 MC 的边界。本章沿用已确认的 Stage 1 C/R/X 结点编号和接口 E/I 编号；产品接口不在此重新定义字段。

> **Reading Example**：上电 `INIT/UNKNOWN` 后，task_engine 经 E01 申请 `quad_stand`；成功受理不等于站稳。随后 Nav/RC 经 E03/E05 申请有效速度输入，而 Q2B/B2Q、Balance 仍未开放。以下只描述已批准的设计合同，不宣称 Collie 硬件通过。

## 4.1 一句话职责

**mc_gateway 是非实时进程，不是 PolicyManager 的另一个名字。**它承接产品级 Topic/Service，通过 ProductApiAdapter、InputSourceAdapter、VelocityAdapter、SystemGateAdapter、SafetyAdapter 和 GatewayRpc 六个已有子职责，把已认证的产品语义投到 Stage 1 冻结的 I 系列接口；不同命令分别进入编排或实时速度路径。

## 4.2 在总图的位置（“你在这里”裁图）

本图只截取第1篇同一张静态或运行面主图的有关主节点，保留 **C0/C1/C2/R0/R1** 代码和原有含义。黄色节点为本章焦点；一个 R0w/R0t 框里的多个逻辑模块不是多个线程。

```mermaid
flowchart LR
 T["C0a task_engine：离散动作"] -->|E01/E07/E08：RPC事件| PA["C1p ProductApiAdapter"]
 SYS["C0a state_machine / platform Safety"] -->|E09/E13/E14：门控/限令| SG["C1p SystemGateAdapter / SafetyAdapter"]
 N["C0a Nav / RC：连续速度"] -->|E03/E04：注册或查询源| ISA["C1p InputSourceAdapter"]
 N -->|E05：velocity| VA["C1p VelocityAdapter"]
 PA -->|I01 请求| PM["C1p PolicyManager"]
 SG -->|I29/I06 只读门与限制| PM
 ISA -->|I30 源表镜像| VA
 ISA -->|I30：产品源变化影响内部租约| CLA["C1p ControlLeaseArbiter"]
 CLA -->|I05：资源授权| ARB["R0t VelocityArbiter"]
 VA -->|I02/I03 速度参考| ARB
 PM -->|I07/I09：准备 Action/切换| OUT["R0w/R0t Worker与RT（见运行图）"]
 ARB -->|I11：有效参考供 Worker 取用| OUT
 classDef focus fill:#fff2c1,stroke:#ba7a12,stroke-width:3px,color:#1b1b1b
 class PA,SG,ISA,VA focus
```

**读图三句**：横向表示相邻定义或运行主体的已批准关系；纵向表示一处主节点内部的逻辑职责。实线表示运行数据或定义面读/查，虚线表示引用、实例化或许可（不是同步调用）；旁路保护不参与普通 Action 切换。失败时本章只拒绝/失效自己的结果，后继 RT/HAL 仍按自身设备安全合同保护。

## 4.3 做什么／不做什么

| 本章逻辑模块 | 负责 | 明确不负责 |
| --- | --- | --- |
| ProductApiAdapter | 只处理来自 task_engine 的离散动作 E01/E07/E08；将兼容数值 ID 映射为唯一 action_id，并交 I01。E02/E06 的查询/发布复用既有状态投影。 | 不能把产品 E01 当 Worker.step；不能假装产品的数值 ID 就是内部 Manifest ID。 |
| InputSourceAdapter | 管理 E03/E04 的产品 InputSourceLease 和 I30 投影；按 source/priority/timeout 管续狗与抢占。 | 不能直接替代内部 I05 ControlLease，也不能把产品 1000 ms 当速度指令寿命。 |
| VelocityAdapter | E05 经来源认证、输入源有效性/单包时效处理后选 I02（Nav/Follow）或 I03（RC），进入 RT。 | 不能把 Nav/RC 速度送入 PolicyManager 作为新 Action，也不能绕过 RT 直接写设备。 |
| SystemGateAdapter | 消费 E09并形成 I29；在 Gateway 受理和 RT 每拍两处使用系统准入事实。 | 不能发布另一份 SystemState，更不能独立清除全局 E_STOP。 |
| SafetyAdapter | 消费 E14、承接 E13 收紧权限，经 I06 送本地 SafetyKernel，保护优先于普通 RPC。 | 不能把本地安全许可当全局 E_STOP 的唯一权威。 |
| GatewayRpc | 负责产品 Service 入口、身份/权限、幂等键、相对 timeout 到内部单调截止的安全换算、受理回执及状态查询。 | 不能因为响应 ACCEPTED 就返回物理动作完成，更不能等待模型计算占用 RT。 |


## 4.4 内部设计

### 4.4.1 状态与数据所有权

| 逻辑模块 | 本模块拥有的数据、只读引用与生命周期 |
| --- | --- |
| ProductApiAdapter | 不可变产品兼容映射与请求关联表；映射仅指向 Registry/Graph 已批准动作。 |
| InputSourceAdapter | source 的登记、优先级、启用状态、静默续租时间和 I30 版本号。 |
| GatewayRpc | Session、授权来源、幂等请求索引与有界请求队列；非实时线程。 |
| 其他 Adapter | 速度指令最新值、E09 最近可信 SystemGate、E14 安全事实镜像，均有独立时效。 |


### 4.4.2 正常运行路径（同一个“站起来”示例）

1. 在“站起来”故事中，task_engine 先完成任务仲裁并确认 E09 SystemState 允许；E01 经 ProductApiAdapter 校验产品兼容动作，转为 I01 交 PolicyManager。响应仅是受理。

2. 在“跟随”故事中，task_engine/技能执行器经 E03 登记 follow 来源；Nav 连续发送 E05。InputSourceAdapter 更新 I30，VelocityAdapter 将有效来源转成 I02，送 RT 的 VelocityArbiter；RC 则走 I03。

3. 每个 Adapter 只能使用已登记 E/I 契约；产品 ROS/DDS executor 在 Gateway 非实时线程处理，不允许其回调直接进入 RT 的执行栈。

### 4.4.3 失败路径与隔离边界

1. 若 E09 未到、过期或处于不可运动状态，Gateway 拒绝新的离散动作并停止正常速度准入；同时 I29 保持明确 NOT_READY。

2. E03 静默超出 1000 ms 后产品来源失效且 I30 更新；但 E05 单包 TTL 或 I05 失租可更早让 RT 停车。

3. 若客户端伪造 source 或重放 E01，认证与幂等必须先于 I01；同 request_id 不同负载拒绝，不允许重复延长 deadline。

### 4.4.4 线程、周期与内存

| 职责 | 真实位置 | 周期/时效 | 内存及故障隔离 |
| --- | --- | --- | --- |
| Product/RPC/Status | mc_gateway.rpc/status，非实时 | 按需 RPC + 状态 50 Hz【设计】 | 独立有界请求/状态队列；慢消费者不得阻塞实时域。 |
| 输入源/门控处理 | mc_gateway 非实时事件循环 | E03/E05/E09/E14 到达触发 | 只读状态快照提供给 I29/I30；无共享可写 RT 指针。 |
| RT 消费路径 | mc_rt，另见第11章 | 200 Hz / 5 ms | 只从固定 IPC 读验证数据；无 ROS callback。 |

**时序证据等级**：Collie 50 Hz Worker/20 ms、15 ms 预算，200 Hz RT/5 ms、ZOH、25 ms 候选与退出决策年龄、100 Hz Safety/30 ms Lease、HAL 独立 watchdog 建议 15 ms，均是【设计/建议】。未提供 Collie 真机 WCET 或独立驱动器 HIL 波形；T1 100 Hz 只能作另外平台的对照。

## 4.5 上游接口（逐模块子表）

**4.5.1 ProductApiAdapter 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [E01](../03_INTERFACES.md#e01) | /robot/mc/set_action (SetMcAction / IF-TS-15) | task_engine → MC | 产品 Service/Topic（只在 Adapter 入口/出口） | 使用既有合同的输入/证据；RPC事件；`timeout_ms`按产品合同。失败：空 source/未知 ID/门控失败→拒绝；受理≠完成。 |
| [E02](../03_INTERFACES.md#e02) | /robot/mc/get_action (GetMcAction / IF-TS-15 查询侧) | Task/HMI ← MC | 产品 Service/Topic（只在 Adapter 入口/出口） | 使用既有合同的输入/证据；RPC按需；返回最新状态年龄。失败：状态过期→NOT_READY/UNKNOWN，不造正常。 |
| [E07](../03_INTERFACES.md#e07) | /robot/mc/set_preset_motion (SetMcPresetMotion) | Task/HMI → MC | 产品 Service/Topic（只在 Adapter 入口/出口） | 使用既有合同的输入/证据；RPC事件；启动/取消有内部deadline。失败：mask冲突/主动作未稳定/未开放→拒绝。 |
| [E08](../03_INTERFACES.md#e08) | /robot/mc/set_motion (SetMcMotion) | Task/HMI → MC | 产品 Service/Topic（只在 Adapter 入口/出口） | 使用既有合同的输入/证据；RPC事件；异步预加载，完成看状态。失败：类型/资产/发布不匹配→拒绝，不模糊猜算法。 |
| [E06](../03_INTERFACES.md#e06) | /robot/mc/common/state (McCommonState) | MC → task_engine/HMI/平台 Safety | 产品 Service/Topic（只在 Adapter 入口/出口） | 使用既有合同的输入/证据；Topic 50Hz；过期标UNKNOWN。失败：缺状态发布 UNKNOWN/valid；不默认 switch_ready。 |

**4.5.3 InputSourceAdapter 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [E03](../03_INTERFACES.md#e03) | /robot/mc/set_input_source (SetMcInputSource / IF-TS-11) | task_engine/技能执行器/RC → MC | 产品 Service/Topic（只在 Adapter 入口/出口） | 使用既有合同的输入/证据；RPC事件；优先级0–100，静默默认1000ms。失败：无权/非法操作拒绝；超时移除源并撤内部权。 |
| [E04](../03_INTERFACES.md#e04) | /robot/mc/get_current_input_source (GetCurrentInputSource / IF-TS-11 查询侧) | 外部 → MC → 外部 | 产品 Service/Topic（只在 Adapter 入口/出口） | 使用既有合同的输入/证据；RPC按需。失败：过期/源不存在→明确 NONE/UNKNOWN。 |
| [E05](../03_INTERFACES.md#e05) | /robot/mc/locomotion/velocity (LocomotionVelocity) | Nav/RC/跟随 → MC | 产品 Service/Topic（只在 Adapter 入口/出口） | 使用既有合同的输入/证据；Topic，建议≥10Hz；指令有自己的 TTL。失败：无当前源权/过期/seq倒退丢弃并制动。 |

**4.5.5 GatewayRpc 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [E01](../03_INTERFACES.md#e01) | /robot/mc/set_action (SetMcAction / IF-TS-15) | task_engine → MC | 产品 Service/Topic（只在 Adapter 入口/出口） | 使用既有合同的输入/证据；RPC事件；`timeout_ms`按产品合同。失败：空 source/未知 ID/门控失败→拒绝；受理≠完成。 |
| [E07](../03_INTERFACES.md#e07) | /robot/mc/set_preset_motion (SetMcPresetMotion) | Task/HMI → MC | 产品 Service/Topic（只在 Adapter 入口/出口） | 使用既有合同的输入/证据；RPC事件；启动/取消有内部deadline。失败：mask冲突/主动作未稳定/未开放→拒绝。 |
| [E08](../03_INTERFACES.md#e08) | /robot/mc/set_motion (SetMcMotion) | Task/HMI → MC | 产品 Service/Topic（只在 Adapter 入口/出口） | 使用既有合同的输入/证据；RPC事件；异步预加载，完成看状态。失败：类型/资产/发布不匹配→拒绝，不模糊猜算法。 |

**4.5.7 VelocityAdapter 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [E05](../03_INTERFACES.md#e05) | /robot/mc/locomotion/velocity (LocomotionVelocity) | Nav/RC/跟随 → MC | 产品 Service/Topic（只在 Adapter 入口/出口） | 使用既有合同的输入/证据；Topic，建议≥10Hz；指令有自己的 TTL。失败：无当前源权/过期/seq倒退丢弃并制动。 |
| [I30](../03_INTERFACES.md#i30) | InputSourceLeaseMirror（新增产品源表内部投影） | Gateway.InputSourceAdapter → RT Arbiter/ControlLeaseArbiter | 只读固定IPC | 使用既有合同的输入/证据；E03操作+有效velocity续源狗，默认1000ms。失败：失源移除当前优先级并要求I05撤权。 |
| [I05](../03_INTERFACES.md#i05) | ControlLease（内部资源独占） | Gateway Arbiter → RT只读镜像 | 特权IPC/只读SHM | 使用既有合同的输入/证据；TTL500ms/续租≤150ms【设计】。失败：撤旧资源权/过期保护，不等同I30。 |

**4.5.9 SystemGateAdapter 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [E09](../03_INTERFACES.md#e09) | /robot/system/state (SystemState / IF-TS-05) | state_machine → MC/平台 | 产品 Service/Topic（只在 Adapter 入口/出口） | 使用既有合同的输入/证据；Topic，事件+约1Hz心跳【依A拟定】。失败：NOT_READY/过期禁止新动作及正常运动准入。 |

**4.5.11 SafetyAdapter 的上游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [E13](../03_INTERFACES.md#e13) | /robot/mc/set_safety_limit (SetSafetyLimit / IF-SEC-06) | platform Safety → MC | 产品 Service/Topic（只在 Adapter 入口/出口） | 使用既有合同的输入/证据；Service事件。失败：越权放宽拒绝；不替代E_STOP。 |
| [E14](../03_INTERFACES.md#e14) | /robot/safety/status (SafetyStatus / IF-SEC-03) | platform Safety → MC/Task | 产品 Service/Topic（只在 Adapter 入口/出口） | 使用既有合同的输入/证据；Topic事件+1Hz心跳【依A拟定】。失败：失联按本地安全门控保护，不自解锁。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 4.6 下游接口（逐模块子表）

**4.6.1 ProductApiAdapter 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I01](../03_INTERFACES.md#i01) | ActionRequest / SetBehavior（领域请求） | Gateway.Adapter → PolicyManager | 内部定长RPC/队列 | 借此合同发布或影响后继模块；事件；外部timeout_ms转内部deadline_ns。失败：Session/ACL/lease/Graph不通过拒绝。 |
| [I22](../03_INTERFACES.md#i22) | MotionStatus 内部状态视图 | RT/安全/HAL → Gateway | 只读镜像 | 借此合同发布或影响后继模块；50Hz+事件。失败：过期标UNKNOWN，Adapter产E06。 |

**4.6.3 InputSourceAdapter 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I30](../03_INTERFACES.md#i30) | InputSourceLeaseMirror（新增产品源表内部投影） | Gateway.InputSourceAdapter → RT Arbiter/ControlLeaseArbiter | 只读固定IPC | 只管理产品 1000 ms source 表和镜像，不直接签发 I05。；E03操作+有效velocity续源狗，默认1000ms。失败：失源移除当前优先级并要求I05撤权。 |
| [I05](../03_INTERFACES.md#i05) | ControlLease（内部资源独占） | Gateway Arbiter → RT只读镜像 | 特权IPC/只读SHM | 借此合同发布或影响后继模块；TTL500ms/续租≤150ms【设计】。失败：撤旧资源权/过期保护，不等同I30。 |

**4.6.5 GatewayRpc 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I01](../03_INTERFACES.md#i01) | ActionRequest / SetBehavior（领域请求） | Gateway.Adapter → PolicyManager | 内部定长RPC/队列 | 借此合同发布或影响后继模块；事件；外部timeout_ms转内部deadline_ns。失败：Session/ACL/lease/Graph不通过拒绝。 |
| [I07](../03_INTERFACES.md#i07) | PrepareAction/LoadRunner | PolicyManager/Registry → Worker Loader | 有界IPC | 借此合同发布或影响后继模块；事件、准备期限。失败：schema/hash/asset错误拒绝加载。 |

**4.6.7 VelocityAdapter 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I02](../03_INTERFACES.md#i02) | BodyVelocityRef — Nav/Follow | Gateway.VelocityAdapter → RT Arbiter | DDS Adapter→固定IPC | Nav/Follow 产品速度经过来源授权/接收序号/单帧TTL 转为 I02，送 RT。；约10–50Hz；独立单包TTL。失败：source/seq/frame/lease/TTL错丢弃/制动。 |
| [I03](../03_INTERFACES.md#i03) | BodyVelocityRef — RC | Gateway.VelocityAdapter → RT Arbiter | 产品Adapter→固定IPC | 授权遥控器 RC 的产品速度转 I03，送同一 RT 入口。；约50Hz；独立短TTL。失败：高优先输入不等于安全权，失效制动。 |

**4.6.9 SystemGateAdapter 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I29](../03_INTERFACES.md#i29) | SystemGateSnapshot（新增内部只读门） | state_machine E09 + platform Safety → Gateway/RT | Adapter固定只读IPC | 验证 E09 状态权威与时效，形成固定只读系统门；不发布 E_STOP。；系统事件+约1Hz心跳【产品拟定】。失败：NOT_READY/过期禁新动作/正常运动。 |

**4.6.11 SafetyAdapter 的下游**

| ID | 已有合同 | Stage 1 定义的生产者→消费者 | 传输类型 | 本模块参与方式与失败 |
| --- | --- | --- | --- | --- |
| [I06](../03_INTERFACES.md#i06) | SafetyEvent/限制（本地域） | platform Safety/Gateway → mc_safety | 可信事件/IPC | 将安全限制/事件投递本地 mc_safety；全局 E_STOP 仍由 state_machine 负责。；异步，安全事件优先。失败：收紧/撤许可，不发布全局E_STOP。 |

**归属限制**：表内把静态引用或准备结果写在某模块的下游，并不意味着这个模块就是该 IPC 的实际发送者。真正的生产者/消费者只能以第3篇接口表为准；跨模块的作用只表示本章参与该接口的校验或数据准备。

## 4.7 与 MC 框架的连接

| 框架切面 | 只引用既有 E/I ID | 本章遵守的合同 |
| --- | --- | --- |
| 产品 API/鉴权 | E01–E08、I04 | Gateway 适配并执行 Session/幂等，产品唯一 external canonical。 |
| 速度与输入源 | I02/I03/I05/I30 | E03/E05 经产品来源与内部资源双重验证才到 RT。 |
| 系统/安全门 | I06/I29 | state_machine 为 E_STOP 权威，Gateway 只作门控镜像。 |

**接口事实源**：第3篇 `03_INTERFACES.md` 对所有 ID 的生产者、消费者、数据字段、单位、超时、拒绝和权威源作一次定义。模块表只给参与责任；不在模块章新增 RPC、消息或字段。不允许以“同章”“同进程”为理由绕过已经分配好的边界。

## 4.8 关键不变量、失败模式与审核阻断

| 不可破坏的不变量 | 典型故障注入 | 必须发生的结果 |
| --- | --- | --- |
| 产品 E 是唯一外部命名 | 将 SetBehavior 或 BodyVelocityRef 注册为第二套对外 Topic | 构建/接口扫描拒绝，SDK 只能见产品接口。 |
| 三条产品入口分流 | E05 速度误入 PolicyManager 或 E01 绕过 PM | 路径单元测试必须检测非法接线；不得直接操作 Runner。 |
| 输入源与内部资源租约相互独立 | E03 成功立即等同 I05 GRANTED | 拒正常速度，直到 I05 有效且 RT 复核。 |
| 系统态与本地保护互不越权 | Gateway 自行发布全局 E_STOP | 拒绝启动这种配置，审计并由 state_machine 决定全局状态。 |
| 受理与完成分离 | E01 返回 ACCEPTED 后立即写 switch_ready=true | 只由 I22 的真实运行状态投影 E02/E06。 |

**P0 上机阻断仍有效**：当前 V1.3 的 `can_exit` 在 `step()` 前封存 `READY`，然后模型可能挂死、NaN 或推进到不可中断 phase；RT 仍可能使用 25 ms 内的旧判断提交新 Epoch。本章没有修改该代码或协议，故不能把“已设计保护”说成“切换已安全”。涉及转态/动态平衡/实机运行的批准必须先关闭 P0，并在真实设备上分别验证 HAL/Safety 保护。

## 4.9 配置、资产、测试与证据

| 测试切面 | 输入/注入 | 通过条件或不能声称 |
| --- | --- | --- |
| 产品 API 兼容 | E01/E02/E03/E04/E05/E06/E07/E08 正向与非法请求 | 产品路由、字段翻译、状态映射与 ID 逐条对应。 |
| 输入源竞争 | rc/follow 同级/跨级抢占、MODIFY/DISABLE/DELETE/1000 ms 静默 | I30 与产品查询一致，I05 撤权和停车可追踪。 |
| 门控与鉴权 | E09 NOT_READY/失联、伪 source、错误 Session、请求重放 | 没有新 I01 正常受理、没有未授权速度投递。 |
| 背压 | 洪泛 E01、E05 乱序、订阅者 E06 变慢 | 队列有界、只留最新速度、RT 200 Hz 不被阻塞。 |
| E_STOP | E10→E12→E09，MC 独立 I06 保护 | 仅 state_machine 发布全局状态；不因通信故障等待回执。 |

**验收级别**：Schema、CI、Golden 和 SIL 只能证明软件合同；驱动器独立 watchdog、实时截止、真实摩擦/支撑、急停停止方式需设备 HIL/实际签发证据。资产示例中任何非 Collie 16 关节夹具均不可用于真实关节发令。

## 4.10 常见误解：回到 Running Example

1. “mc_gateway 就是 PolicyManager。”——Gateway 是进程边界，PolicyManager 仅负责离散动作编排；在站立请求中 Adapter 先于 PM。

2. “遥控器速度和 SetMcAction 是同一个 RPC。”——RC（授权遥控器/手柄）经 E03/E05、I30/I03 去 RT，不进入离散动作编排。

3. “E03 登记成功就能持续走 1000 ms。”——每帧速度 TTL/I05/SafetyLease 仍可能更早失效。

4. “平台 E_STOP 是 Gateway 自己的枚举。”——全局状态权威在 state_machine；MC 只读门控并执行本地保护。

**本章收口**：读者应能在 `quad_stand` 请求中指出本章实际位置、上游及下游 E/I ID、失败导致哪个“正常运动不准入”结果，并能说明为何这仍不构成实机批准。

# Collie 运控框架规划及方案设计（roboparty + SkillManager + SafetyMonitor）

左栏 L 指同包 HTML 源文件行。内嵌 SVG 文本保留于相应行。


## Collie 运控框架规划及方案设计 · L53

- L60 版本演进策略（v1.0 → 2.0 → 3.0）
- L61 架构设计（逻辑架构 / 核心业务流 / 关键接口 / 三方依赖）
- L62 环境准备（含通过 AI 修改工程的 Prompt 清单）
- L63 工具准备（HarmonyOS 遥控与维护 App + CLI）
- L64 测试验证步骤（详细命令 + 测试用例）
- L65 架构 2.0 设计（叠加层表达与编排演进）
- L66 架构 3.0 设计（迁移图寻路与多机型平台化）

### 1. 版本演进策略 · L70

- L72 整体演进遵循「先跑通、再增强、后泛化」的节奏，分三个版本逐步交付能力，每个版本有明确的触发条件与验收边界，避免提前为不确定的需求背架构债。
- L87 v1.0 / v1.1　跑通
- L89 v1.0
- L90 单技能 + 顺序切换
- L91 + 三档安全降级
- L92 v1.1
- L93 邻接校验 / 链式完成
- L94 物理门控 / 排队切换
- L95 约 38.5–57 KLoc
- L99 架构 2.0　增强（叠加 + 编排）
- L101 2.0（触发即启动）
- L102 OverlayProvider 叠加通道
- L103 task_engine 六件套编排进程
- L104 崩溃走 v1 直连链路兜底
- L105 增量约 11–23 KLoc
- L110 架构 3.0　泛化（寻路 + 平台化）
- L112 3.0（第二机型立项）
- L113 BFS 路径表寻路
- L114 编译期平台包 + 配置分层
- L115 （配置分层可提前至 v1.1）
- L116 增量约 4–6.5 KLoc
- L119 触发：出现「动作+表情/音效同步」或意图交互需求
- L120 触发：出现图上不可达组合
- L123 先跑通
- L124 再增强
- L125 后泛化
- L129 版本 | 演进思路 | 关键特性 | 工作量（KLoc） | 章节锚点
- L130 v1.0 / v1.1 跑通单技能链路 | 以最小侵入改造 roboparty，跑通「单活动技能 + 顺序切换 + 安全降级」闭环：SkillManager 相位机（ARMING / TRANSITION / ACTIVE）、SafetyMonitor 看门狗与三档降级链、unitree_hg 协议栈接入 As2W。v1.1 增补邻接可达性校验（allowed_from）、链式完成（next_on_complete）、物理门控（transition_done_when）与排队切换。 | - 多策略 ONNX 推理（PolicyContext） - 相位机切换协议（插值 + PD 增益渐变） - 独立看门狗线程 20ms + SOFT_DAMP 兜底 - TCP 遥控通道 + HarmonyOS App - 部署模型：单 native 进程五线程 | 约 46–67 （含 App，详见 2.8；自研狗替换专项 +7–10.5 另计，立项时启动） | 第 2 章
- L137 架构 2.0 多通道叠加与编排 | 从「单技能」走向「技能组合表达」：引入 OverlayProvider 叠加通道（表情 / 尾巴 / 喇叭等非 RL 位控层），task_engine 薄编排器（as2w_orchestrator 独立进程）把意图编译为六件套技能并行执行；控制进程线程与锁零变化，编排崩溃走 v1 直连链路兜底。 | - 六件套技能抽象（ActionSkill / MotorSkill / AudioSkill×2 / EmoticonSkill / BrightnessEnableSkill） - compose 掩码合成 + tau 总预算校验 - PARK 相位与无条件 detach 降级 - 意图库 intents/ 与完成汇总器 | 增量约 11–23 （编排层与意图库由专题文档设计另计，详见 6.4） | 第 6 章
- L144 架构 3.0 寻路与多机型平台化 | 从「技能组合」走向「规模化与泛化」：迁移图引入 via 边属性与装载期 BFS 预计算路径表，实现「一步不可达但物理应可达」的中转寻路；多机型支持走编译期平台包（CMake PLATFORM）+ 配置文件分层（robot_profile / obs_layout），不背运行时插件 ABI 冻结债。 | - route_planner 全对路径表 O(1) 查表 - path 执行队列（逐跳完整切换协议） - unreachable / rejected 语义分层 - 编译期平台包 + 阈值装载三纪律 - 配置分层可提前至 v1.1 实施 | 增量约 4–6.5 （详见 7.3） | 第 7 章

### 2. 架构设计 · L155


#### 2.1 方案选型 · L157

- L158 技术路线：以 roboparty 为基座改造 （ROS2/DDS 体系，标准 ament/colcon 工作空间，与 As2W 的 DDS 接口同源）。其 src/inference/ 已具备多策略 ONNX Runtime 推理（ PolicyContext 多策略架构、张量预分配、obs_manager）、安全代码骨架（ close_chain_safety_guard.hpp ）与 ROS2/DDS 体系，直接复用。传统 NMPC/WBC 模型控制栈不在本方案范围内。
- L160 模块 | 现状 | 动作 | 优先级
- L161 PolicyRunner（ONNX 推理） | ✅ 已有（src/inference/，多策略 PolicyContext） | 复用；增加技能元数据（skill.yaml）加载 | —
- L162 ObsBuilder（观测组装） | ✅ 已有（obs_manager.cpp） | 核对缩放系数与训练代码一致性（多模型 obs 一致，仅一份） | P0（核对）
- L163 unitree_hg LowCmd/LowState 协议栈 | ❌ 无（现有为 SOEM/EtherCAT，协议不同） | 新写：IDL 接入、CRC32 组包、mode_machine 握手、35 槽位零填充 | P0
- L164 SkillManager（技能状态机） | ❌ 无 | 新写：技能生命周期（核心新增） | P0
- L165 SafetyMonitor 加强 | 🔶 仅有镜头闭链安全（与本任务无关） | 新写整机安全层：lowstate 看门狗（P0）、降级链（P0）、姿态保护（P1） | P0/P1
- L166 遥控 / 维护 App | ❌ 无 | 新建 HarmonyOS HAP（ArkTS）：技能切换、急停、日志/状态监控 | P1

##### 与起源 T1 Pro 架构的差异对齐 · L169

- L170 本方案以 T1 Pro 运控软件架构为参考起源，按大模块归并列出能力差异（T1 Pro 机制概况见附表，逐项对位：mc ≈ 本方案 SkillManager + SafetyMonitor + PolicyRunner + RobotInterface 的组合，86 个 Runner so ≈ skill 数据包，task_engine ≈ 2.0 编排进程）：
- L172 大模块 | T1 Pro（起源） | Collie（本方案） | 差距与落地版本
- L173 输入源仲裁 | mc 内 InputManager：7 输入源、静态优先级（90/80/70）+ 1000ms 心跳失权 | v1 单输入源（遥控 App TCP 通道，200ms 超时归零） | 差距：多输入源并存与失权仲裁。 2.0 薄输入仲裁器收口（静态优先级 + 心跳失权，语义对齐）
- L179 任务编排 | task_engine 三合一：技能编译 + 运控请求仲裁 + 非运控副作用编排 | v1 无编排层（App 直连 SkillManager 单技能直切） | 差距：意图 → 技能组合编译。 2.0 薄编排器 + 意图库起步（as2w_orchestrator 独立进程，崩溃走 v1 直连兜底），语义覆盖主要面；编排策略的规模化运营能力不追平
- L185 技能执行体 | 86 个 Runner 插件 so（单 TID 换名 RR80、SessionPool PRESET/DYNAMIC≤10、组合 Runner 叠加：下肢 RL + 上肢 PD 位控） | v1 单活动技能 + skill.yaml 数据包 + 相位机切换；叠加组合无 | 差距：多技能并行叠加与会话池。 2.0 OverlayProvider 叠加通道 + compose 掩码合成 + 会话限载收口； 3.0 编译期平台包承接「技能即数据」的规模化装载（不追 so 动态插件形态，配置文件即插件）
- L191 技能间寻路 | action_ruler：动作图上寻路 + 两阶段退出 | v1 一步可达（allowed_from 邻接表一步校验），一步不可达直接拒绝 | 差距：中转路径规划。 3.0 route_planner BFS 全对路径表收口（O(1) 查表，语义可达性对齐；运行时间最短等优化不追平）
- L197 安全体系 | security_guard 常驻独立线程 50ms，与 mc 主链路解耦 | v1 SafetyMonitor 独立看门狗线程 20ms + 三档降级链 + 主循环卡死兜底 SOFT_DAMP | 语义已对齐 （同源设计：决策与执行分离、独立线程、降级单向）。差距在平台级安全认证与系统侧实时性权限背书，属产品化工程项，不在架构版本内
- L203 实时性底座 | iceoryx 零拷贝 + mc_main 36 线程全绑 CPU3（系统级实时保障） | DDS 局域网 50Hz + 单进程 5 线程、主循环 100Hz 绑大核（SCHED_FIFO 待验证，退化 SCHED_OTHER） | 差距：零拷贝总线和系统级绑核保障。 不计划追平 ——As2W 无同构系统侧支持，以软件看门狗 + 降级链兜底替代（5 章测试分层验证实时性上限）
- L209 多机型平台化 | 多机型参数包与插件生态（平台能力出厂完备） | v1 单机型硬编码（关节映射 / 阈值随代码） | 差距：跨机型复用。 3.0 编译期平台包（CMake PLATFORM）+ robot_profile / obs_layout 配置分层收口；生态规模化不追平

#### 2.2 逻辑架构 · L219

- L227 HarmonyOS PC（aarch64 · native 进程 · CPU 推理 · 无 NPU）
- L230 本体执行层（当前：宇树 As2W ｜ 终态：Collie 自研狗）
- L231 当前临时调试方案：低层控制板（unitree_hg 协议 · rt/lowcmd · rt/lowstate ｜ CRC32 ｜ 35 槽位 ｜ mode_machine 握手）
- L232 终态替换：CollieDrive 自研驱动（EtherCAT/CAN 关节直驱 · robot_profile 关节映射/限幅）——经 IRobotActuator 抽象接口热替换
- L236 As2W 遥控 App（ArkTS）
- L237 华为 MatePad mini（Wi-Fi 跨机接入）
- L238 技能切换 · 急停 · 状态监视 · 日志
- L240 CLI 工具 as2w_cli
- L241 脚本化测试 · 调试
- L244 遥控控制通道（TCP 鉴权接入：SWITCH / ESTOP / SET_CMD(手柄) / GET_STATUS / GET_LOG）
- L250 SkillManager（技能状态机）★新写
- L251 IDLE→ARMING→TRANSITION→ACTIVE→RETIRING
- L252 常驻型（走/跑/站）· 触发型（跳/翻滚/起身）
- L253 skill.yaml 元数据装载 ｜ ActionMux 输出
- L257 SafetyMonitor（独立安全模块）★新写
- L258 lowstate 看门狗（50ms）· 输出校验（NaN/限幅）
- L259 姿态保护（pitch/roll 超限）
- L260 降级链：stand → 软阻尼 → STOP（单向）
- L261 独立看门狗线程（与主循环解耦，主循环卡死不停守护）
- L265 强制迁移权
- L269 PolicyRunner（ONNX CPU 推理）✔复用 src/inference
- L270 walk·run·jump·stand·flip·standup 六策略常驻（Ort::Session 多实例）
- L271 共享 ObsBuilder（多模型 obs 一致 → 仅一份组装逻辑）
- L272 张量预分配 · 单次推理 <1ms
- L276 RobotInterface（unitree_hg 协议栈）★新写
- L277 LowCmd_ 组包：mode_pr / mode_machine 握手 / motor_cmd[35] 置零
- L278 CRC32 校验 · FOC/STOP 模式 · 双缓冲状态快照
- L282 激活技能选择
- L284 action + kp/kd
- L291 lowstate 时间戳/IMU
- L296 ESTOP
- L300 DDS 发布 rt/lowcmd
- L302 DDS 订阅 rt/lowstate
- L305 预编译第三方（直接使用，不重编）
- L306 libonnxruntime.so.1.21.0（Ubuntu/OHOS 双份）
- L307 CycloneDDS（roboparty 现有 OHOS 产物）
- L308 onnx 模型 ×6 · unitree_hg IDL
- L310 ★ = 本次新写　✔ = 复用现有代码　虚线 = 状态/校验数据流　实线 = 指令/数据主链路
- L312 设计要点：
- L314 SafetyMonitor 是与 SkillManager 并列的一等模块，拥有强制迁移权 （可越过状态机直接降级），安全逻辑不寄生在状态机里；
- L315 SafetyMonitor 逻辑与执行分离 ：决策逻辑（看门狗判定、降级链）是一份纯函数模块，由 独立看门狗线程 周期执行（默认 20ms），主循环只消费其裁决快照——主循环卡死时守护仍在运行，「安全监视与主循环同源但不同线程」（见 2.4(3) 接口与流程 C）；
- L316 所有策略常驻内存（ONNX 模型小、内存可忽略），切换只是「激活指针」迁移，无加载延迟；
- L317 多模型 obs 空间一致 → 共享 ObsBuilder 一份 + 每技能 skill.yaml 元数据，切换时无 obs 历史格式迁移问题；
- L318 本体执行层是可替换件，不是架构常量 ：当前宇树 As2W 仅为 临时调试载体 ，终态替换为 Collie 自研狗。

##### 本体替换方案：As2W → 自研狗驱动与控制接口 · L321

- L322 核心思路 ：RobotInterface 从「unitree_hg 协议专有实现」重构为「抽象执行接口 + 协议后端」，上层（SkillManager / SafetyMonitor / PolicyRunner / ObsBuilder）只依赖抽象接口，本体替换 = 换一个后端实现，控制链与安全链零改动。
- L324 层次 | 内容 | 说明
- L325 IRobotActuator 抽象接口 | sendCommand(action) / getState() / enterMode() / watchdog 超时语义 | 定义「下发指令 / 回读状态 / 模式握手 / 通信失联处置」四类语义；输出输入统一为关节坐标系下的 q/dq/tau/kp/kd 结构体——与 unitree_hg 的 35 电机槽位解耦，槽位映射下沉到后端
- L326 CollieDrive 自研驱动后端 （★新写） | 总线驱动（EtherCAT 主站或 CAN，按自研关节选型）· 关节编址与拓扑配置 · 限幅前置校验 · CRC/心跳 · 双缓冲状态快照 | 替代 unitree_hg 协议栈：不再有 mode_machine 黑盒握手与 35 槽位零填充惯例，指令按实际关节数下发；失联处置语义与 As2W 对齐（超时进入软件阻尼），SafetyMonitor 看门狗消费同一快照
- L327 robot_profile 配置层 （接 3.0 配置分层） | 关节映射 / 限幅表 / 默认姿态 / 看门狗时限 / obs 布局 | 本体差异全部进配置文件：as2w_profile.yaml 与 collie_profile.yaml 各一份，编译期 CMake PLATFORM 选择（即 3.0 平台包机制的首个真实受益场景）
- L328 SafetyMonitor / ObsBuilder 零改动 | — | 两者只消费「统一状态快照」，不感知本体——这是抽象接口的验收标准：换本体时安全链与观测链不改一行代码、只换驱动后端与配置文件
- L331 工作量评估 （自研狗立项时的新增项，按当前口径）：
- L333 新增模块 | 范围 | 预估（KLoc）
- L334 IRobotActuator 接口抽象重构 | RobotInterface 拆出抽象接口 + unitree_hg 后端适配（含回归测试） | 1 – 1.5
- L335 CollieDrive 驱动后端 | 总线驱动（EtherCAT/CAN）· 编址拓扑 · 限幅前置 · 心跳与失联处置 · 双缓冲快照 | 4 – 6
- L336 robot_profile 本体配置包 ×2 | as2w / collie 两份配置 + 装载校验 + 配置指纹 | 0.5 – 1
- L337 驱动层测试 | 总线回环仿真（L1）· 半实物台架（L3）· 失联注入用例 | 1.5 – 2
- L338 合计 | — | 约 7 – 10.5 KLoc

#### 2.3 核心业务流 · L341


##### 流程 A：主控制循环（100Hz 策略 / 按协议下发 lowcmd，UML 序列图） · L343

- L350 as2w_control 主循环线程（绑大核）
- L353 RobotInterface
- L354 ObsBuilder（共享）
- L355 PolicyRunner
- L356 SafetyMonitor
- L357 SkillManager
- L365 loop［每 10ms / 100Hz］
- L368 1. latestState() 取双缓冲快照（无锁）
- L370 2. tick(t)：lowstate 新鲜度检查
- L371 过期>50ms → 看门狗降级
- L373 3. build(lowstate, cmd) → obs 向量
- L375 4. infer(obs) → action[12]（单次 <1ms）
- L377 5. validateAction(action)：NaN/限幅/计数
- L378 连续 3 帧异常 → 强制迁移（降级链）
- L380 6. ActionMux 按相位输出（过渡相位 = lerp 插值 + PD 渐变）
- L382 7. output()：action + kp/kd
- L384 8. pack(action, kpkd)：CRC32 + mode_machine 回填 + 35 槽位置零
- L386 9. publish(LowCmd) → DDS 发布 rt/lowcmd → As2W
- L388 任一步被 SafetyMonitor 拦截（send=false）→ 本周期不发布正常 lowcmd
- L389 软阻尼指令仍经同一条 pack/publish 路径下发

##### 流程 B：技能切换协议（walk → flip 翻跟头，UML 序列图） · L393

- L399 遥控 App / 用户
- L400 SkillManager
- L401 PolicyRunner
- L402 SafetyMonitor
- L411 1. SWITCH "flip"（一键翻跟头）
- L413 2. 前置条件校验：姿态站立？lowstate 正常？
- L415 OK / 拒绝（携带原因返回 App）
- L417 ARMING
- L418 obs 历史缓冲区预填
- L420 3. 当前真实状态 + default_pose 预填
- L422 TRANSITION ~0.2s
- L423 动作 = lerp(walk 末帧, flip 输出)
- L424 kp/kd 同步 lerp 渐变
- L426 插值期照常下发 lowcmd
- L428 ACTIVE
- L429 flip 策略全权输出（100Hz）
- L431 4. flip.infer(obs)
- L433 lowcmd 持续下发
- L435 5. 触发型结束条件：落地稳定 / 超时(3s) / 侧翻检测
- L438 6. 自动迁移回 "stand"（不等人工指令）
- L440 7. 上述全相位输出均经 SafetyMonitor.validateAction() 裁决
- L441 （每周期下发链路：validateAction 裁决 → rt/lowcmd → As2W，与技能无关，见流程 A，本图不重复）
- L443 任意时刻强制迁移
- L444 断流/异常/姿态超限
- L445 覆盖左侧全部流程

##### 流程 C：安全降级链（UML 序列图） · L449

- L455 触发源
- L456 SafetyMonitor（裁决）
- L457 看门狗线程 20ms
- L458 RobotInterface
- L465 断流>50ms / 输出连续异常 / 姿态超限 / ESTOP
- L467 1. 事件触发
- L468 2. 按当前状态判定起始档位（降级只进不退）
- L470 第 1 档：策略级回退
- L471 切 stand 技能尝试站稳
- L473 forceTransition("stand")
- L475 第 2 档：软阻尼
- L476 FOC：kp=0 · kd=阻尼值 · tau=0
- L477 机器人缓缓趴下
- L479 仍异常 → 下发软阻尼 lowcmd
- L481 第 3 档：硬停 STOP
- L482 mode=0x00
- L484 软阻尼失效 / 人工长按急停 → STOP
- L486 ⚠ 降级单向由软到硬，严禁颠倒
- L487 翻跟头腾空时直接硬停 = 失力砸地，比软阻尼更危险
- L488 看门狗线程独立于主循环保活：主循环超过 3 周期未消费裁决 → 直接 SOFT_DAMP（主循环卡死视为失控）

#### 2.4 关键接口 · L494


##### (1) RobotInterface（新写） · L495


HTML L496 代码/原文

~~~~text
class As2wRobotInterface {
public:
    // 启动握手：读 lowstate 获取 mode_machine，失败则拒绝进入控制态（防静默无响应）
    bool handshake();                                    // 断言 mode_machine 一致
    const LowState& latestState() const;                 // 双缓冲快照（线程安全）
    void publish(const LowCmd& cmd);                     // 组包+CRC+发布
    static uint32_t crc32(const LowCmd& cmd);            // 覆盖范围与字节序须对照 unitree_sdk2 源码核对
};
struct LowCmd {   // 对应 unitree_hg::msg::dds_::LowCmd_
    uint8_t  mode_pr      = 0;      // 无特殊关节保持 0（宇树算法处理），显式声明不依赖默认
    uint8_t  mode_machine = 0;      // 每次 handshake 从 lowstate 读取回填
    MotorCmd motor_cmd[35] = {};    // 未使用槽位显式置零（mode=0x00, 其余 0）
    uint32_t crc           = 0;     // CRC32（poly 0x04C11DB7，覆盖范围待与 SDK2 核对后固化）
};
struct MotorCmd { uint8_t mode; float q, dq, tau, kp, kd; uint32_t reserve; };
// 力矩合成: tau_out = tau_ff + kp*(q_des - q) + kd*(dq_des - dq)
~~~~


##### (2) SkillManager（新写） · L515


HTML L516 代码/原文

~~~~text
enum class SkillPhase { IDLE, ARMING, TRANSITION, ACTIVE, RETIRING };
enum class SkillType  { PERSISTENT, TRIGGERED };   // 走路/站立=常驻型；跳跃/翻滚/趴起=触发型

class SkillManager {
public:
    void registerSkill(const SkillDef& def);       // 启动时按 skills/ 目录装载（含 allowed_from 邻接校验）
    bool requestSwitch(const std::string& name);    // 遥控/CLI 调用；校验 allowed_from + 运行时前置条件
    void tick(double dt);                          // 主循环内驱动：相位推进、结束条件判定
    const ActiveOutput& output() const;            // 给 ActionMux：动作 + 当前相位
private:
    // SafetyMonitor 持有本接口引用，具备强制迁移权：
    friend class SafetyMonitor;
    void forceTransition(const std::string& target, FallbackLevel level);
    // —— v1.1 排队切换：目标导向的「报目标，中间衔接自动处理」——
    // requestSwitch 不满足 allowed_from 时不立即拒绝：请求挂起（单队列，最多 1 条），
    // 技能完成 / next_on_complete 迁移瞬间检查挂起请求是否对新状态合法，合法则吸收；
    // 挂起超过 5s 未被吸收自动撤销并回报 App（原因 "stale"）。降级期间队列无条件清空。
    struct PendingSwitch { std::string target; double ts; } pending_;
};

struct SkillDef {
    std::string name;                 // "walk" / "flip" / ...
    std::string onnx_path;
    SkillType   type;
    std::vector<float> default_pose;  // 12 维，ARMING 预填基准
    std::vector<float> kp, kd;        // 技能 PD 增益
    std::vector<float> joint_lower, joint_upper;  // 关节限位
    float transition_time = 0.2f;     // 过渡期时长(s)
    float max_duration = -1.0f;       // 触发型技能超时（翻跟头约 2–3s）
    bool  attitude_guard_enabled = true;  // 翻滚/跳跃技能腾空段置 false
    // —— v1 增补：切换可达性与链式完成（启动时构建邻接表，非法路径装载期拒绝）——
    std::vector<std::string> allowed_from;  // 允许从哪些技能切入（空 = 仅 IDLE 起始；stand 为通用目标可省）
    std::string next_on_complete;           // 触发型正常完成后自动迁往（缺省 "stand"，与 max_duration 降级出口分离）
    // —— v1 增补：物理完成门控（TRANSITION 从纯时钟改为「最短时长 + 条件判定」）——
    std::string transition_done_when;      // 如 "joint_err < 0.05 && attitude_upright"；空 = 纯时钟判定
};
~~~~

- L554 输出结构（ActionMux 的载体）从单源直出演进为 带槽位掩码的通道结构 ，v1 仅有一个基座通道（掩码 = 12 腿关节），为叠加层预留多源汇聚能力（详见 2.9 架构 2.0 ）：

HTML L555 代码/原文

~~~~text
struct ChannelOutput {                 // 按全槽位（35）索引
    float q_des[35], dq_des[35], tau_ff[35], kp[35], kd[35];
    std::bitset<35> mask;              // 本通道拥有的槽位；未拥有槽位由 pack 阶段置零兜底
};
// v1：ActionMux::compose(base, overlays) 中 overlays 恒为空，输出即 base；
// 合成规则（为 2.0 预置）：配置期拒绝重叠掩码；叠加通道写 mask 外槽位 = 丢弃本帧输出 + 断言；
// 合成结果作为整体过 SafetyMonitor::validateAction（唯一安全闸门，不做 per-channel 校验）。
~~~~


##### (3) SafetyMonitor（新写，独立模块） · L565


HTML L566 代码/原文

~~~~text
// 执行模型：判断逻辑为纯函数模块 + 独立看门狗线程（默认 20ms 周期）。
// 「同源不同线程」：状态快照与降级语义与主循环共享一份（双缓冲无锁），
// 但守护执行不依赖主循环存活——主循环卡死时看门狗照常触发降级。
class SafetyMonitor {
public:
    void onLowState(const LowState& s);   // DDS 回调：刷新看门狗计数器（线程安全）
    void startWatchdogThread();            // 启动独立看门狗线程（20ms 周期）
    CheckResult latestVerdict() const;     // 主循环每周期消费的裁决快照（无锁读）
    CheckResult validateAction(const std::vector<float>& action); // NaN/限幅/计数降级
    // 三项能力（改造项）：
    //   [P0] lowstate 看门狗: now - last_recv > 50ms → 停发 lowcmd + 降级
    //   [P0] 降级链:      stand → 软阻尼(kp=0,kd=阻尼,tau=0) → STOP(0x00)
    //   [P1] 姿态保护:    |pitch|或|roll| > 阈值(技能可配豁免) → 强制迁移
    // 看门狗线程兜底：主循环超过 3 个周期（30ms）未消费裁决快照 →
    //   直接触发 FallbackLevel::SOFT_DAMP（主循环卡死视为失控，不等它）
};
struct CheckResult { bool send; bool force_fallback; FallbackLevel level; std::string reason; };
~~~~


##### (4) skill.yaml（技能元数据文件，每技能一份） · L586


HTML L587 代码/原文

~~~~text
# skills/flip/skill.yaml
name: flip
type: TRIGGERED
onnx: models/flip.onnx
default_pose: [0.0, 0.9, -1.8,  0.0, 0.9, -1.8,  0.0, 0.9, -1.8,  0.0, 0.9, -1.8]
kp: [60.0, 60.0, 60.0, ...]      # 12 项
kd: [3.0, 3.0, 3.0, ...]
joint_lower: [...]; joint_upper: [...]
transition_time: 0.2
max_duration: 3.0                # 触发型：超时强制迁移（降级出口）
attitude_guard_enabled: false    # 腾空段豁免姿态保护
next_on_complete: stand          # 正常完成后的链式迁移目标（与 max_duration 降级分开记录）
allowed_from: [stand, walk, run] # 可达性声明：仅这些技能 ACTIVE 时允许切入 flip
                                # （装载期构建邻接表；非法组合直接拒绝装载）
transition_done_when: ""        # 物理完成门控（空 = 纯时钟）；示例 "joint_err<0.05 && attitude_upright"
action_scale: 0.25               # 策略输出缩放（与训练侧一致）
joint_map: [0,1,2, 3,4,5, 6,7,8, 9,10,11]   # 训练 URDF 顺序 → lowcmd motor_cmd 下标
~~~~


#### 2.5 三方依赖 · L607

- L609 依赖 | 版本建议 | 用途 | HarmonyOS 交叉编译要点
- L610 onnxruntime | ≥1.17（roboparty 现用 1.21） | 策略 CPU 推理 | CMake 指定 OHOS NDK toolchain 编静态库；启用 XNNPACK/MLAS；MLP 策略单次推理 <1ms，无 NPU 非瓶颈
- L611 CycloneDDS（或 FastDDS） | 与 roboparty 现有一致 | rt/lowcmd / rt/lowstate 通信 | 沿用 roboparty 已验证的 OHOS 交叉编译产物；QoS 按宇树推荐配置
- L612 unitree_hg IDL（LowCmd_/LowState_/MotorCmd_/MotorState_） | 随 As2W 固件 | 消息定义与序列化 | IDL 生成 C 结构体（ CycloneDDS idlc）或手写 POD 结构体 + 对齐校验； CRC32 覆盖范围/字节序对照 unitree_sdk2 源码
- L613 yaml-cpp 或简易 KV 解析 | ≥0.7 | skill.yaml / 安全配置装载 | 纯 CMake 工程，直接交叉编译
- L614 OHHOS NDK / SDK | 与 HarmonyOS PC 系统匹配 | native 进程构建部署 | hdc 推送到 /data/ 运行；实时线程绑大核（sched_setaffinity + SCHED_FIFO，需权限申请）
- L615 DevEco Studio | 匹配系统 API 版本 | 遥控/维护 HAP App 开发 | ArkTS UI + native RPC/Socket 通道

#### 2.6 roboparty obs 改造与 skill 详细说明 · L619


##### (1) 现有 obs 管线盘点（src/inference 现状） · L621

- L622 roboparty 现有的观测组装链路： RobotInterface 维护 joint_q_/joint_vel_/joint_tau_ （按 URDF 维度索引，motor2urdf_ 映射）→ obs_manager.cpp 组装推理输入。改造的核心认知是：
- L624 现有 obs 管线是为 lens/双足构型服务的 ：包含闭链映射（close_chain_mapping）、踝/躯干解耦（decouple_lens_ankle / decouple_torso_lens）、电机符号翻转等 lens 专属逻辑——这些在 As2W（12 关节四足、开链、直驱）场景下 全部不适用 ；
- L625 obs 空间由训练代码决定，不由框架决定 ：你的多个模型 obs 一致，部署侧要做的是把训练时 compute_observations() 的组装逻辑逐行翻译成 C++，并与现有 obs_manager 的通用部分（IMU 读取、时间对齐、历史缓冲）对接；
- L626 因此 obs 改造 = 保留 RobotInterface/obs_manager 的骨架（线程安全、双缓冲、频率调度），替换其数据源与组装公式 。

##### (2) obs 数据源改造：lens 电机 → As2W lowstate · L629

- L630 RobotInterface 现有 interface_type 多态设计（robot_interface.cpp 中 lens_sdk / actuator_sdk 分支），改造沿用该模式新增 As2W 分支， 不做大改 ：

HTML L631 代码/原文

~~~~text
robots/as2w/config.yaml（新增机器人配置，沿用现有 robots/ 目录机制）
  interface_type: as2w_dds          # 新增接口类型，与 lens_sdk/actuator_sdk 平级
  joint_names: [FR_hip, FR_thigh, FR_calf,
                FL_hip, FL_thigh, FL_calf,
                RR_hip, RR_thigh, RR_calf,
                RL_hip, RL_thigh, RL_calf]   # 训练 URDF 顺序
  motor_cmd_map: [...]              # joint_names[i] → lowcmd motor_cmd[35] 下标（待宇树表）
  obs_layout: <按训练代码逐项填写>

RobotInterface 内部改造（as2w_dds 分支）：
  输入侧：joint_q_[i]      = lowstate.motor_state[motor_cmd_map[i]].q
          joint_vel_[i]    = .dq
          joint_tau_[i]    = .tau_est
          base_ang_vel     = lowstate.imu_state.gyroscope          # 基座系
          gravity_proj     = R(quat)^T · [0,0,-1]                  # quat 序列按训练代码（wxyz/xyzw）
          base_linear_vel  = ⚠ lowstate 通常不含基座线速度——若训练 obs 用了它，须加估计器或改用不依赖它的 obs 变体（详见下）
  输出侧：action → q_des = default_pose + action * action_scale
          ↓ 经 joint_map 反查 motor_cmd 下标 → MotorCmd_{mode=0x01, q=q_des, dq=0, tau=tau_ff, kp, kd}
  跳过项：所有 close_chain_* / decouple_* / motor 符号翻转调用（As2W 开链直驱，恒等映射）
~~~~


##### (3) 历史观测缓冲改造（切换协议的载体） · L657

- L658 四足 RL 策略训练侧常见「obs 拼最近 N 帧历史」（N=3~15）或 GRU 隐状态。改造点：
- L660 若为 帧堆叠型 ：obs_manager 的历史环形缓冲每技能一份（内容格式相同所以结构共享，仅数据独立）；SkillManager 在 ARMING 相把历史帧全部以当前真实状态预填——这是「切换不跳变」的机制本体；
- L661 若为 GRU 型 ：SkillManager 在 ARMING 相重置隐状态 h为零或用当前 obs 前向一次「热身」；
- L662 若为 单帧型 （无历史）：历史缓冲改造可整体跳过，切换协议只剩动作插值 + PD 渐变。

##### (4) skill 定义与技能目录详解 · L665

- L666 技能 = 一个 onnx 策略 + 一份 skill.yaml 元数据 + （可选）技能专属后处理 。六个技能分两类管理：
- L668 技能 | 类型 | obs 指令段含义 | default_pose（趴姿基准） | 结束条件
- L669 stand | 常驻 PERSISTENT | vx=vy=wyaw=0 | 站立位（约 hip=0, thigh=0.9, calf=-1.8） | 无（被切走时 RETIRING）
- L670 walk / run | 常驻 PERSISTENT | 手柄摇杆 → vx, vy, wyaw | 同上 | 无
- L671 standup（趴→站） | 触发 TRIGGERED | 零指令 | 趴地关节角 （起点即机身贴地构型） | 高度到位 + 姿态回正 → 自动迁 stand；超时 5s 降级
- L672 jump | 触发 TRIGGERED | 触发即锁定零指令 | 站立位 | 落地稳定判定（足端接触 + |dq|<阈值）→ stand；超时 3s
- L673 flip（翻跟头） | 触发 TRIGGERED | 触发即锁定 | 站立位 | 落地稳定 / 超时 3s / 侧翻检测（roll>90°）→ 软阻尼
- L675 skill.yaml 字段语义与技能生命周期对应关系（与 1.4(4) 接口定义配套）：
- L677 default_pose ：该技能「零动作输出」对应的关节角。standup 的 default_pose 是趴姿——策略从这里学起，所以 ARMING 预填必须用它而不是站立位；
- L678 type: TRIGGERED + max_duration ：触发型技能的保险丝，超时强制迁移，杜绝「翻跟头卡在空中相位无限输出」；
- L679 attitude_guard_enabled: false （flip/jump）：腾空段俯仰/横滚天然超限，姿态保护必须豁免，落地后（足端接触恢复）自动重新启用；
- L680 action_scale + joint_map ：与 (2) 中 obs 三查同源，加载时校验与 onnx 输出维度一致（12），不一致拒绝装载；
- L681 allowed_from ： 可达性声明 ——本技能只能从列表中的技能态迁入（空 = 仅 IDLE 起始）。装载期汇总所有技能的 allowed_from 构建邻接表，孤立点/悬空引用直接拒绝装载；运行期 requestSwitch 先查当前态是否在目标技能的 allowed_from 中，不满足回报 "rejected"（不会自动找中转路径——中转规划留给 2.0 演进，见第 5 节）；
- L682 next_on_complete ： 链式完成声明 ——触发型技能自然完成（物理判定通过，非超时）后的自动迁移目标，缺省 stand。与 max_duration 超时降级出口分离：完成链走正常切换协议（含 ARMING/TRANSITION），超时链直接走降级路径（无过渡插值），两条出口在状态机上不共用节点；
- L683 transition_done_when ： 物理完成门控 ——TRANSITION 相位的结束条件表达式（如 "feet_contact AND |dq|<0.5"）。空值 = 纯时钟（现固定 0.2s）；非空时取「最短 0.2s 且条件满足」双门限，并设 1s 超时上限——条件迟迟不满足则按时钟强制迁入，避免 TRANSITION 相位无限期驻留。
- L684 装载流程： skills/<name>/ 目录扫描 → yaml 解析 → onnx 加载（复用现有 PolicyContext）→ 维度/顺序自检 → 注册进 SkillManager。任一技能装载失败不影响其他技能，但 stand 装载失败则整个进程拒绝进入控制态 （降级链第一档无处可退）。

##### (5) obs/skill 改造对应的 AI Prompt（补充 Prompt 7） · L687


HTML L690 代码/原文

~~~~text
阅读 roboparty src/inference 的 robot_interface.{hpp,cpp} 与 obs_manager.cpp，
现有 interface_type 多态（lens_sdk/actuator_sdk 分支，见 robot_interface.cpp:188 附近）。
改造如下：
1. 新增 interface_type: "as2w_dds" 分支：输入从 As2wInterface（见 Prompt 1）的
   lowstate 快照填充 joint_q_/joint_vel_/joint_tau_/IMU；输出 action 按公式
   q_des = default_pose + action * action_scale 组包 MotorCmd 后交 As2wInterface 发布；
2. as2w_dds 分支下所有 close_chain_*/decouple_*/motor_sign 调用走恒等路径
   （开链直驱，不删原有 lens 代码，用 interface_type 分支隔离）；
3. robots/as2w/ 新建机器人配置（interface_type/joint_names/motor_cmd_map/obs_layout）；
4. obs_manager：obs 组装公式独立成 As2wObsBuilder 函数，各项缩放/顺序/四元数约定
   用 config 中 obs_layout 表驱动（附：训练侧 compute_observations 源码——投喂时粘贴）；
   与训练侧逐项对照并在注释中标注源码行号；
5. 历史观测缓冲按 config 的 history_frames 参数化（帧堆叠型）；
6. skills/ 目录装载：yaml 解析 + onnx 加载（复用 PolicyContext）+ 启动自检
   （维度匹配、joint_map 完备性、stand 技能必须存在否则 abort）；
7. 开机自检命令 as2w_control --check-joints：逐关节小幅正弦激励并打印
   反馈与 joint_names 映射核对表。
给出 gtest：obs 组装与训练侧 Python 输出的数值一致性用例
（录制同一状态序列，C++ 与 Python 输出逐元素 diff < 1e-5）。
~~~~


#### 2.7 推理策略运行与 skill 切换过程（活动图） · L713

- L727 进程启动：扫描 skills/ 目录
- L728 装载 skill.yaml + onnx（复用现有 PolicyContext）
- L733 启动自检：onnx 输出维度=12、joint_map 完备
- L734 action_scale 与训练侧一致、stand 技能必须存在
- L739 自检通过？
- L741 否
- L743 打印失败项，进程退出
- L744 （退出码非 0，不进控制态）
- L750 是
- L754 初始化 As2wInterface：订阅 rt/lowstate
- L755 读 mode_machine 对齐后创建 rt/lowcmd publisher
- L760 首帧到达且 mode_machine 对齐？
- L762 否
- L764 等待重试 3s
- L765 仍失败则退出（协议不通不冒险）
- L771 是
- L775 进入 IDLE：kp=0 / kd=阻尼 / tau=0（软支撑不发力）
- L780 等待遥控指令：SWITCH / SET_CMD / ESTOP
- L785 指令类型？
- L789 SET_CMD：仅更新速度指令
- L793 ESTOP
- L795 ESTOP：立即执行降级链
- L796 （软阻尼，不走过渡插值）
- L801 SWITCH
- L805 SkillManager 校验：技能已装载？当前状态允许切换？
- L806 （flip / jump 仅 ACTIVE 且姿态正常时允许触发）
- L811 校验通过？
- L813 否
- L814 拒绝并回包原因，保持当前技能
- L817 是
- L821 ARMING：用目标技能 default_pose 预填 obs 历史 N 帧
- L822 GRU 型重置隐状态；SafetyMonitor 检查姿态 / 通信 / 温度
- L823 （standup 用趴姿基准，不是站立位）
- L828 ARMING 通过？
- L830 否
- L831 回退 IDLE 或保持原技能
- L834 是
- L838 TRANSITION（0.2s）：动作输出 lerp 插值
- L839 kp / kd 按目标技能配置同步渐变（避免力矩跳变）
- L844 ACTIVE：进入 100Hz 控制循环
- L849 loop [100Hz]
- L853 读 lowstate 快照 → 看门狗计时检查
- L858 超时 / NaN / 姿态超限？
- L860 是
- L863 否
- L867 组装 obs（As2wObsBuilder：表驱动缩放 / 顺序 / 四元数）
- L872 ONNX 推理 → action[12]（CPU，单次 <1ms）
- L877 SafetyMonitor.validateAction：NaN / 限幅 / 连续异常计数
- L882 q_des = default_pose + action × action_scale
- L883 → MotorCmd 组包 + CRC32 → publish rt/lowcmd
- L888 触发型结束条件 / max_duration？
- L890 是 → 自动迁移 stand
- L893 否
- L897 收到新 SWITCH？
- L899 是
- L901 否，继续下一周期
- L905 降级链（SafetyMonitor 强制迁移）
- L906 ① stand（技能可用时）
- L907 ② 软阻尼：kp=0 / kd=阻尼 / tau=0
- L908 ③ STOP 硬停（仅最后手段）
- L909 由软到硬，严禁颠倒
- L910 触发源：看门狗 / NaN / 姿态 / ESTOP
- L911 每次降级写日志并上报 App

#### 2.8 模块划分与工作量评估（KLoc） · L915

- L916 按「推理 / 安全 / skill / 运维 App」四类主体拆分，另加协议栈与通道服务。拆分原则： 难度最高、状态最复杂的 SkillManager 单独成模块 （独立目录 + 独立 CMake target + 独立单测），只通过 2.4 定义的接口契约与外部交互；SafetyMonitor 同理，仅依赖 lowstate 快照与 action 校验接口，可注入故障做单测。
- L918 模块 | 职责边界 | 交付物 | 代码量（KLoc） | 复杂度 | 可并行
- L919 unitree_hg 协议栈 + As2wInterface | IDL 结构体、CRC32 组包校验、mode_machine 握手、35 槽位零填充、lowstate 解析与快照 | as2w/ 目录（接口层） | 6 – 8 | 高（协议细节需抓包验证） | 与安全模块并行
- L920 本体替换专项（自研狗立项时） | IRobotActuator 接口抽象重构（unitree_hg 后端适配）+ CollieDrive 自研驱动后端（EtherCAT/CAN 总线 · 编址拓扑 · 限幅前置 · 失联处置）+ robot_profile 本体配置包 ×2 + 驱动层测试（回环仿真 / 台架 / 失联注入） | 接口抽象层 + collie_drive/ 后端 | 7 – 10.5 | 高（总线驱动为全新领域） | 依赖协议栈接口定义（复用 IRobotActuator 抽象）
- L921 推理层（ObsBuilder + PolicyRunner 适配） | As2wObsBuilder 表驱动组装、多策略上下文复用、skill 装载自检、数值一致性校验 | as2w_obs_builder.* 、改造后的 obs_manager | 5 – 7 | 中（复用现有 ONNX 封装） | 依赖协议栈接口定义
- L922 SkillManager（单独剥离） | 技能生命周期状态机、ARMING/TRANSITION/ACTIVE 相位、过渡插值与增益渐变、触发型超时迁移、skill.yaml 解析； allowed_from 邻接表校验、排队切换（pending_ 单队列 + 5s 撤销）、transition_done_when 物理门控（双门限 + 1s 上限）、ChannelOutput{mask} 输出结构 | skill/ 独立 target + 单测 | 9 – 13.5 | 最高 | 可与协议栈并行（接口先行）
- L923 SafetyMonitor（单独剥离） | lowstate 看门狗、降级链三档、姿态保护与腾空豁免、NaN/限幅/连续异常计数、强制迁移权； 独立看门狗线程（20ms + 双缓冲裁决快照）与主循环卡死兜底 | safety/ 独立 target + 注入测试 | 4.5 – 7 | 高（逻辑简单但正确性要求极高） | 可与协议栈并行
- L924 遥控通道服务 | TCP server（0.0.0.0 监听）、token 鉴权、命令分发（LIST_SKILLS/SWITCH/ESTOP/GET_STATUS/GET_LOG/SET_CMD）、指令超时归零 | remote/ 模块 | 2.5 – 3.5 | 中 | 依赖 SkillManager 接口
- L925 运维 CLI 与工具 | --check-joints 激励自检、日志缓冲、状态导出、skill 目录校验工具 | 命令行子命令 | 1.5 – 2.5 | 低 | 随时可做
- L926 遥控 / 运维 App（ArkTS） | 技能九宫格、急停、状态监视、日志、手柄输入与键位映射、TCP 通信层 | HarmonyOS HAP | 10 – 15 | 中（UI 量大，逻辑简单） | 与 PC 侧完全并行
- L927 测试工程 | gtest 单测（状态机/安全/obs 数值）、仿真闭环 harness、故障注入工具 | test/ 目录 | 7.5 – 10 | 中 | 随各模块同步
- L928 合计 | — | — | 约 53 – 77.5 KLoc （不含测试约 45.5 – 67.5；其中本体替换专项 7 – 10.5 于自研狗立项时启动，As2W 阶段小计 46 – 67） | — | —

#### 2.9 部署模型与运行时进程/线程模型 · L932


##### (1) 部署模型（部署哪些包、部署到哪） · L934

- L935 产物按「HarmonyOS PC / MatePad mini / As2W」三个物理节点划分，PC 侧收敛为 一个 native 进程产物 + 一套数据目录 ：
- L937 节点 | 部署物 | 来源 | 部署位置
- L938 HarmonyOS PC | as2w_control （唯一 native 可执行） | roboparty inference 包改造产物（skill/、safety/、as2w/、remote/ 均编入，见 2.8） | /data/as2w/bin/
- L939 技能资产： skills/ （6 组 skill.yaml + 6 个 onnx） | 训练侧导出 + 本方案 yaml schema | /data/as2w/skills/
- L940 配置与脚本： as2w.yaml 、 deploy.sh | 本方案第 2 节 | /data/as2w/
- L941 预编译库： libonnxruntime.so.1.21.0 、CycloneDDS OHOS 产物 | roboparty thirdparty（ 均不重编 ，直接安装） | /data/as2w/lib/ （rpath 或 LD_LIBRARY_PATH）
- L942 MatePad mini | 遥控/运维 HAP（ArkTS + TCP 通信层） | DevEco Studio 构建 | HAP 安装（hdc install 或应用市场侧载）
- L943 As2W | 无部署物 （本体只作为 DDS 对端） | — | —

##### (2) 运行时进程模型 · L947

- L949 进程 | 节点 | 说明
- L950 as2w_control | HarmonyOS PC | 单进程承载全部控制功能 （推理/状态机/安全/遥控通道/日志），hdc shell 手动或脚本拉起，绑大核（ taskset ），不做守护进程化（崩溃即整机退出——进程消失后 As2W 收不到 lowcmd 自动进本体安全态，这是设计内行为而非事故，见 F08）
- L951 遥控/运维 App | MatePad mini | 独立设备独立进程，与 PC 仅通过 TCP 跨机连接（Wi-Fi），App 崩溃不影响控制（指令超时归零语义兜底，见 F14/F15）
- L952 CLI（ as2w_cli ） | HarmonyOS PC | 调试期临时进程，连接同一 TCP 通道，不发独立进程形态上线
- L954 单进程选择理由：功能面窄（6 技能、单控制频率 100Hz）、进程间隔离需求为零（安全守护以线程级隔离达成，见下），多进程反而引入跨进程时延与部署复杂度；未来 App/编排扩展发生在 PC 进程之外，不冲击该模型。

##### (3) 运行时线程模型（as2w_control 内） · L956

- L958 线程 | 周期/触发 | 调度与绑核 | 职责
- L959 主控制循环线程 | 100Hz 定周期 | 绑大核；SCHED_FIFO 或 SCHED_OTHER+nice（按 4.2 实时性验证结论二选一） | obs 组装 → ONNX 推理 → SkillManager tick（相位机/插值/ActionMux）→ 消费 SafetyMonitor 裁决 → validateAction → publish rt/lowcmd。 所有可变控制状态的唯一属主 （技能相位、pending_、ChannelOutput），杜绝数据竞争
- L960 SafetyMonitor 看门狗线程 | 20ms 定周期 | 普通优先级（不抢主循环），与主循环不同核亦可 | 纯函数裁决（lowstate 看门狗 50ms/姿态/降级链）+ 双缓冲裁决快照发布；兜底主循环卡死（3 周期 30ms 未消费 → 直接 SOFT_DAMP，见流程 C）
- L961 DDS 监听线程 | 事件驱动（lowstate 到达，50Hz） | CycloneDDS 内部线程，不做绑核干预 | lowstate 回调：CRC 校验 → 刷新双缓冲快照 + 看门狗计数器， 只写快照不做任何控制决策 （回调路径保持最小）
- L962 TCP 服务线程 | 事件驱动（遥控通道请求） | 普通优先级 | 命令解析/鉴权/分发（SWITCH → requestSwitch 非阻塞投递；SET_CMD 只写指令缓冲）；GET_STATUS 周期推送
- L963 日志线程 | 批量刷盘（有界缓冲防内存增长，见 F11） | 低优先级 | 异步落盘，不阻塞控制路径
- L965 线程间通信约定： 双缓冲快照（无锁） 用于 lowstate、裁决快照两类高频读少量写数据； 单缓冲 + mutex 仅用于 TCP 指令缓冲与 pending_（低频路径，锁开销可忽略）；控制状态（相位机/ChannelOutput） 单线程私有，不需要锁 。线程总数固定 5 类，不随技能数增长——技能切换是同线程内状态迁移，无线程创建/销毁。

### 3. 环境准备 · L967


#### 3.1 开发与部署环境清单 · L969

- L971 环境 | 内容
- L972 Ubuntu 构建机 | 20.04/22.04，colcon + ament_cmake（roboparty 已有构建体系），MuJoCo/仿真验证环境
- L973 HarmonyOS 交叉编译环境 | OHHOS NDK（aarch64）+ SDK；沿用已搭建的鸿蒙交叉编译环境（CycloneDDS/onnxruntime 已有先例）
- L974 HarmonyOS PC（目标机） | 标准系统，开启开发者模式，hdc 可用；与 As2W 同一局域网
- L975 宇树侧信息 | As2W 的 unitree_hg IDL 文件、mode_machine 值、lowcmd 支持频率上限、关节在 motor_cmd[35] 中的实际下标表（ 待向宇树确认 ）
- L976 模型资产 | walk/run/jump/stand/flip/standup 六个 onnx + 训练侧 obs 缩放系数表（compute_observations 代码）

#### 3.2 预编译库说明（onnxruntime / DDS 均已编译好， 本方案不重新编译 ） · L979

- L980 经核实，onnxruntime 与 DDS 的产物已就绪，直接复用：
- L982 onnxruntime 1.21 ：预编译动态库已随工程走第三方路径安装—— src/inference/thirdparty/onnxruntime/lib/libonnxruntime.so.1.21.0 （Ubuntu 版），CMakeLists 中 install(FILES ${ONNXRUNTIME_LIB_FILE}...) 直接安装该 so，无编译步骤；OHOS 版同理使用已有 aarch64 OHOS 产物替换到同一路径即可；
- L983 DDS（CycloneDDS） ：roboparty 已有验证过的 OHOS 交叉编译产物，直接链接，不重编；
- L984 本方案 需要编译的只有 roboparty 工程自身新增/修改的代码 ，见 3.3。

#### 3.3 roboparty 需要用到的模块与编译方式 · L987

- L988 roboparty 是标准 ament/colcon 工作空间，四个包： camera / imu / motors / inference 。As2W 改造涉及的模块与编译依赖关系如下：
- L990 roboparty 包 | 本方案是否使用 | 用途 | 编译依赖
- L991 inference （roboparty_inference） | ✅ 主要改造对象 | PolicyRunner（已有）+ ObsBuilder（已有 obs_manager）+ 新增 SkillManager / SafetyMonitor / ActionMux | rclcpp, std_msgs, sensor_msgs, geometry_msgs, Boost, Eigen3, spdlog, fmt, roboparty_motors , roboparty_imu , pybind11, 预编译 libonnxruntime.so
- L992 motors （roboparty_motors） | 🔶 仅编译、运行时不用 | inference 的 RobotInterface 直接 include 其头文件 motor_driver.hpp （抽象基类）+ 力矩限幅表， find_package(roboparty_motors REQUIRED) 是编译期硬依赖，暂时不可裁。 但 As2W 路径运行时不实例化任何 lens/SOEM 驱动 ——inference 的 robot_interface 本就支持 interface_type 直连模式（lens_sdk/actuator_sdk 均为直连），新增 as2w_dds 接口类型与之平级即可。第二迭代：将 motor_driver.hpp 抽到公共位置后可整体裁掉本包 | rclcpp, SOEM/EtherCAT, 预编译 libactuator_controller.a / libsoem.a
- L993 imu （roboparty_imu） | ✅ 需要 | 同样是 inference 的硬依赖（find_package REQUIRED）；As2W 场景下 IMU 数据来自 lowstate，本包仅保证依赖闭包可编译 | rclcpp, sensor_msgs
- L994 camera （roboparty_camera） | ❌ 不需要 | As2W 运控不依赖相机，排除出构建集 | —（不编译）
- L996 新增代码落位（全部落在 inference 包内，不新建 ROS2 包，避免动包依赖图）：

HTML L997 代码/原文

~~~~text
src/inference/src/
  ├─ inference_node.cpp/.hpp        # 已有，主循环改造点：插入 SkillManager/SafetyMonitor 调用
  ├─ obs_manager.cpp                # 已有，作为共享 ObsBuilder，核对缩放系数
  ├─ skill/
  │   ├─ skill_manager.cpp/.hpp     # ★新写：技能状态机 + ActionMux
  │   └─ skill_loader.cpp           # ★新写：skills/ 目录 + skill.yaml 装载（yaml-cpp）
  ├─ safety/
  │   ├─ close_chain_safety_guard.hpp  # 已有，保留不动（镜头闭链安全）
  │   └─ as2w_safety_monitor.cpp/.hpp  # ★新写：看门狗/姿态保护/降级链
  └─ as2w/
      ├─ as2w_interface.cpp/.hpp    # ★新写：unitree_hg 协议栈（LowCmd/LowState POD + CRC32 + DDS 收发）
      ├─ as2w_crc32.cpp/.hpp        # ★新写：CRC32 独立纯函数（可单测）
      └─ unitree_hg_msgs.hpp        # ★新写：IDL 对应 POD 结构体
~~~~

- L1012 Ubuntu 侧编译（开发与仿真验证）：

HTML L1013 代码/原文

~~~~text
# 未改造前先确认基线可编（只编 3 个包，跳过 camera）
cd ~/roboparty_ws
colcon build --symlink-install --packages-select imu motors inference
source install/setup.bash

# 改造后增量编译（ament 自动处理包内依赖）
colcon build --symlink-install --packages-select inference
# 跑测试
colcon test --packages-select inference && colcon test-result --verbose
~~~~

- L1024 OHOS 侧编译（交叉编译）：

HTML L1025 代码/原文

~~~~text
# NDK 工具链确认（已有搭建环境）
echo $OHOS_NDK_HOME    # 指向 sdk/native，toolchains 下 aarch64-unknown-linux-ohos-clang

# roboparty OHOS 交叉编译：沿用工程已有的 OHOS 编译先例（lens.bak_ohos 即前次移植备份）
# CMake 传入 OHOS toolchain，链接 OHOS 版预编译产物：
#   onnxruntime → OHOS aarch64 版 so（放 src/inference/thirdparty/onnxruntime/lib/ 下同名替换）
#   DDS         → roboparty 已有 OHOS CycloneDDS 产物
cmake -B build-ohos -S src/inference \
  -DCMAKE_TOOLCHAIN_FILE=$OHOS_NDK_HOME/build/cmake/ohos.toolchain.cmake \
  -DOHOS_ARCH=arm64-v8a -DCMAKE_BUILD_TYPE=Release
cmake --build build-ohos -j
# 产物 as2w_control 推送部署：
hdc file send build-ohos/as2w_control /data/as2w/
hdc shell "chmod +x /data/as2w/as2w_control"
~~~~


#### 3.4 通过 AI 修改工程的 Prompt 清单 · L1043

- L1044 以下 Prompt 按模块拆分，逐个投喂 AI（如 CodeAgentCLI），每个模块完成后先编译再进入下一个。 投喂时须附带本文档 2.4 节接口定义与 robot 侧 IDL 文件。

HTML L1048 代码/原文

~~~~text
阅读如下 unitree_hg IDL（附 LowCmd_/LowState_/MotorCmd_/MotorState_ 定义）。
在 roboparty 工程 src/ 下新建包 as2w_interface，实现：
1. LowCmd/LowState 的 C++ POD 结构体，字段与 IDL 一一对应（注意 35 槽位数组与 4 字节对齐）；
2. CRC32 计算：多项式 0x04C11DB7，实现为独立纯函数 as2w_crc32()，方便单元测试；
3. As2wRobotInterface 类：DDS 订阅 rt/lowstate（回调刷新双缓冲快照并记录时间戳）、
   发布 rt/lowcmd；publish() 内完成 motor_cmd 未使用槽位显式置零、
   mode_machine 从最新 lowstate 回填、CRC 填充；
4. handshake()：阻塞等待首帧 lowstate，校验 mode_machine，超时返回 false 并打印原因；
5. 提供 as2w_crc32 的 gtest 单元测试：使用 SDK2 已知向量（先抓包一组正确 lowcmd 作为基准向量）。
约束：不引入 unitree_sdk2 依赖，纯 DDS + 标准库；代码风格对齐 src/inference 现有代码。
~~~~


HTML L1064 代码/原文

~~~~text
在 roboparty src/inference/src/safety/ 下新建 as2w_safety_monitor.{hpp,cpp}，
实现独立安全监视类 SafetyMonitor（接口见附文档），与现有 close_chain_safety_guard 并存、互不依赖：
1. lowstate 看门狗：onLowState() 刷新时间戳；tick() 检查 now-last > 50ms（可配）→
   CheckResult{send=false, force_fallback=true}；
2. validateAction()：NaN/Inf 检测、按 skill.yaml 的 joint_lower/upper 和速度/力矩上限限幅；
   坏帧计数连续 ≥3 → force_fallback；
3. 降级链状态：NORMAL → FALLBACK_STAND（切 stand 技能）→ SOFT_DAMP
   （下发 FOC: kp=0, kd=阻尼值, tau=0）→ STOP（mode=0x00）。
   降级只能由软到硬单向推进，恢复需人工命令；
4. 姿态保护：从 lowstate IMU 四元数解算 pitch/roll，超阈值且当前技能
   attitude_guard_enabled=true 时触发 fallback_stand；
5. 所有触发事件写入环形缓冲日志（最近 1000 条，含时间戳/原因/当时状态）。
6. 线程模型：看门狗判定逻辑运行在独立线程（默认 20ms 周期，std::thread + 双缓冲裁决快照），
   主循环每周期无锁读 latestVerdict()；该线程同时兜底「主循环卡死」——
   若主循环超过 3 个周期（30ms）未消费裁决快照，直接触发 SOFT_DAMP；
SafetyMonitor 持有 SkillManager 的 forceTransition 接口引用（强制迁移权）。
给出完整 gtest：模拟断流、NaN 序列、姿态超限、主循环停喂（模拟卡死）四类用例。
（其中「主循环停喂后看门狗线程仍触发软阻尼」为本模块的关键验收用例。）
~~~~


HTML L1088 代码/原文

~~~~text
在 roboparty src/inference/ 下扩展：
1. 新建 skill_manager.{hpp,cpp}：SkillDef/SkillPhase/SkillType 定义见附文档；
   启动时扫描 skills/ 目录，逐个装载 skill.yaml（yaml-cpp）+ 创建 PolicyContext
   （复用现有 inference_node.hpp 的多策略 ONNX 加载代码，抽公共函数）；
2. requestSwitch(name)：先查 allowed_from 邻接表（当前态不在目标的
   allowed_from 中 → 返回 "rejected: not allowed_from"），再校验前置条件
   （姿态/看门狗状态/当前相位），不满足返回原因字符串；
   若已在切换相位（ARMING/TRANSITION）且收到新请求：排队切换——
   pending_ 单队列最多挂 1 条，切换完成（进入 ACTIVE）瞬间自动吸收执行；
   排队满 5s 未吸收则撤销并回报 "stale"；降级迁移期间清空队列不吸收；
3. tick(dt)：驱动 ARMING（obs 历史用当前状态+default_pose 预填）→
   TRANSITION（transition_time 内做动作输出 lerp + kp/kd lerp 同步渐变）→
   ACTIVE（触发型技能检查结束条件：max_duration 超时 / 落地判定 / 用户停止 →
   自动 requestSwitch(next_on_complete，缺省 stand)）；
   TRANSITION 结束条件：transition_done_when 为空走纯时钟（0.2s），
   非空取「最短 0.2s 且条件满足」双门限 + 1s 超时上限；
4. ActionMux 逻辑并入 tick 输出：输出结构体 ChannelOutput{q_des/dq_des/tau_ff/kp/kd
   各35 + mask(bitset<35>)}——v1 阶段仅当前技能写 mask（12 个腿部关节位全 1，
   其余恒 0），为多通道叠加预留（见第 5 节）；
5. 主循环改造：inference_node.cpp 中在 obs 构建 → 推理 → 下发之间，
   插入 skill_manager.tick() 与 safety_monitor.latestVerdict() 消费，
   ChannelOutput 经 SafetyMonitor.validateAction() 裁决后才允许 publish；
6. 保持现有镜头/闭链逻辑不受影响（编译隔离：as2w 功能用编译宏 AS2W_SUPPORT 控制）。
给出 gtest：切换相位机流转、过渡期插值连续性（输出相邻帧差 < 指标）、触发型超时迁移、
非法 allowed_from 路径拒绝、排队切换的吸收与 5s 过期撤销、
transition_done_when 超时上限按时钟强制迁移。
~~~~


HTML L1120 代码/原文

~~~~text
在 roboparty 新建轻量控制通道，供 MatePad mini 上的遥控 App（跨机 Wi-Fi）与本机 CLI 连接（不走 DDS）：
1. TCP 服务监听 0.0.0.0:控制端口（App 跨机连入）+ 127.0.0.1（CLI），请求头带简单 token 鉴权；
   命令集：LIST_SKILLS / GET_STATUS / SWITCH<skill> / ESTOP / ESTOP_HARD /
   SET_CMD{vx,vy,awyaw}（手柄速度指令，50Hz）/ SET_PARAM / GET_LOG；
2. SWITCH 命令调用 SkillManager::requestSwitch，返回其真实结果；
3. ESTOP → SafetyMonitor 进 SOFT_DAMP；ESTOP_HARD → STOP（需长按/二次确认语义）；
4. SET_CMD 带时间戳，200ms 未刷新自动归零（手柄断连保护）；触发型技能激活期间忽略速度指令；
   注：v1 为单输入源（遥控通道）直通 SkillManager，无优先级仲裁；多输入源
   （App/CLI/语音）并存时的优先级+心跳失权仲裁为 2.0 演进项（见第 5 节）；
5. GET_STATUS 周期推送：当前技能、相位、看门狗/姿态/降级状态、控制频率、最近告警；
6. CLI 小工具 as2w_cli：连接同一通道，支持命令行交互与脚本化回归测试。
~~~~


HTML L1137 代码/原文

~~~~text
为 roboparty as2w 相关包增加 HarmonyOS 交叉编译支持：
1. CMakeLists 增加 OHOS toolchain 分支（参考工程内已有 ohos 编译先例），
   链接交叉编译产物 onnxruntime.a 与 CycloneDDS；
2. 输出独立 native 可执行 as2w_control，不依赖 ROS2 运行时亦可跑
   （DDS 用 CycloneDDS 裸调，绕开 rclp）；如无法解耦 rclp，说明需要的最小依赖集；
3. 编写 deploy.sh：hdc file send 推送二进制 + onnx 模型 + skills 目录到 /data/as2w/，
   hdc shell 启动（绑大核 taskset），附带日志回拉命令；
4. 验证：/data/as2w/ 下 ./as2w_control --self-test（自检：模型加载/CRC 向量/DDS 环回）通过。
~~~~


### 4. 工具准备（HarmonyOS 遥控与维护 App，运行于 MatePad mini + 手柄） · L1149


#### 4.0 部署形态概览 · L1151

- L1162 华为 MatePad mini（HarmonyOS，触屏 + 蓝牙手柄）
- L1165 手柄输入 ★
- L1166 @ohos.multimodalinput
- L1167 左摇杆 → vx/vy　右摇杆 → wyaw
- L1168 ABXY/LB/RB → 技能热键
- L1169 Start → 急停（50Hz SET_CMD）
- L1172 触屏 UI ★
- L1173 技能九宫格 · 急停大按钮
- L1174 状态监视 · 日志 · 维护
- L1175 （App 功能详见 3.2）
- L1178 TCP 通信层 ★
- L1179 @ohos.net.socket 跨机 TCP
- L1180 4 字节长度 + JSON · token 鉴权
- L1181 指令超时 200ms 归零
- L1189 遥控链路①：局域网 Wi-Fi（同一 AP）
- L1190 建议 5GHz · 断流仅锁指令（零速保持）
- L1195 HarmonyOS PC（机器人主控，aarch64 麒麟）— as2w_control（native 进程）
- L1198 遥控通道服务 ★
- L1199 LIST_SKILLS / SWITCH / ESTOP
- L1200 GET_STATUS / GET_LOG
- L1201 SET_CMD ← 手柄速度指令
- L1202 0.0.0.0 监听 + token 鉴权
- L1205 SkillManager
- L1206 技能状态机 ★
- L1209 SafetyMonitor
- L1210 安全监视 ★
- L1213 PolicyRunner
- L1214 ONNX ✔
- L1221 RobotInterface（as2w_dds 分支）★
- L1222 unitree_hg 组包 / CRC32 / 35 槽位置零
- L1229 控制链路②：CycloneDDS（预编译）
- L1230 断流触发降级链（stand→软阻尼→STOP）
- L1231 rt/lowcmd ⇄ rt/lowstate（看门狗 50ms）
- L1232 → lowcmd 下发
- L1233 ← lowstate 回传
- L1237 宇树 As2W 机器狗
- L1238 35 电机槽位 · mode_machine 对齐 · CRC32 校验

#### 4.1 手柄运动控制设计 · L1243

- L1245 输入 | 映射 | 说明
- L1246 左摇杆（LS） | vx（前后）、vy（左右平移） | 经死区 + 指数曲线处理，映射到 walk/run 技能 obs 的速度指令段；上限按技能可配（run 的 vx 上限高于 walk）
- L1247 右摇杆（RS） | awyaw（转向角速度） | 同上
- L1248 按键 A/B/X/Y | 技能热键 | A=站立 X=走 B=跑 Y=跳跃（默认映射，App 内可改）；触发型技能按下后无需保持
- L1249 按键 LB/RB | 翻跟头 / 趴→站起身 | 两个高动态技能放肩键（不可误触），触发时 App 弹 1s 确认倒计时
- L1250 按键 Start/Options | 急停（软阻尼） | 与触屏急停按钮等效，走同一条 ESTOP 命令链
- L1251 长按 Start 1s | 硬停（STOP） | 与触屏长按语义一致，App 需震动 + 倒计时反馈
- L1252 十字键 ←/→ | 步态微调（备用） | 预留：机身高度 / 摆动高度调节（若后续模型支持）
- L1254 指令链路细节：
- L1256 手柄事件 → App 以 定频 50Hz 聚合发送 SET_CMD{vx, vy, wyaw}（不是每个事件一帧），as2w_control 侧带时间戳，指令超时 200ms 自动归零（防手柄断连后机器人保持末速度）；
- L1257 触发型技能激活期间，速度指令被 SkillManager 忽略（jump/flip 的 obs 指令段由技能锁定）；
- L1258 手柄协议适配：HarmonyOS 设备走 @ohos.multimodalinput 的输入设备框架，常见蓝牙手柄（XInput/Android HID 映射）按键码需实测校准——App 内置「手柄测试页」显示原始按键/摇杆码，指导用户自定义映射。

#### 4.2 App 功能清单 · L1261

- L1263 功能 | 说明 | 优先级
- L1264 手柄运动控制 | 摇杆速度指令（50Hz SET_CMD）+ 技能热键 + 急停键，含手柄测试/映射配置页 | P0
- L1265 技能一键切换 | 九宫格技能页（站/走/跑/跳/翻跟头/站立起身…），点击即发 SWITCH 命令，显示真实切换结果与失败原因 | P0
- L1266 急停按钮 | 常驻悬浮大按钮：单击软阻尼急停，长按 1s 硬停（STOP）并弹出二次确认 | P0
- L1267 实时状态监视 | 当前技能/相位、控制频率、看门狗/姿态/降级链状态灯、pitch/roll 仪表、遥控链路质量（RTT） | P0
- L1268 运维模式 | 面向调试/维护者的完整运维：hdc 侧辅助部署 as2w_control、模型文件管理（上传新 onnx + skill.yaml）、自检触发、参数调整（transition_time/阈值/PD 观察值，写回需确认） | P1
- L1269 日志查看 | 拉取 SafetyMonitor 环形日志，按级别过滤，支持导出（问题定位核心工具） | P1

#### 4.3 技术形态 · L1272

- L1274 ArkTS UI（DevEco Studio），单 HAP，目标设备 MatePad mini （横屏优先适配，折叠/分屏场景后续迭代）；
- L1275 手柄： @ohos.multimodalinput 输入设备框架（蓝牙手柄 HCI/HID），App 前台时持续接收输入事件；
- L1276 通信：App（MatePad）↔ as2w_control（HarmonyOS PC） 跨机 TCP Socket，App 侧 @ohos.net.socket ；控制通道服务（Prompt 4）从 127.0.0.1 监听改为 0.0.0.0 + 简单 token 鉴权；
- L1277 真机联调阶段可在 PC 端模拟该协议（同一协议实现一个 Web/命令行客户端先行验证通道）；
- L1278 权限：互联网/本地套接字权限、输入事件权限，前台保活 + 亮屏常驻（遥控器必须常亮不被系统冻结）。

#### 4.4 App 端 AI 生成 Prompt · L1281


HTML L1284 代码/原文

~~~~text
开发 HarmonyOS HAP（ArkTS，Stage 模型）「As2W 遥控器」，目标设备 MatePad mini（横屏优先）：
1. 手柄接入：@ohos.multimodalinput 监听蓝牙手柄事件；
   左摇杆→vx/vy、右摇杆→wyaw、A/B/X/Y→技能热键、LB/RB→翻跟头/起身、
   Start→急停、长按 Start 1s→硬停（弹确认）；
   摇杆死区 0.1 + 指数曲线；技能热键可配置；内置手柄测试页（显示原始码便于校准）；
2. 指令链路：手柄输入聚合为 50Hz 定频 SET_CMD{vx,vy,awyaw} 通过 TCP 发送；
   200ms 未收到新指令则服务端归零（客户端同样实现超时置零 UI 提示）；
3. 首页：9 宫格技能按钮（数据来自 LIST_SKILLS）+ 底部常驻红色急停大按钮 +
   顶部状态条（当前技能/链路 RTT/安全灯）；
4. 状态页：GET_STATUS 流式刷新（500ms），显示技能/相位/频率/安全灯，
   pitch/roll 环形仪表；
5. 日志页：GET_LOG 拉取 + 滚动 + 导出；运维页：参数调整（写回确认弹窗）+ 模型上传；
6. 通信层：@ohos.net.socket TCP 连接 <PC IP>:控制端口（设置页可配），
   「4 字节长度 + JSON」协议，请求头带鉴权 token，断线自动重连并全界面置灰 + 震动提醒；
7. 风格：华为黑红商务风，暗色主题；错误用 toast+状态栏红条双重提示；
   遥控场景大按钮触控目标 ≥ 48vp。
~~~~


### 5. 测试验证步骤 · L1304


#### 5.1 测试分层 · L1306

- L1308 层 | 环境 | 目标
- L1309 L1 单元/组件测试 | Ubuntu 构建机（gtest） | CRC 向量、看门狗、状态机流转、插值连续性
- L1310 L2 仿真闭环测试 | Ubuntu + MuJoCo（As2W 模型）或 DDS 回放 | 单技能闭环、切换协议、降级链注入
- L1311 L3 真机台架测试 | As2W 架空/吊装 | lowcmd/lowstate 真实联调、限幅、急停
- L1312 L4 真机全技能测试 | As2W 落地、开阔场地 | 全技能 + 异常注入 + 安全验证

#### 5.2 L1 单元测试 · L1315


HTML L1316 代码/原文

~~~~text
cd ~/roboparty_ws
colcon build --packages-select as2w_interface inference --cmake-args -DBUILD_TESTING=ON
colcon test --packages-select as2w_interface inference
colcon test-result --verbose

# 关键用例（gtest 名义）：
#  As2wCrc.KnownVector        —— 用抓包得到的正确 lowcmd 做 CRC 基准向量
#  Watchdog.TriggersAt50ms    —— 喂状态 10ms 间隔 5 次后停喂，第 6 个 tick 应触发
#  Watchdog.NoFalsePositive   —— 正常 10ms 喂入 1000 tick，不触发
#  SafetyChain.SoftBeforeHard —— NaN 动作连续 3 帧 → 期望降级到 FALLBACK_STAND 而非直接 STOP
#  SkillFsm.TransitionSmooth  —— 过渡期内相邻两帧动作差 max < 0.05 rad，kp/kd 单调渐变
#  SkillFsm.TriggeredTimeout  —— max_duration=3s，第 3.05s 自动迁移到 stand
#  WatchdogThread.MainLoopStall —— 主循环停喂裁决快照，看门狗线程 30ms 后仍触发 SOFT_DAMP
#    （关键验收用例：独立线程兜底主循环卡死，与主循环内裁决互为冗余）
#  AllowedFrom.RejectIllegalPath —— 当前态 walk 请求 switch flip（allowed_from 不含 walk）
#    → requestSwitch 返回 "rejected"，状态机不迁移
#  QueuedSwitch.AbsorbedOnComplete —— ARMING 中收到新请求入 pending_，ACTIVE 进入瞬间自动执行
#  QueuedSwitch.ExpireAfter5s    —— pending_ 挂起 5s 未吸收 → 撤销并回报 "stale"
~~~~

- L1336 OHOS 实时性验证前置（L2 之前的独立验证项） ：在 L2 仿真闭环启动前，先在目标 HarmonyOS PC 上验证主循环线程可成功设置 taskset 绑大核与 SCHED_FIFO 实时调度（若权限受限则退化为 SCHED_OTHER + 绑核 + 提升 nice，记录实测周期抖动）。验证产物：连续采集 ≥10⁵ 个控制周期的直方图（p50/p99/max），p99 抖动 > 2ms 即触发实时性风险评审——决定是接受软件看门狗兜底运行，还是向系统侧申请实时权限。 该验证不通过不进入 L3 真机台架。

#### 5.3 L2 仿真闭环测试 · L1338


HTML L1339 代码/原文

~~~~text
# 终端1：仿真器（MuJoCo As2W 或 DDS 回放代理，将 lowstate 注入、消费 lowcmd）
ros2 launch as2w_sim sim.launch.py

# 终端2：控制节点
ros2 launch inference as2w_inference.launch.py skills_dir:=./skills

# 终端3：CLI 驱动（同时也是遥控 App 协议的协议验证）
./as2w_cli
> list_skills          # 期望：6 个技能全部 loaded，状态 READY
> switch stand         # 期望：phase IDLE→ARMING→(0.2s)→ACTIVE
> status               # 观察频率 ≈100Hz，安全灯全绿
> switch walk          # 走↔站 来回切换 20 次，无相位死锁
> switch standup; wait; status   # 触发型自动迁移回 stand
~~~~


#### 5.4 L3 真机台架测试（As2W 架空） · L1355


HTML L1356 代码/原文

~~~~text
# 部署到 HarmonyOS PC
./deploy.sh                  # hdc push 二进制+模型+skills → /data/as2w/
hdc shell
cd /data/as2w && ./as2w_control --self-test
#   期望：模型 6/6 加载、CRC 自测通过、DDS 发现 As2W、mode_machine 握手成功

# 启动控制（绑大核）
taskset -c 4-6 ./as2w_control --config as2w.yaml &   # 按 PC 核数调整

# 台架用例（机器人吊装，四轮离地）：
#  T1 幅值递进：stand 技能输出限幅内小幅摆动 → 观察关节响应平滑无抖
#  T2 指令透断：运行中拔 WiFi 100ms → 期望看门狗触发，恢复后自动回 stand 或保持软阻尼
#  T3 CRC 破坏：注入错误 CRC 帧 → 机器人无任何动作（验证静默丢弃路径）
#  T4 急停：动作中按遥控 App 急停 → 期望 1 个周期内收到软阻尼指令
#  T5 mode_machine 错值：发错机型位 → 验证机器人不响应（负面用例，确认协议保护有效）
~~~~


#### 5.5 L4 真机全技能测试用例 · L1374

- L1376 编号 | 用例 | 步骤 | 期望结果
- L1377 F01 | 趴→站（一键起身） | 机器人趴姿 → 遥控 App 点「站立起身」 | standup 技能平滑起身，结束自动迁移 stand；全程 <3s，无摔倒
- L1378 F02 | 站立保持 | stand 持续 5 分钟 + 人为推搡机身 3 次 | 每次推搡后 2s 内恢复稳定，无降级误触发
- L1379 F03 | 走↔站切换 | 来回切换各 20 次 | 无一次相位死锁；过渡无可见顿挫；日志无 force_fallback
- L1380 F04 | 走↔跑切换 | 行进中切换 | 速度连续变化，无踉跄；PD 增益渐变期动作连续
- L1381 F05 | 跳跃 | 站立触发 jump | 起跳-落地后自动回 stand；落地 pitch/roll 恢复 <40°
- L1382 F06 | 翻跟头 | 开阔场地触发 flip | 完成动作并自动回 stand；全程姿态保护按豁免配置关闭，落地后恢复
- L1383 F07 | 无线断流注入 | 翻跟头前摇阶段关闭 AP 2s | 看门狗 50ms 内停发 lowcmd；链路恢复后处于软阻尼，需人工恢复
- L1384 F08 | 进程崩溃注入 | 控制中 kill as2w_control | 机器人收不到 lowcmd 进入本体安全态（软着陆），无关节互搏
- L1385 F09 | 脏数据注入 | 构造 NaN 观测帧喂入推理 | validateAction 丢弃该帧，连续 3 帧自动降级 stand，日志记录
- L1386 F10 | 急停全路径 | 每个技能运行中各按一次急停 | 统一走软阻尼；无一例直接硬停（除人工长按）
- L1387 F11 | 长时间回归 | 完整技能序列循环 30 分钟 | 无内存增长（日志缓冲有界）、无频率跌落（>95Hz）、无累计漂移
- L1388 F12 | 手柄运动控制（MatePad mini） | 手柄驱动 walk：摇杆速度渐增/渐减 + 转向 + 急停键 | 速度响应平滑（无阶梯感）；松杆后 200ms 内机器人归零速；急停键与触屏急停等效
- L1389 F13 | 手柄技能热键 | 依次按 A/X/B/Y/LB/RB 触发全部六个技能 | 与触屏九宫格切换行为一致；高动态技能（LB/RB）确认倒计时生效
- L1390 F14 | 遥控链路断流注入 | 行进中关闭 MatePad Wi-Fi 2s 后恢复 | SET_CMD 超时归零（机器人停走保持站立，不触发降级链）；恢复后 2s 内可控
- L1391 F15 | 手柄断连/低电 | 手柄关机、蓝牙断连 | 同 F14 语义：指令归零、机器人回站立；App 状态条提示链路异常 + 震动提醒

#### 5.6 通过标准（Go/No-Go） · L1394

- L1396 L1–L2 全绿；CRC 向量与真机抓包一致；
- L1397 L3 台架五项全过，急停时延 < 1 个控制周期 + 通信时延；
- L1398 L4 中 F01–F05、F07–F10 必须全过 ；F06（翻跟头）允许首期带吊装保护验证；
- L1399 所有降级路径均有日志证据（时间戳 + 原因），可回放复盘。

### 6. 架构 2.0 设计（叠加层表达与编排演进） · L1404

- L1405 定位 ：本节是 v1.x（第 1–4 节所述架构）之上的演进设计，合并原规划的 v2.0 与 v3.0+ 两阶段。 v1.x 不做任何本节内容的预建 ——ChannelOutput 的 mask 字段是唯一的前置预留（v1 恒由当前技能写满腿部 12 位，叠加通道恒空），除此之外 v1.x 代码中不应出现本节的任何接口桩。

#### 6.1 设计目标与触发条件 · L1407

- L1409 目标 | 说明 | 触发条件（满足才启动 2.0 开发）
- L1410 多通道动作叠加 | 基座 RL 技能（stand/walk）运行的同时，叠加非 RL 的位控/轨迹通道驱动新执行器 | As2W 加装上肢/头部等执行器，占用 35 槽位中的空余电机位
- L1411 动作资产规模化 | 同一基座模型 + 不同动作数据 = 不同表演，模型数量不随表演数增长 | 表演类技能超过约 10 个，逐技能训模型/装模型的成本不可接受
- L1412 多输入源并存 | App 摇杆 / CLI /（未来）语音同时可控，有优先级与失权语义 | 第二个常驻输入源上线（当前仅遥控通道单源）
- L1413 力矩资源治理 | 叠加后总力矩有预算上限，防止多通道合成超出电机能力 | 多通道叠加落地时同步生效（A4）

#### 6.2 目标设计变更点 · L1416

- L1418 变更点 | v1.x 现状 | 2.0 目标设计 | 动到的模块
- L1419 OverlayProvider 叠加通道接口 | 无叠加通道，ChannelOutput.mask 恒单源 | 新增抽象接口： tick()→ChannelOutput（只许写 allow 的关节位） / park() （进平稳位，0.3s 相位，超时 1s 强拆）/ parked() / detach() （立即放弃输出，mask 清零）。实现类：位控保持层、轨迹回放层、（远期）第三执行器组 | 新模块 overlay/
- L1420 ChannelOutput 掩码合成 | 结构已有（2.4(2)），恒单源 | compose(base, overlays) 三规则： ①基座通道永不被覆盖 （基座 mask 与叠加 mask 的交必须为空，装配期校验，运行期断言）；②叠加通道之间互斥或显式声明合并策略；③合成后仍是唯一一份 ChannelOutput，走唯一安全闸门 | ActionMux（即 SkillManager tick 输出段）
- L1421 切换协议增 PARK 相位 | ACTIVE → ARMING → TRANSITION → ACTIVE | 有叠加层挂载时：ACTIVE → PARK （叠加层 0.3s 内进平稳位，超时 1s 强制 detach）→ ARMING → TRANSITION → ACTIVE（新技能可拒绝叠加层重新挂载） | SkillManager 相位机
- L1422 降级路径与叠加层 | 降级链只作用于基座 | 任何降级迁移无条件先 detach 全部叠加层 （不做 park——降级路径必须比编排路径快，park 的 1s 等待不可接受） | SafetyMonitor ↔ SkillManager 联动
- L1423 skill.yaml 增叠加策略字段 | 无叠加语义 | allow_overlays: [head_pan, arm_pose, ...] （本技能允许挂载的叠加层清单）； overlay_policy: reject | park_and_wait | force_detach （切出时对未 park 叠加层的处置） | skill.yaml schema + 装载校验
- L1424 力矩总预算校验（A4） | validateAction 仅校验单关节限幅 | validateAction 增加 tau_ff 总预算 （全 35 关节 tau_ff 加权和 ≤ 电机组额定上限），超预算按基座优先裁剪叠加通道 | SafetyMonitor
- L1425 策略+轨迹动作范式（C2） | 一技能 = 一 onnx | skill.yaml 增 trajectory: <csv> 字段：PolicyRunner 增轨迹跟踪模式（同一基座策略 + 上肢/躯干目标轨迹回放，CSV 时间戳插值），实现「一模型 + N 数据 = N 表演」 | PolicyRunner + skill 装载
- L1426 薄输入仲裁器（B5） | 遥控通道单源直通 | 遥控通道与 SkillManager 之间插入仲裁器：静态优先级（App>CLI>语音）+ 每源 1000ms 心跳失权（失权源指令按超时归零语义处理）；仲裁器只仲裁「谁的速度指令生效」，不感知技能语义 | 新模块 arbiter/ （薄）
- L1427 会话限载（C3） | 每技能常驻一个 PolicyContext | 策略会话分 PRESET（常驻）/ DYNAMIC（按需加载，上限可配，默认 10）两档，表演类技能的会话按需加载换入换出 | PolicyRunner 会话管理
- L1428 task_engine 薄编排器（C1） | 无编排层——运控技能由遥控通道直切，表情/声音/灯光等非运控副作用不存在 | 遥控通道与 SkillManager 之间插入 独立进程 task_engine：接收上层意图（App/语音/定时），将其编译为 技能六件套 并行下发，见 5.2.1；自身无控制回路，崩溃时遥控通道直达 SkillManager（v1 链路自动兜底） | 新进程 as2w_orchestrator
- L1429 六件套技能抽象（SkillBase 多态） | 技能=运控动作，无其他执行通道 | 编排层以 SkillBase 为公共基类定义六类并行技能：ActionSkill（运控，唯一指向 SkillManager）、AudioSkill×2（提示音/语音播报）、MotorSkill（叠加通道动作片段，走 OverlayProvider）、EmoticonSkill（表情）、BrightnessEnableSkill（灯光）——见 5.2.1 | 编排进程内 skills/ 插件目录

##### 6.2.1 技能六件套（task_engine 的编排原子） · L1432

- L1435 上层一个「意图」（如「打招呼」）在编排层被编译为多个并行技能实例，各技能独立执行、独立完成上报。六件套按 执行通道 划分，互不知道彼此存在——编排器只负责「同时拉起」与「汇总完成」，不做通道内的任何控制决策：
- L1437 技能 | 执行通道 | 下发目标 | 完成语义 | 失败处置
- L1438 ActionSkill | 运控（基座） | SkillManager.requestSwitch（复用 v1 完整切换协议，含 allowed_from/排队/物理门控） | next_on_complete 迁移完成 | 编排层收到 "rejected"/"stale" 即终止整个意图（运控失败=意图失败）
- L1439 AudioSkill ×2 | 音频（两个语义槽：音效/语音） | App 侧播放（编排层→App 通道）或本体喇叭（若加装） | 播放完成回调 | 仅记录，不影响运控链
- L1440 MotorSkill | 运控（叠加） | OverlayProvider 挂载一个轨迹/位控叠加层（受 allow_overlays 约束） | 轨迹播完或 park | detach 该叠加层，不影响基座
- L1441 EmoticonSkill | 表情（屏幕/App） | App 通道：表情状态推送 | 持续型（随运控相位切换） | 仅记录
- L1442 BrightnessEnableSkill | 灯光 | 本体灯效通道（若本体开放 DDS 灯控话题）或 App 状态条 | 开关型 | 仅记录

##### 6.2.2 编排层逻辑视图 · L1446

- L1457 意图源
- L1458 遥控 App（一键意图）
- L1459 语音（未来） ｜ 定时任务
- L1460 发送「意图」而非底层命令
- L1464 as2w_orchestrator
- L1465 task_engine 薄编排进程 ｜ 无控制回路
- L1466 崩溃时遥控通道直连 SkillManager 兜底
- L1470 意图编译器
- L1471 意图库 intent.yaml → 技能实例列表（并行/时序预算）
- L1474 技能六件套（SkillBase 并行实例）
- L1476 ActionSkill
- L1477 运控·基座通道
- L1479 MotorSkill
- L1480 运控·叠加通道
- L1482 Audio×2
- L1483 音效/语音
- L1485 EmoticonSkill
- L1486 表情（持续型）
- L1488 BrightnessEnable
- L1489 灯光（开关型）
- L1493 完成汇总器
- L1494 运控技能失败 → 终止意图 ｜ 非运控失败 → 记录继续
- L1498 编排通道服务
- L1499 北向：意图接收（App/语音/定时）
- L1500 南向：SkillManager 代理 + App 副作用推送
- L1504 SkillManager（基座）
- L1505 ActionSkill 唯一运控入口
- L1507 OverlayProvider（叠加）
- L1508 MotorSkill 挂载轨迹/位控层
- L1510 遥控 App / 本体外设
- L1511 音频/表情/灯光 副作用通道
- L1515 意图
- L1524 编排进程缺席/崩溃时：App 直连 SkillManager（v1 链路原样保留，兜底）

##### 6.2.3 编排层关键流程（意图「打招呼」：并行六件套时序） · L1528

- L1536 遥控 App
- L1537 task_engine
- L1538 SkillManager
- L1539 OverlayProvider
- L1540 App/外设
- L1549 1. INTENT "greet"（一键打招呼）
- L1551 意图编译
- L1552 ActionSkill: wave
- L1553 MotorSkill: 前肢轨迹
- L1554 Audio: 欢迎语×1
- L1555 Emoticon: 微笑
- L1556 Brightness: 开启
- L1559 2. requestSwitch("wave")
- L1561 3. 挂载轨迹叠加层（allow_overlays 校验）
- L1563 4. 副作用并行推送（音/表情/灯）
- L1566 ARMING→TRANSITION→ACTIVE
- L1567 v1 切换协议原样复用
- L1570 5. MotorSkill 轨迹播完 → 完成上报
- L1572 6. ActionSkill 完成（next_on_complete → stand）
- L1575 完成汇总
- L1576 全技能完成 → 意图关闭
- L1578 7. 意图完成上报
- L1582 requestSwitch "rejected" / 超时 → 终止意图
- L1583 运控技能失败 = 意图失败（停止剩余编排）；非运控技能失败仅记录——与 6.5 红线一致

##### 6.2.4 部署与运行视图变更 · L1588

- L1590 视图 | v1.x 现状 | 2.0 变更
- L1591 部署物（2.9(1) 增量） | PC 侧单可执行 as2w_control + skills/ 目录 | 新增 as2w_orchestrator 独立可执行 + intents/ 意图库目录（intent.yaml，编译期校验引用的技能存在）；遥控 App 增加「意图」入口页（一键打招呼等）
- L1592 进程模型（2.9(2) 增量） | as2w_control 单进程承载控制 | 控制与编排分进程 ：as2w_orchestrator 为普通优先级进程（无实时性要求，不做绑核/SCHED_FIFO），崩溃被遥控通道的直连链路自动兜底（App 检测编排进程无响应 → 降级回 v1 直切模式并提示）；两进程同机部署，重启编排进程不影响控制进程
- L1593 线程模型（2.9(3) 增量） | 控制进程 5 类线程 | 编排进程内部仅 2 类线程：意图执行线程（技能实例状态机推进，事件驱动非周期）+ 通道服务线程（南北向通信）； 控制进程线程模型零变化 ——编排层对 SkillManager 只表现为「遥控通道上的一个客户端」，不新增任何控制进程线程或锁

#### 6.3 关键流程变更点 · L1596

- L1603 多通道汇聚（每一控制周期）
- L1607 基座通道（SkillManager）
- L1608 当前技能 RL 推理输出（腿部 12 关节）
- L1609 mask：12 个腿部位全 1
- L1613 叠加通道池（OverlayProvider 实现）
- L1614 位控保持层 ｜ 轨迹回放层 ｜ …
- L1615 只许写 allow_overlays 授权的关节位
- L1616 红线：叠加层一律非 RL；禁写基座腿关节
- L1620 掩码合成 compose()
- L1621 基座永不被覆盖（交为空，装配期校验）
- L1622 叠加层之间互斥或显式合并策略
- L1623 输出仍是唯一一份 ChannelOutput
- L1627 唯一安全闸门（SafetyMonitor）
- L1628 NaN / 限幅 / 连续异常计数
- L1629 tau_ff 总预算校验（A4）
- L1630 超预算：按基座优先裁剪叠加通道
- L1631 合成后统一裁决，不做逐通道校验
- L1635 As2wInterface → rt/lowcmd
- L1636 35 槽位（掩码外恒零填充）
- L1646 降级联动（任何降级迁移）
- L1647 无条件 detach 全部叠加层
- L1648 不做 park：降级路径必须比编排路径快
- L1649 detach = mask 清零 + 叠加关节回阻尼保持
- L1651 降级指令直达闸门（不排队、不等 park）
- L1653 带叠加层的技能切换协议（v2 切换时序）
- L1656 ACTIVE（叠加层挂载中）
- L1657 基座 + 叠加并行输出
- L1660 PARK（叠加层进平稳位）
- L1661 0.3s 相位 ｜ 超时 1s 强制 detach
- L1664 ARMING
- L1665 obs 预填（不变）
- L1668 TRANSITION
- L1669 插值 + 增益渐变（不变）
- L1672 ACTIVE
- L1673 新技能
- L1676 流程变更要点： ①切换必先 park ——叠加层在 PARK 相位进入平稳位（如上肢回中位），park 超时 1s 强拆（overlay_policy=force_detach 语义兜底），不阻塞基座切换主链； ②降级必直接 detach ——降级迁移（看门狗/姿态/急停）不等 park，叠加层立即放弃输出； ③闸门位置不变 ——多通道合成发生在闸门之前，合成后的唯一 ChannelOutput 仍走 v1 的 validateAction 单点裁决，SafetyMonitor 不感知通道数。

#### 6.4 工作量评估（KLoc，在 v1.x 交付基础上的增量） · L1678

- L1680 模块 | 内容 | 代码量（KLoc） | 备注
- L1681 OverlayProvider 框架 | 抽象接口 + 生命周期管理（挂载/park/detach）+ mask 授权校验 | 2.5 – 4 | 接口面窄，与 ActionMux 合成逻辑同址
- L1682 首个叠加层实现 | 位控保持层/轨迹回放层（二选一先做，验证框架） | 2.5 – 5 | 依赖加装执行器的实际槽位映射
- L1683 ActionMux 合成落地 | compose() 三规则 + 装配期掩码交空校验 + 运行期断言 | 1 – 2 | 结构 v1 已预置，主要是规则实现
- L1684 tau 预算校验 | validateAction 扩展总预算 + 基座优先裁剪 | 0.5 – 1 | 裁剪策略需台架标定
- L1685 PARK 相位扩展 | SkillManager 相位机加 PARK + overlay_policy 处置 + park 超时强拆 | 并入 SkillManager（+1 – 1.5） | 在 v1 排队切换/物理门控同一状态机构上扩展
- L1686 策略+轨迹模式 | PolicyRunner 轨迹跟踪模式 + trajectory CSV 插值 + 装载校验 | 4 – 6 | 表演资产规模的钥匙，独立可并行
- L1687 薄输入仲裁器 | 静态优先级 + 心跳失权 | 0.5 – 1 | 第二输入源上线时才做
- L1688 会话限载 | PRESET/DYNAMIC 分档 + 换入换出 | 1.5 – 2.5 | 模型内存成为瓶颈时才做
- L1689 task_engine 编排进程（ as2w_orchestrator ） | 由独立设计文档承载（task_engine 专题设计），本文档仅声明依赖接口， 不计入本表工作量 | 依赖说明见 6.2 系列视图：编排进程是遥控通道上的一个客户端，控制进程对其无感知
- L1690 意图库与 App 意图页 | 同上，由 task_engine 专题设计文档评估， 不计入本表工作量 | 本文档只约定 intents/ 目录与 intent.yaml 的装载校验边界（编译期校验引用的技能存在）
- L1691 合计 | — | 约 11 – 23 KLoc （编排层与意图库外置，见依赖说明） | 可全部裁剪在 v1.x 模块边界内，不推翻任何 v1 设计

#### 6.5 演进红线（2.0 也不可逾越的设计约束） · L1695

- L1697 叠加层一律非 RL ：叠加通道只允许位控/轨迹回放等确定性控制。RL「基座+表演」并行在工程上不成立（obs 互相不可见、执行器语义冲突），表演要么单模型内完成（训练时上肢跟踪目标混入 obs），要么「RL 基座 + 确定性上肢」叠加——不存在第三条路；
- L1698 叠加层禁写基座腿关节 ：掩码交集在装配期强制为空，运行期发现交集即断言停机（配置错误不是运行期可恢复的错误）；
- L1699 合成后单一安全闸门 ：不做 per-channel 校验——多通道各自校验通过但合成超限的场景只有统一闸门能拦住（tau 预算即为此设计）；
- L1700 park 与 detach 分离 ：切换路径可以优雅（park 0.3s），降级路径必须粗暴（detach 0ms）——两者的时延预算永远不允许被合并成一个「统一的优雅退出」。

#### 6.6 版本 × Gap 追踪矩阵 · L1703

- L1704 对照 T1 Pro 运控架构对比分析识别出的 12 项 Gap（A 安全结构性 / B 编排表达力 / C 平台能力）的收敛状态：
- L1706 Gap | 内容 | v1.0 | v1.1 | 2.0（本节）
- L1707 A1 | SafetyMonitor 与主循环同线程 | ✅ 看门狗线程化 + 卡死兜底（2.4(3)/流程 C） | — | —
- L1708 A2 | 发布频率 = 推理频率 | 结构可插拔（publish 与 inference 解耦） | 视实测抖动决定是否独立发布线程 | —
- L1709 A3 | OHOS 实时性权限未验证 | ✅ 验证前置到 L2 之前（5.2） | — | —
- L1710 A4 | 力矩总预算无校验 | — | — | ✅ validateAction 扩展 + 基座优先裁剪
- L1711 B1 | 可达性声明 | ✅ allowed_from 字段 + 邻接表 | — | （如需中转路径寻路再扩展）
- L1712 B2 | 链式完成声明 | ✅ next_on_complete 字段 | — | —
- L1713 B3 | 排队切换 | — | ✅ pending_ 单队列 + 5s 撤销 | —
- L1714 B4 | TRANSITION 纯时钟 | transition_done_when 字段占位 | ✅ 双门限 + 1s 上限门控 | —
- L1715 B5 | 输入仲裁 | — | 语义预留（Prompt 4 注记） | ✅ 薄仲裁器（触发条件驱动）
- L1716 B6 | ActionMux 单源 | ✅ ChannelOutput{mask} 结构占位 | — | ✅ compose 三规则落地
- L1717 C1 | 副作用编排（表情/灯光/语音） | 不纳入运控进程——按需在遥控通道上层另建薄编排器，与 SkillManager 仅通过切换请求交互
- L1718 C2 | 策略+轨迹范式 | — | — | ✅ trajectory CSV + 轨迹跟踪模式
- L1719 C3 | 会话限载 | — | — | ✅ PRESET/DYNAMIC 分档（触发条件驱动）
- L1720 C4 | 优先级阶梯/绑核/cgroup | 依赖 OHOS 系统侧能力开放进度，随 A3 验证结果推进，不在运控侧单方面投入

### 7. 架构 3.0 设计（迁移图寻路与多机型平台化） · L1723

- L1724 定位 ：3.0 在 2.0 之后，收敛两个前置条件驱动的演进： 技能迁移图寻路 （B1 的完整形态——从「拒绝不可达」升级为「自动规划中转路径」）与 多机型平台化 （编译期平台包 + 配置文件分机型预置）。两案共同特征：都是对既有结构的增强而非重构——寻路完全生长在 SkillManager 既有状态机/队列之上，平台化不动任何运行时行为。 触发条件 ：寻路 = 实际出现「目标不可达但物理上应可达」的技能组合（如趴地直接触发翻跟头需要先起身）；平台化 = 第二机型立项。

#### 7.1 架构变更点 · L1726

- L1728 变更点 | v2.x 现状 | 3.0 目标设计 | 动到的模块
- L1729 迁移图数据模型 | allowed_from 一步可达边（不满足即拒绝） | skill.yaml 边属性化： from: walk / via: [stand] / via_min_residence: 0.3 ——装载期合并为 带边权有向图 （边权 = 相位耗时预算 + 中转驻留），校验 via 引用的中转技能自身在图中且从起点可达 | skill.yaml schema + 装载校验
- L1730 寻路引擎 | 无（requestSwitch 一步查表） | BFS 最少跳 + 装载期路径预算表 ：≤20 节点图全对预计算（运行时 O(1) 查表）；遍历顺序按 yaml 声明序固定（同输入同路径，确定性）；查表 miss 回报 "unreachable"，不在线松弛约束 | SkillManager 内 route_planner
- L1731 路径执行队列 | pending_ 单队列（1 条挂起切换） | 扩展为 path 队列（长度 = 路径跳数）：逐跳走 完整现有切换协议 （ARMING→TRANSITION→ACTIVE），到位即发下一跳；中转驻留由 via_min_residence 门控；任意一跳被 SafetyMonitor 强制迁移打断 → 整条路径作废清空（安全高于编排，6.5 红线四） | SkillManager pending_ 结构
- L1732 编译期平台包 | as2w 协议栈直接编入二进制（单一机型） | platform/ 目录分机型（as2w/、<新机型>/），CMake 选项 PLATFORM=x 选择编入—— 一个二进制 + 机型平台包 的编译期形态；不做 dlopen 动态加载（机型出厂即确定，运行时可换是无需求方的能力，不值得背 ABI 冻结的债） | CMake + as2w/ 目录重组
- L1733 配置文件分层 | 安全阈值/限幅/增益为代码内常量 | 数值与布局类差异全部抽到配置目录： robot_profile.yaml （关节映射/限幅/默认姿态/ 安全阈值全表 ：pitch/roll 限、看门狗时限、力矩预算、降级链参数）、 obs_layout.yaml （IMU/关节序/缩放/历史帧）、skill.yaml 增 target_platform 字段（与装载平台不匹配拒绝装载，杜绝跨机型静默错配） | 新 config/<机型>/ 目录 + 配置装载校验
- L1734 阈值装载纪律 | 阈值在代码中，改阈值=改代码重编 | ①装载期硬校验：每项阈值有合法区间（如 pitch ∈ [30°, 90°]），越界拒绝启动——配置错误不是运行期可恢复错误；②阈值表与判定逻辑分离（SafetyMonitor 代码只留「怎么判」，「判多少」全来自 profile）；③ 配置指纹入日志 （启动首行打 config hash），任何日志可反查当时阈值版本 | SafetyMonitor 配置装载

##### 7.1.1 平台包结构（编译期 + 配置期分离） · L1737


HTML L1738 代码/原文

~~~~text
as2w_control 源码树                     部署形态 /data/as2w/
├─ skill/ safety/ inference 核心        ├─ bin/as2w_control      ← 单二进制（含所选平台包）
│  （控制语义，全机型同一份代码）         ├─ config/as2w/
└─ platform/                            │   ├─ robot_profile.yaml  ← 安全阈值/限幅/构型
   ├─ as2w/      ← CMake PLATFORM=as2w  │   └─ obs_layout.yaml     ← 观测布局
   └─ <新机型>/   ← CMake PLATFORM=新   ├─ skills/                 ← 技能包（声明 target_platform）
      （协议栈 + Interface，随机型差异大， │  └─ as2w.yaml            ← platform: as2w
       放代码目录；换机型 = 换编译选项重编）
~~~~

- L1748 分层判据 ：凡是「换一款机器人就要改的代码」进 platform/ 目录；凡是「数值与布局」进 config/；凡是「所有机器人共用的控制语义」留核心。配置与二进制独立发版——修阈值只改 config 不重编。

#### 7.2 关键流程变更点 · L1750

- L1757 路径执行：趴地直接触发「翻跟头」（walk 状态 → flip，需中转）
- L1761 requestSwitch("flip")
- L1762 当前态 walk ｜ 一步不可达
- L1766 route_planner（装载期路径表）
- L1767 查表：walk → stand → flip
- L1772 path 队列（写入后逐跳执行，每跳走完整 v1 切换协议）
- L1774 ① walk→stand
- L1777 ② 驻留 0.3s 站稳门控
- L1780 ③ stand→flip
- L1784 执行时序
- L1786 walk（ACTIVE）
- L1787 发起切换
- L1790 ARMING→TRANSITION→stand
- L1791 相位耗时 ≈ 0.2–0.3s（现有协议）
- L1794 stand 驻留
- L1795 via_min_residence 0.3s 站稳
- L1798 ARMING→TRANSITION→flip
- L1799 全路径累计 ≈ 0.7–0.9s
- L1803 SafetyMonitor 强制迁移（任意一跳中发生）
- L1804 path 队列整条作废清空 → 走降级链
- L1805 安全迁移优先级永远高于编排路径（6.5 红线四）
- L1807 打断
- L1811 查表 miss（物理上不可达）
- L1812 回报 "unreachable"（保持拒绝语义，不在线松弛）
- L1813 与 v1 的 "rejected" 语义分层：拒绝=可达性错误，unreachable=图上无路
- L1815 平台化流程不变（配置装载发生在启动期）：robot_profile 装载校验（越界拒启动）→ 配置指纹入日志 → 运行期零配置读取
- L1818 流程要点： ①寻路在装载期完成 ——运行时只是查表，无搜索开销、路径确定； ②中转即完整切换 ——每跳复用全部既有相位机制（含 gain 渐变/物理门控），无新增相位类型； ③打断即作废 ——路径执行期内 SafetyMonitor 任意强制迁移都清空整条队列，编排永远不能「顶着」安全迁移继续走后续跳； ④平台化零运行时变更 ——配置校验全部在启动期，运行期行为与 v2 完全一致。

#### 7.3 工作量评估（KLoc，在 2.0 交付基础上的增量） · L1820

- L1822 模块 | 内容 | 代码量（KLoc） | 备注
- L1823 迁移图数据模型 + 装载校验 | skill.yaml via 边属性 schema + 图构建 + via 可达性/悬空校验 | 0.5 – 1 | 纯数据层，先行
- L1824 route_planner 寻路引擎 | BFS 全对预计算 + 路径表 + "unreachable" 回报 | 1 – 1.5 | ≤20 节点，确定性遍历序
- L1825 path 执行队列扩展 | pending_ 扩为 path 队列 + 逐跳驱动 + 驻留门控 + 迁移打断作废 | 0.5 – 1 | 生长在现有排队机制上
- L1826 配置文件分层 | robot_profile/obs_layout schema + 装载校验 + 安全阈值抽取 + 配置指纹 | 1.5 – 2 | 可提前独立实施 （见 7.4），与寻路无依赖
- L1827 编译期平台包重组 | platform/ 目录 + CMake PLATFORM 选项 + target_platform 装载校验 | 0.5 – 1 | 第二机型立项时做（提前做切面必切错）
- L1828 合计 | — | 约 4 – 6.5 KLoc | —

#### 7.4 实施建议与红线 · L1831

- L1833 配置分层可提前 ：robot_profile/obs_layout 的抽取不依赖寻路与第二机型，v1.1 即可做——纯重构零风险，且让测试阈值注入（F02/F09）从改代码变改配置；寻路与平台包重组保持触发条件驱动；
- L1834 寻路不做最短时间优化 ：只做最少跳——技能图直径 ≤3，时间最优与跳数最优几乎重合，引入 Dijkstra/A* 是负资产；
- L1835 不追 T1 的 so 插件形态 ：T1 的 86 插件体系服务于动作热加载与六机型产品现实；As2W 技能本来就是数据文件， 配置文件就是我们的插件 ——编译期平台包消除 ABI 冻结晶，运行时零动态故障面；
- L1836 路径稳定性预算先仿真验证 ：多跳连切的累计相位时间（0.7–0.9s）内机器人处于连续过渡态，L2 仿真验证中转链稳定性后才允许 L3 台架。

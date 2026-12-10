# 第一轮网页版评审 · 切换与安全节选

定位使用同包 ROUND1_WEB_REVIEW.html 的源码行号。引用中的原框架行号按第一轮报告保留。


## L958 动作图与切换 9 条


## L960 T01 P0 物理Guard超时不得强制ACTIVE 接受 ＋

- L970 主 HTML §2.4/§2.6/§7 涉及 Skill 状态机、allowed_from、next_on_complete、transition_done_when 和路由；请先看上方 E 章。
- L971 参考证据（仅交叉核对）： 对照证据：Action Switch Safety V4；ActionGraph V1.4 · 适用版本：主HTML v1.x
- L973 如果“强制迁入”会使目标技能在物理 Guard 未满足时进入 ACTIVE，这是安全语义错误；若只是切换失败，则必须改写为失败出口。
- L973 打开固定版本主 HTML 可读文本 ↗
- L975 超时只表示没有就绪证据，不表示目标可接管。
- L976 影响： 未站稳或支撑转换未完成时切换。
- L980 区分WAITING/READY/INVALID/FAILED；超时按边合同处理。

## L989 T02 P0 消除can_exit READY过期和同拍故障竞态 接受 ＋

- L999 主 HTML §2.4/§2.6/§7 涉及 Skill 状态机、allowed_from、next_on_complete、transition_done_when 和路由；请先看上方 E 章。
- L1000 参考证据（仅交叉核对）： 对照证据：switch_coordinator_epoch；joint_mux_guard_mode_transition · 适用版本：Runner V1.3/V2
- L1003 主 HTML 没有定义 can_exit READY 的提交前二次确认，也没有定义旧 step 卡住、同拍 Safety 抢占和 commit 代次。
- L1003 打开固定版本主 HTML 可读文本 ↗
- L1005 V1.3标注pre-step READY P0；V2仍有READY绑定成功step问题。
- L1006 影响： 旧READY可能在源状态变化后提交。
- L1010 PREPARE/COMMIT绑定epoch、phase_seq、snapshot_seq、fault_seq和valid_until。

## L1019 T03 P0 交接Profile按边选择，不能通用插值 接受 ＋

- L1029 主 HTML §2.4/§2.6/§7 涉及 Skill 状态机、allowed_from、next_on_complete、transition_done_when 和路由；请先看上方 E 章。
- L1030 参考证据（仅交叉核对）： 对照证据：ActionGraph Profile；Safety V4 · 适用版本：跨策略/跨模式
- L1033 统一插值只是通用示例；不同动作边需要不同的退出、准备、过渡、稳定和恢复 Profile。
- L1033 打开固定版本主 HTML 可读文本 ↗
- L1035 q/kp/kd线性插值不保证有效PD力矩连续。
- L1036 影响： 首拍可能力矩跳变或支撑丢失。
- L1040 每条边声明原子交接、参考斜坡、过渡控制或分区叠加。

## L1049 T04 P0 区分完成、取消、超时、失败和Safety抢占 接受 ＋

- L1059 主 HTML §2.4/§2.6/§7 涉及 Skill 状态机、allowed_from、next_on_complete、transition_done_when 和路由；请先看上方 E 章。
- L1060 参考证据（仅交叉核对）： 对照证据：ActionGraph恢复/复位边 · 适用版本：全部Action
- L1064 原文区分了正常完成和超时，但取消、失败、拒绝、Safety 抢占、提交后不稳定等结果尚未形成统一事件合同。
- L1064 打开固定版本主 HTML 可读文本 ↗
- L1066 多种结果被合并到stand或SOFT_DAMP。
- L1067 影响： 起身/变身/落地失败进入不匹配姿态。
- L1071 每个Action定义终态、退出条件、失败分流和授权。

## L1080 T05 P1 统一allowed_from和请求答复 接受 ＋

- L1090 主 HTML §2.4/§2.6/§7 涉及 Skill 状态机、allowed_from、next_on_complete、transition_done_when 和路由；请先看上方 E 章。
- L1091 参考证据（仅交叉核对）： 对照证据：Runner接口总稿 · 适用版本：API
- L1095 字段有用，但合法性检查需要与机型、动作资产、当前 phase、运行使能和物理 Guard 联合校验。
- L1095 打开固定版本主 HTML 可读文本 ↗
- L1097 bool返回混用拒绝和等待。
- L1098 影响： 调用方无法区分非法请求与暂时不准入。
- L1102 使用REJECTED/WAITING/QUEUED/ACCEPTED/COMMITTED/COMPLETED。

## L1111 T06 P1 运动状态与请求生命周期分离 接受 ＋

- L1121 主 HTML §2.4/§2.6/§7 涉及 Skill 状态机、allowed_from、next_on_complete、transition_done_when 和路由；请先看上方 E 章。
- L1122 参考证据（仅交叉核对）： 对照证据：Runner V2状态机 · 适用版本：状态API
- L1124 请求排队状态与机器人运动状态目前混在同一机制里；需独立定义 received/queued/rejected/cancelled/committed/stable/completed/failed。
- L1124 打开固定版本主 HTML 可读文本 ↗
- L1126 IDLE/ARMING/TRANSITION/ACTIVE与请求状态混在一起。
- L1127 影响： 状态上报不能证明控制权和物理稳定。
- L1131 分别发布request状态、motion状态、owner和stable。

## L1140 T07 P0 Q2B/B2Q必须按phase定义恢复 接受 ＋

- L1150 主 HTML §2.4/§2.6/§7 涉及 Skill 状态机、allowed_from、next_on_complete、transition_done_when 和路由；请先看上方 E 章。
- L1151 参考证据（仅交叉核对）： 对照证据：Collie_Action_Graph_Design.md · 适用版本：四足/双足
- L1155 起身、四足/双足形态切换和跌倒恢复不能仅靠一个 stand 目标概括；每条边要定义目标形态、接触条件和失败落点。
- L1155 打开固定版本主 HTML 可读文本 ↗
- L1157 普通Skill表未覆盖跨形态支撑变化和ABORT/COMPLETE。
- L1158 影响： 错误回放源轨迹可能失去支撑。
- L1162 每阶段声明源回退、目标完成和安全分支。

## L1171 T08 P1 最少跳只搜索已启用普通边 接受 ＋

- L1181 主 HTML §2.4/§2.6/§7 涉及 Skill 状态机、allowed_from、next_on_complete、transition_done_when 和路由；请先看上方 E 章。
- L1182 参考证据（仅交叉核对）： 对照证据：ActionGraph V1.4 · 适用版本：Route
- L1184 图搜索只解决配置图上的拓扑可达，不自动证明当前物理状态、硬件能力和 Guard 允许该边。
- L1184 打开固定版本主 HTML 可读文本 ↗
- L1186 异常/恢复/复位/Dependency混入普通路径会产生假可达。
- L1187 影响： 路由器规划物理不准入路径。
- L1191 普通边搜索；via展开完整边序列；逐跳复核live Guard。

## L1200 T09 P1 Action Graph计数和运行启用按快照分开 修改 ＋

- L1210 主 HTML §2.4/§2.6/§7 涉及 Skill 状态机、allowed_from、next_on_complete、transition_done_when 和路由；请先看上方 E 章。
- L1211 参考证据（仅交叉核对）： 对照证据：Action_Switch_Config index/Validation_Report · 适用版本：V1.4/结构化包/旧工作簿
- L1213 矩阵需要增加配置快照、实际运行使能、动作资产版本和测试状态，避免把“字段已设计”算作“边已可运行”。
- L1213 打开固定版本主 HTML 可读文本 ↗
- L1215 当前V1.4为88显式边+98展开；结构化包89 Transition；Guard/Signal计数不同；顶部102为旧数。
- L1216 影响： 混用计数会误判配置完整度。
- L1220 冻结唯一source commit并重生成所有统计。

## L1227 安全与故障 9 条


## L1229 S01 P0 故障矩阵区分检测和设备实际生效 接受 ＋

- L1239 主 HTML §2.3/§2.4/§5/§6 涉及 SafetyMonitor、降级链、急停和测试预期；请先看上方 F、H 章。
- L1240 参考证据（仅交叉核对）： 对照证据：D0-02/D11；LowCmd事故复核 · 适用版本：全部故障
- L1244 安全判断、软件发命令、设备实际执行、设备状态回证必须分开。
- L1244 打开固定版本主 HTML 可读文本 ↗
- L1246 停发、阻尼、断扭和设备实际状态未分开。
- L1247 影响： 检测成功但设备仍执行旧命令。
- L1251 增加触发、检测、执行者、设备输出、回证、锁存和复位。

## L1260 S02 P0 50ms/30ms阈值按扫描相位重算 接受 ＋

- L1270 主 HTML §2.3/§2.4/§5/§6 涉及 SafetyMonitor、降级链、急停和测试预期；请先看上方 F、H 章。
- L1271 参考证据（仅交叉核对）： 对照证据：Safety V4；D11-02 · 适用版本：20ms扫描
- L1275 50ms、20ms、30ms 必须按扫描相位、时钟域、通信延迟和驱动响应重新计算最坏检测/执行时间。
- L1275 打开固定版本主 HTML 可读文本 ↗
- L1277 50ms阈值+20ms扫描最坏接近70ms；30ms+20ms接近50ms。
- L1278 影响： 不能推出50ms内设备实际停机。
- L1282 分解检测、调度、传输、驱动响应预算并测最坏相位。

## L1291 S03 P0 急停、遥控失权和恢复独立建模 接受 ＋

- L1301 主 HTML §2.3/§2.4/§5/§6 涉及 SafetyMonitor、降级链、急停和测试预期；请先看上方 F、H 章。
- L1302 参考证据（仅交叉核对）： 对照证据：D11-01/02；1207配置 · 适用版本：软停/硬停
- L1306 遥控速度归零、软件急停、硬停、设备失联和复位授权是不同事件，不能共用一个“停”语义。
- L1306 打开固定版本主 HTML 可读文本 ↗
- L1308 软阻尼、停止电机输出、物理急停和自动恢复含义不同。
- L1309 影响： 错误自动恢复或失去支撑。
- L1313 定义controlled stop/damping/passive/hard cut及锁存复位。

## L1322 S04 P0 高动态姿态包络按phase定义 接受 ＋

- L1332 主 HTML §2.3/§2.4/§5/§6 涉及 SafetyMonitor、降级链、急停和测试预期；请先看上方 F、H 章。
- L1333 参考证据（仅交叉核对）： 对照证据：Safety V4；T1对标 · 适用版本：高动态/落地
- L1336 姿态保护豁免必须按动作 phase 生效，不能在整个触发型动作生命周期内无条件关闭。
- L1336 打开固定版本主 HTML 可读文本 ↗
- L1338 姿态guard关闭和仅在腾空豁免的语义不一致。
- L1339 影响： 侧翻或无效落地信号时保护失效。
- L1343 始终有效硬保护+有界phase豁免+信号失效退出。

## L1352 S05 P0 保护覆盖typed command和有效力矩 接受 ＋

- L1362 主 HTML §2.3/§2.4/§5/§6 涉及 SafetyMonitor、降级链、急停和测试预期；请先看上方 F、H 章。
- L1363 参考证据（仅交叉核对）： 对照证据：HG MotorCmd；Safety V4 · 适用版本：所有输出模式
- L1366 需要按 typed command、PD 合成后的有效力矩、变化率、轴类型、组预算和供电限制做最终输出检查。
- L1366 打开固定版本主 HTML 可读文本 ↗
- L1368 仅检查tau_ff无法覆盖q/dq/kp/kd/mode/mask和PD力矩。
- L1369 影响： 实际力矩或模式切换可能超限。
- L1373 按轴类型检查有限性、PD+前馈力矩、变化率和功率。

## L1382 S06 P0 坏输入在推理前阻断 接受 ＋

- L1392 主 HTML §2.3/§2.4/§5/§6 涉及 SafetyMonitor、降级链、急停和测试预期；请先看上方 F、H 章。
- L1393 参考证据（仅交叉核对）： 对照证据：RoboParty obs_manager.cpp；模型历史合同 · 适用版本：NaN/Inf
- L1396 NaN/Inf、无效 quaternion、时间戳过期和关键传感器异常应在进入推理前阻断；推理后检查不能替代输入有效性检查。
- L1396 打开固定版本主 HTML 可读文本 ↗
- L1398 NaN输入推理后再靠输出检查，可能污染历史/隐状态。
- L1399 影响： 后续有限输出仍可能来自污染状态。
- L1403 Snapshot/Tensor先校验；坏帧不推进历史；输出二次校验。

## L1412 S07 P1 抱起、搬运、跌倒和柔顺分开 接受 ＋

- L1422 主 HTML §2.3/§2.4/§5/§6 涉及 SafetyMonitor、降级链、急停和测试预期；请先看上方 F、H 章。
- L1423 参考证据（仅交叉核对）： 对照证据：T1 held/lift资料；AS2W安全资料 · 适用版本：提手/失重/牵手
- L1427 抱起、搬运、腾空、落地、跌倒和人工扶持是不同物理状态，需要不同的可观测判据与保护动作。
- L1427 打开固定版本主 HTML 可读文本 ↗
- L1429 T1现场动作未切换不能证明增益覆盖；提手和足端失重不是同一事件。
- L1430 影响： 可能保留旧速度或错误释放支撑。
- L1434 分离handle_event、lift_estimate、fall_event和hand_guided。

## L1443 S08 P1 安全事实扩展到电量/热/载荷/悬崖/驱动故障 接受 ＋

- L1453 主 HTML §2.3/§2.4/§5/§6 涉及 SafetyMonitor、降级链、急停和测试预期；请先看上方 F、H 章。
- L1454 参考证据（仅交叉核对）： 对照证据：D10-04/D2-10/D11 · 适用版本：全产品
- L1457 电量、温度、驱动故障、悬崖/碰撞、负载和通信健康等安全输入未在主 HTML 安全合同中完整定义。
- L1457 打开固定版本主 HTML 可读文本 ↗
- L1459 仅姿态阈值不能覆盖低电、过热、载荷、悬崖和传感器退化。
- L1460 影响： 能力开放时缺少准入条件。
- L1464 每个安全事实声明owner、单位、时效、失效默认和清除条件。

## L1473 S09 P1 台架故障与网络分段故障不能互相代替 接受 ＋

- L1483 主 HTML §2.3/§2.4/§5/§6 涉及 SafetyMonitor、降级链、急停和测试预期；请先看上方 F、H 章。
- L1484 参考证据（仅交叉核对）： 对照证据：LowCmd事故复核；Safety V4 · 适用版本：App-PC/PC-本体
- L1486 Wi-Fi 断链不等于主机到驱动器总线断链；CRC 错误不等于设备掉电或驱动失效，需分别建故障注入。
- L1486 打开固定版本主 HTML 可读文本 ↗
- L1488 两段链路可能共用AP/网卡/电源；端口连接不等于命令有效。
- L1489 影响： 旧帧可能继续被设备执行。
- L1493 分段断链矩阵并采集主机、总线和设备状态。

## L2535 10. 可实施的最小设计合同


## L2536 10.1 两种实现方式

- L2537 方案 A：单进程多线程 + 独立硬件 watchdog
- L2538 优点：实现简单、IPC 少，适合早期原型。 缺点：进程崩溃、进程内锁死、DDS 阻塞和 SoC 故障可能同时影响控制与保护。 适用条件：设备固件/MCU 已能独立检测命令租约过期，并有实测安全响应。
- L2541 方案 B：Gateway + Worker + RT + Safety + HAL 分进程，硬件 MCU 独立
- L2542 优点：推理、控制、设备写入和安全检测故障域更清楚，可独立测量 Worker deadline、RT 周期和 HAL 写入。 缺点：IPC、时钟、版本和故障恢复更复杂；仍不能替代硬件 MCU。
- L2544 建议：产品目标采用方案 B；AS2-W 原型可以保留方案 A 做功能验证，但不能用原型进程内 watchdog 证明产品安全。

## L2545 10.2 关键消息字段

- L2546 所有控制消息至少带 source 、 session_id 、 seq 、 stamp 、 clock_domain 、 frame_id 、 ttl 、 epoch 、 validity 和 reason_code 。
- L2547 模型候选还带 model_id 、 model_hash 、 obs_seq 、 policy_seq 、 produced_at 和 valid_until 。
- L2548 最终设备命令还带 command_seq 、 axis_id 、 mode 、 q/dq/tau/kp/kd 、 owner 和 owner_epoch 。

## L2549 10.3 切换提交表


## L2550 Request


## L2550 Prepare


## L2550 Source Ready


## L2550 Target Ready


## L2550 Commit


## L2550 Stabilize


## L2550 Running


## L2551 10.4 16 轴所有权示例

- L2552 以下只定义结构，不假设当前轴名和具体双足支撑轴已经冻结。

## L2553 A0…A11 ：12 个腿部关节


## L2553 W0…W3 ：4 个轮轴


## L2553 UpperMask

- L2554 UPPER 、 LEGS 不应是跨形态固定索引。四足时前腿可能承重；双足时部分轴可能变成上肢。必须由 RobotManifest + MorphologyProfile + Action owns_mask 给出具体成员。

## L2555 10.5 代表性 Action/Route/Profile/Guard/Test


## L2556 Action


## L2556 Action


## L2556 Route


## L2556 Profile


## L2556 Guard


## L2556 Guard


## L2556 Dependency


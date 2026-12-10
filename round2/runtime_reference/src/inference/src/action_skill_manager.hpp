// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// as2w ActionSkillManager：技能状态机 + ActionMux（Prompt 3 + 融合方案
// A3/A8/A10 修订）。
//
// 相位机：IDLE → ARMING → TRANSITION → ACTIVE → RETIRING（→ IDLE/ARMING）
// 技能分常驻型（walk/stand）与触发型（jump/flip/standup，v1 空声明等 Collie，
// A8）。
//
// 关键语义（对照 A 工程合同）：
//  - A3：ARMING 的 obs/动作历史预填默认 ZERO（A 工程 arm() 清零、首帧立即
//    出目标；rise63 合同明示"16 维动作历史清零"）。skill.yaml 可显式声明
//    history_prefill: zero|current，t15/rise63 均为 zero。
//  - TRANSITION = A 工程 PolicyHandoff 的推广：动作输出与 kp/kd 同步 lerp
//    （对齐 blend_targets:381-396 的 q/dq/kp/kd 四元插值）。缺省时钟与
//    t15(2.0s)/rise63(0.5s) 合同值由 skill.yaml 提供；transition_time <= 0
//    表示不做状态机混合（A 工程 2026-11-25 标准的直切接管，或后端自带混合）。
//  - 触发型结束（max_duration 超时/落地/用户停止）→ requestSwitch(
//    next_on_complete，缺省 stand)。
//  - 切换门控：allowed_from 邻接表 + 准入门（站姿误差 / 零速 / 安静窗 / 杆回中 /
//    直立 / 入站时长 / 后仰，按时间窗口评估）；按键在受理时即时过门，不满足则
//    "deferred" 且状态不变（A 工程 "B rejected" / "start deferred"）。
//  - ActionMux 输出 ChannelOutput（35 槽五元组 + mask）：v1 仅当前技能写
//    mask（16 轴位全 1），为多通道叠加预留。
//
// 模型手动切换与条件切换的全部逻辑都在这里：按键 → 目标技能由每个技能的
// on_key 表声明；自动链（站稳、落地、跌倒、遥控失联、计时上限）由 auto_chain
// 与 max_duration 声明并在 tick 内评估。观测、推理、机器人接口、安全监视器
// 的边界不在这里打破。
//
// 模型后端经 SkillPolicyBackend 抽象注入（阶段 0b/1 由 core 抽取实现绑定
// ONNX；测试注入桩）——本模块不依赖 rclcpp/ONNX（A10：ROS-free）。

#pragma once

#include <array>
#include <bitset>
#include <chrono>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "as2w_interface/frame_codec.hpp"
#include "as2w_interface/hg_types.hpp"
#include "safety/as2w_safety_monitor.hpp"

namespace as2w {

using as2w_interface::kJointCount;
using as2w_interface::kMotorSlotCount;

enum class SkillType { Persistent, Triggered, Transition };
enum class SkillPhase { Idle, Arming, Transition, Active, Retiring };

// ---- B3: 复合准入门条件 ----
struct AdmissionCondition {
    std::string type;   // "pose_error", "zero_speed", "quiet_window", "sticks_centered",
                        // "upright", "hold_time", "reared"
    float threshold;    // 门限（reared：投影重力 gx 上限，须 ≤）
    float dwell_seconds; // 驻留时长：窗口内全程满足（0 = 瞬时）
    float threshold2 = 0.0f;  // reared：|gy| 上限
    std::string ref;    // pose_error 的参考姿态取自哪个技能的 joint_defaults（空 = 本技能）
    // 内部运行态（tick 驱动）
    float elapsed = 0;
    bool met = false;
};

// ---- B1: 自动链条件 ----
struct AutoChainRule {
    std::string condition_type;  // "rise_settled", "landed", "fall", "timeout", "remote_lost",
                                 // "chain_timeout"（会话链上限，见 ActionSkillManager::setChainCap）
    float delay_seconds;         // 条件满足后延迟多少秒再切换
    std::string next_skill;      // 条件满足后切到哪个技能；"emergency" = 急停
    bool forced = false;        // 是否绕过 allowed_from
    // 刹车（A 工程 Brake）：条件触发后不立刻切换，先在本技能内把指令清零、策略照常运行，
    // 等轮速低于 brake_wheel_dq 并保持 brake_dwell_s 再切到 next_skill。
    // 1127 只有滑行的遥控超时走这条路；刹车期间 Y 把目标改为 next_skill 之外登记的趴下技能
    bool brake = false;
    float brake_wheel_dq = 0.5f;
    float brake_dwell_s = 0.3f;
    // 内部运行态
    float condition_elapsed = 0;
    float delay_elapsed = 0;
};

// skill.yaml 装载后的技能定义（合同段字段在 core 抽取层并入 PolicyBackend，
// 此处只保留状态机相关元数据 + A5 限幅带引用）
struct SkillDef {
    std::string name;
    SkillType type = SkillType::Persistent;
    // 邻接表：允许从哪些技能切入本技能（空 = 任意，包括从 Idle）
    std::vector<std::string> allowed_from;
    // 过渡参数（t15: 2.0s；rise63: 0.5s——合同值）
    // transition_time <= 0：状态机不做入场混合（后端自带，如起身磁带的实测姿态混合）
    float transition_time = 0.2f;
    float transition_min_time = 0.2f;   // 双门限下限
    float transition_timeout = 1.0f;    // 双门限上限（超时强制迁移）
    std::string transition_done_when;   // 空 = 纯时钟
    // 切换被受理后当前技能还要运行多久（退站）：-1 = 沿用 transition_time；
    // 0 = 立即切（A 工程语义：按键受理的下一拍就换控制器）
    float retire_time = -1.0f;
    // 触发型参数 / 计时上限：> 0 时对全部技能类型生效，Active 计时到点切 next_on_complete
    float max_duration = 0.0f;          // 0 = 不限
    std::string next_on_complete = "stand";
    // A3：历史预填语义（zero = A 工程 arm() 合同）
    bool history_prefill_zero = true;
    // 前置条件
    bool require_normal_safety = true;  // 切入前 SafetyMonitor 必须 Normal
    // A5：本技能的限幅带（缺省 t15 档，rise63 由 yaml 覆盖放宽）
    FieldSafetyProfile limits;
    // ---- B1: 自动链（运行中条件满足自动切换）----
    std::vector<AutoChainRule> auto_chain_rules;
    // ---- B3: 复合准入门（切入本技能前需全部满足）----
    std::vector<AdmissionCondition> admission_conditions;
    // 按来源技能覆盖的准入门（A 工程：从站定按 B 要过安静窗，从踏步按 B 只看零速 + 站姿）
    std::map<std::string, std::vector<AdmissionCondition>> admission_from;
    // ---- B4: per-state 安全档（激活时切换 SafetyMonitor 限幅带）----
    bool has_safety_profile = false;
    FieldSafetyProfile safety_profile;
    // ---- B4: 姿态守卫按技能启停（rise63 类技能开启；四足站立 gravity_x=0 会合法越界，须关闭）
    bool attitude_guard_enabled = false;
    float posture_guard_delay_s = 1.2f;
    float reared_gravity_x = -0.50f;
    float max_roll_gravity_y = 0.60f;
    // 直立丢失守卫（A 工程 LandHold）：重力 z 高于 lost_gravity_z（翻到背上）或滚转超过
    // max_roll_gravity_y 即违规。attitude_guard 仍为总开关
    bool upright_guard_enabled = false;
    float lost_gravity_z = 0.50f;
    // 违规须持续多久才动作（A 工程滑行 / 冻结 0.3 s、四轮站定 0.5 s；0 = 一拍即动作）
    float posture_violation_dwell_s = 0.0f;
    // ---- 会话链上限的起算点：从这些来源技能切入本技能时重新起算（A 工程只认四足站定按 B）----
    std::vector<std::string> chain_reset_from;
    // ---- N2: per-policy 关节映射（BY-LEG vs BY-TYPE）----
    std::vector<int> pol2cfg;  // 策略序→配置序映射（空 = 单位映射）
    // ---- N3: 逐轴动作缩放（flatstep hip 0.125 vs thigh/calf 0.25）----
    std::vector<float> leg_scale_per_axis;  // 空 = 统一用 leg_action_scale
    // ---- N4: masked action indices（b14000/glide 屏蔽部分轴）----
    std::vector<int> masked_action_indices;  // 策略序中被屏蔽的轴（置 0）
    // ---- B3: 准入姿态误差门用的默认关节角 ----
    std::array<float, 16> joint_defaults{};
    // ---- 手动切换：按键 → 目标技能（"A"/"B"/"Y"/"START"；"emergency" = 急停）----
    std::map<std::string, std::string> on_key;
    // ---- 杆量 → 速度指令（"" = 沿用集成层给的 command；"linear" 三轴线性；"glide" 带 vx 窗口）----
    std::string stick_map;
    float vx_limit = 0.0f, vy_limit = 0.0f, wz_limit = 0.0f;
    float stick_deadzone = 0.05f, stick_full = 0.85f;
    float vx_floor = 0.0f;       // glide：死区边沿处的最小 |vx|
    float cmd_accel = 0.0f;      // 指令加速率上限（每秒）；0 = 不限
    float cmd_decel = 0.0f;      // 指令减速率上限；0 = 不限
};

// 后端步进的附加输入（下法脚本需要机体俯仰；多数控制器忽略）
struct BackendStepInfo {
    std::array<float, 3> gravity{0.0f, 0.0f, -1.0f};  // 机体坐标系投影重力（直立 (0,0,-1)）
    float dt = 0.02f;                                   // 本拍周期
};

// 技能策略后端（抽象：core 抽取的 PolicyRunner 实现之；测试注入桩）
class SkillPolicyBackend {
public:
    virtual ~SkillPolicyBackend() = default;
    // A3：ARMING 时复位历史（zero 语义由实现保证）
    virtual void reset(const std::string& skill) = 0;
    // 带入场目标的复位：entry = 切换前最后一拍输出（趴下 / 冻结 / 下法等脚本用它做起点）
    virtual void resetWithEntry(const std::string& skill,
                               const as2w_interface::JointTargets& entry) {
        (void)entry;
        reset(skill);
    }
    // 单步推理：输入传感器 + 命令，输出 16 轴目标（q/dq/kp/kd/tau）
    virtual as2w_interface::JointTargets step(
        const std::string& skill, const as2w_interface::JointSensors& sensors,
        const std::array<float, 3>& command) = 0;
    // 带附加输入的单步（缺省转发到 step）
    virtual as2w_interface::JointTargets stepEx(
        const std::string& skill, const as2w_interface::JointSensors& sensors,
        const std::array<float, 3>& command, const BackendStepInfo& info) {
        (void)info;
        return step(skill, sensors, command);
    }
    // 过渡型技能的后端完成信号（磁带播完、脚本走完）。缺省 false：只由状态机按 max_duration 判定完成。
    virtual bool finished(const std::string& skill) {
        (void)skill;
        return false;
    }
};

// ActionMux 输出：35 槽五元组 + 掩码（v1 单通道；多通道叠加预留）
struct ChannelOutput {
    std::array<float, kMotorSlotCount> q_des{};
    std::array<float, kMotorSlotCount> dq_des{};
    std::array<float, kMotorSlotCount> tau_ff{};
    std::array<float, kMotorSlotCount> kp{};
    std::array<float, kMotorSlotCount> kd{};
    std::bitset<kMotorSlotCount> mask;  // 参与下发的槽位
};

// tick 上下文（主循环每周期组装）
struct SkillTickContext {
    as2w_interface::JointSensors sensors;   // 实测
    std::array<float, 3> command{0, 0, 0};  // 速度命令（集成层直接给；技能声明 stick_map 时被覆盖）
    float dt = 0.02f;                       // 周期（50Hz）
    bool user_stop = false;                 // 用户停止（遥控通道）
    // ---- 姿态与遥控原始输入（条件切换在本模块内评估）----
    std::array<float, 3> gravity{0.0f, 0.0f, -1.0f};  // 投影重力：姿态门、落地 / 跌倒检测、下法脚本
    std::array<float, 3> sticks{0.0f, 0.0f, 0.0f};    // 遥控杆量原始值 (lx, rx, ly)，右 / 前为正
    bool remote_valid = true;                          // 遥控帧有效；持续 false → remote_lost
};

class ActionSkillManager {
public:
    explicit ActionSkillManager(std::shared_ptr<SkillPolicyBackend> backend);
    ~ActionSkillManager() = default;

    ActionSkillManager(const ActionSkillManager&) = delete;
    ActionSkillManager& operator=(const ActionSkillManager&) = delete;

    // ---- 装载 ----
    // 注册技能定义（skill.yaml 解析由集成层完成后传入；这里保持 ROS-free）
    void registerSkill(const SkillDef& def);
    // 空技能检查：至少要有 stand（A8：v1 实装 stand+walk）
    bool hasSkill(const std::string& name) const;
    std::vector<std::string> listSkills() const;
    // 按名查技能定义（预检用：趴姿门限取自起身磁带的首帧）。没有返回 nullptr；
    // 指针在再次 registerSkill 前有效
    const SkillDef* findSkill(const std::string& name) const;

    // ---- 按键（手动切换的唯一入口；语义由当前技能的 on_key 表决定）----
    // 按下沿调用。返回空串 = 受理；"ignored" = 当前状态该键无绑定；
    // "deferred: <条件>" = 准入门未满足，状态不变；"rejected: ..." = 邻接表 / 降级锁拒绝。
    // Idle 态只受理 A（→ 起身）；急停键 X 不经这里，由集成层直接送 SafetyMonitor。
    std::string pressKey(const std::string& key);
    // 每拍送入按键电平（长按判定：滑行中长按 Y ≥ 1 s 可越过零速门）
    void setKeyLevel(const std::string& key, bool down);

    // ---- 切换请求（集成层 / SafetyMonitor 强制迁移共用入口）----
    // 返回空串 = 受理；非空 = 拒绝原因（"rejected: not allowed_from"、"deferred: ..." 等）
    std::string requestSwitch(const std::string& name, bool forced = false);
    // SafetyMonitor 强制迁移权（forced=true：跳过邻接表与前置条件，仅保留
    // 队列纪律——降级链必须无条件可达 stand）
    std::string forceTransition(const std::string& name) {
        return requestSwitch(name, /*forced=*/true);
    }

    // ---- 主循环驱动 ----
    // 返回 mux 输出；相位机推进。safety 参数为当前裁决（用于降级期间清队列、
    // FallbackStand 强制切 stand 的协同）
    ChannelOutput tick(const SkillTickContext& context, const SafetyVerdict& safety);

    // ---- 状态查询（GET_STATUS 对接点） ----
    SkillPhase phase() const;
    std::string currentSkill() const;
    std::string pendingSwitch() const;  // 排队中的切换（空 = 无）
    // 切换是否处于降级锁定（SafetyMonitor != Normal 时新请求被清队/拒绝）
    bool degradedLock() const { return degraded_lock_; }

    // 测试辅助：注入 SafetyHooks 所需的回调接线由集成层完成
    void setDegradedLock(bool locked) { degraded_lock_ = locked; }
    // 急停后让状态机回 Idle（不再产出目标，目标由执行层的紧急通道接管）
    void forceIdle(const std::string& reason);

    // ---- 会话链上限（A 工程 kChainAbsoluteCapSeconds）：从 chain_reset_from 指定的切换起算，
    // 到点后由各技能的 "chain_timeout" 自动链规则兜底（滑行落地、起身下法、站定趴下……）。
    // 0 = 关闭。须在运行前设置
    void setChainCap(float seconds);
    // 当前技能是否处于刹车（遥控超时后的受控停车，策略照常运行、指令清零）
    bool braking() const { return braking_; }

    // ---- B4: 技能生命周期回调（集成层接 SafetyMonitor 的 setActiveProfile / setAttitudeGuard）----
    // 技能被切入（Arming 开始）时调用：此时即产生该技能的目标，保护带应在此切换。
    // 回调在持有状态机锁时调用，回调内不得再调用本状态机的接口。
    std::function<void(const std::string& skill_name, const SkillDef& def)> on_skill_armed;
    // 进入 Active 时调用（含技能名，便于查 SkillDef 的 safety_profile / attitude_guard）
    std::function<void(const std::string& skill_name)> on_skill_entered_active;
    // 离开 Active 时调用
    std::function<void(const std::string& skill_name)> on_skill_leaving_active;
    // 状态迁移日志：from / to 为技能名，Idle 态传 "Passive"
    std::function<void(const std::string& from, const std::string& to, const std::string& reason)> on_transition;
    // 条件触发的急停（跌倒、后仰丢失、遥控失联）：集成层转给 SafetyMonitor
    std::function<void(const std::string& skill_name, const std::string& reason)> on_emergency;

private:
    struct PendingRequest {
        std::string name;
        std::chrono::steady_clock::time_point queued_at;
        bool forced = false;
        bool valid = false;
    };

    // 内部实现（调用方必须已持 mutex_；避免自锁死锁）
    std::string requestSwitchLocked(const std::string& name, bool forced, bool bypass_zero_speed);
    std::string gateCheckLocked(const std::string& name, bool bypass_zero_speed);
    std::string beginSwitchLocked(const std::string& name, bool forced, const std::string& reason);
    std::string tryAbsorbPendingLocked(const SkillTickContext* ctx);
    bool evaluateAutoChainLocked(SkillDef& def, const SkillTickContext& ctx, float dt,
                                 bool settled, bool fallen);
    void fireEmergencyLocked(const std::string& reason);
    void completeToNextLocked(const SkillDef& def, const std::string& reason);
    as2w_interface::JointTargets stepBackendLocked(const std::string& skill,
                                                   const SkillTickContext& ctx,
                                                   const SkillDef* def);
    std::array<float, 3> commandForLocked(const SkillDef& def, const SkillTickContext& ctx);
    void logTransitionLocked(const std::string& from, const std::string& to, const std::string& reason);
    ChannelOutput muxFromTargets(const as2w_interface::JointTargets& targets) const;
    static void blendTargets(as2w_interface::JointTargets& out,
                             const as2w_interface::JointTargets& from,
                             const as2w_interface::JointTargets& to, float alpha);

    std::shared_ptr<SkillPolicyBackend> backend_;
    std::map<std::string, SkillDef> skills_;

    mutable std::mutex mutex_;
    SkillPhase phase_ = SkillPhase::Idle;
    std::string current_;                 // 当前技能（Idle 时为空）
    std::string fallback_skill_ = "stand";

    // 上一拍输出（TRANSITION 起点来源：A 工程 PolicyHandoff 从上一状态混合）
    as2w_interface::JointTargets last_targets_{};
    bool last_targets_valid_ = false;

    // TRANSITION 状态
    float transition_elapsed_ = 0.0f;
    as2w_interface::JointTargets transition_from_{};  // 过渡起点目标
    as2w_interface::JointTargets transition_to_{};    // 过渡终点（每拍刷新）
    bool transition_condition_met_ = false;

    // ARMING 状态
    float arming_elapsed_ = 0.0f;

    // ACTIVE 状态（计时）
    float active_elapsed_ = 0.0f;

    // RETIRING 状态
    float retiring_elapsed_ = 0.0f;

    // 排队切换（单队列 1 条；5s 过期撤销）
    PendingRequest pending_{};
    std::chrono::seconds pending_ttl_{5};

    // 降级锁定（SafetyMonitor != Normal）
    bool degraded_lock_ = false;

    // ---- 1127 语义的内部状态 ----
    SkillTickContext last_ctx_{};                 // 最近一拍上下文（按键受理时过门用）
    float clock_ = 0.0f;                         // 累计时间（按 dt）
    float entered_active_at_ = 0.0f;             // 当前技能进入 Active 的时刻（hold_time 门）
    std::deque<std::pair<float, float>> wheel_hist_{};  // (t, max|轮 dq|)
    std::deque<std::pair<float, float>> leg_hist_{};    // (t, max|腿 dq|)
    std::map<std::string, float> held_{};        // 按键 → 已按住秒数
    std::string deferred_key_, deferred_target_;  // 被零速门推迟的按键（长按可越过）
    bool deferred_bypassable_ = false;
    std::array<float, 3> command_{};           // 斜率限制后的指令
    // ---- 刹车（A 工程 State::Brake）：仍是当前技能在跑，只是指令清零 ----
    bool braking_ = false;                     // 无锁读（braking() 给日志用）
    std::string brake_next_, brake_goal_;      // 轮稳后的目标；Y 改为 squat，A 改回 brake_next_
    bool brake_forced_ = false;
    float brake_wheel_dq_ = 0.5f, brake_dwell_s_ = 0.3f;
    float brake_since_ = 0.0f;                // 进入刹车的时刻（clock_）
    // ---- 会话链上限 ----
    float chain_cap_seconds_ = 0.0f;           // 0 = 关闭
    bool chain_armed_ = false;
    float chain_started_at_ = 0.0f;
    // 条件检测
    float settled_since_ = -1.0f;              // 后仰站稳起始时刻（<0 = 未满足）
    int landed_frames_ = 0;
    bool landed_ = false;
};

}  // namespace as2w


// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// ActionSkillManager 完整实现（含 1127 四合一执行逻辑）。
//
// B1: Active 分支内评估自动链（站稳 / 落地 / 跌倒 / 遥控失联 / 计时）并切换或急停
// B2: Transition 型技能后端完成（磁带 / 脚本走完）或计时上限 → next_on_complete
// B3: 按键受理时即时过准入门（按时间窗口评估）；不满足则 deferred，状态不变。
//     带准入门的技能从 Idle 切入同样过门；被零速门推迟的按键长按 1 s 可越过
// B4: 技能切入即触发 on_skill_armed（集成层切 SafetyMonitor 安全档 / 姿态守卫）；
//     进入 Active 另有回调
// K:  按键 → 目标技能由每个技能的 on_key 表声明；Idle 态只受理 A（起身）

#include "action_skill_manager.hpp"

#include <algorithm>
#include <cmath>

namespace as2w {

using as2w_interface::JointTargets;
using as2w_interface::kJointCount;
using as2w_interface::kLegJointCount;

// 1127 实测常量（as2w_publish.cpp）
constexpr float kSettledGravityX = -0.90f;   // 后仰站稳：gx ≤ -0.90
constexpr float kSettledRoll = 0.30f;        // 且 |gy| ≤ 0.30
constexpr float kSettledDwellS = 0.30f;      // 持续 0.30 s
constexpr float kLandedGravityZ = -0.96f;    // 落地锁存：gz ≤ -0.96
constexpr int kLandedFrames = 3;             // 连续 3 帧
constexpr float kFallGravityZ = -0.52f;      // 跌倒：gz > -0.52（约 59° 倾斜）
constexpr float kHoldBypassS = 1.0f;         // 长按 Y ≥ 1 s 越过零速门
constexpr const char* kIdle = "Passive";
constexpr float kWindowSeconds = 0.7f;       // 门限评估窗口（最长驻留 0.5 s + 余量）

// 时间窗口：保留最近 kWindowSeconds 内的采样
static void pushWindow(std::deque<std::pair<float, float>>& w, float t, float v) {
    w.emplace_back(t, v);
    while (w.size() > 2 && w.front().first < t - kWindowSeconds) w.pop_front();
}

// 窗口内（最近 dwell 秒）全程 ≤ thr；dwell ≤ 0 只看当前值
static bool windowWithin(const std::deque<std::pair<float, float>>& w, float t, float dwell,
                         float thr) {
    if (dwell <= 0.0f) return w.empty() || w.back().second <= thr;
    bool any = false;
    for (auto it = w.rbegin(); it != w.rend() && it->first >= t - dwell - 1e-6f; ++it) {
        any = true;
        if (it->second > thr) return false;
    }
    return any;
}

static bool sticksCentred(const SkillTickContext& ctx, float thr) {
    return std::fabs(ctx.sticks[0]) < thr && std::fabs(ctx.sticks[1]) < thr &&
           std::fabs(ctx.sticks[2]) < thr;
}

ActionSkillManager::ActionSkillManager(std::shared_ptr<SkillPolicyBackend> backend)
    : backend_(std::move(backend)) {}

void ActionSkillManager::registerSkill(const SkillDef& def) {
    std::lock_guard<std::mutex> lock(mutex_);
    skills_[def.name] = def;
}

bool ActionSkillManager::hasSkill(const std::string& name) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return skills_.count(name) > 0;
}

std::vector<std::string> ActionSkillManager::listSkills() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> out;
    out.reserve(skills_.size());
    for (const auto& kv : skills_) out.push_back(kv.first);
    return out;
}

const SkillDef* ActionSkillManager::findSkill(const std::string& name) const {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = skills_.find(name);
    return it == skills_.end() ? nullptr : &it->second;
}

std::string ActionSkillManager::requestSwitch(const std::string& name, bool forced) {
    std::lock_guard<std::mutex> lock(mutex_);
    return requestSwitchLocked(name, forced, false);
}

// ---- 按键 ----

std::string ActionSkillManager::pressKey(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!held_.count(key)) held_[key] = 0.0f;
    if (phase_ == SkillPhase::Idle) {
        if (key != "A" || !skills_.count("stand_up")) return "ignored";
        return requestSwitchLocked("stand_up", false, false);
    }
    if (current_.empty()) return "ignored";
    if (braking_) {
        // A 工程 Brake：轮稳之前只认 Y（目标改为趴下）与 A（目标仍是回站），其余忽略
        if (key == "Y") {
            brake_goal_ = "squat";
            return "";
        }
        if (key == "A") {
            brake_goal_ = brake_next_;
            return "";
        }
        return "ignored";
    }
    const auto& def = skills_[current_];
    const auto it = def.on_key.find(key);
    if (it == def.on_key.end()) return "ignored";
    if (it->second == "emergency") {
        fireEmergencyLocked("key " + key);
        return "";
    }
    const std::string r = requestSwitchLocked(it->second, false, false);
    deferred_key_.clear();
    deferred_bypassable_ = false;
    if (r.rfind("deferred:", 0) == 0) {
        deferred_key_ = key;
        deferred_target_ = it->second;
        // 只有零速门一项不满足时，长按才能越过
        deferred_bypassable_ = gateCheckLocked(it->second, true).empty();
    }
    return r;
}

void ActionSkillManager::setKeyLevel(const std::string& key, bool down) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (down) {
        if (!held_.count(key)) held_[key] = 0.0f;
        return;
    }
    held_.erase(key);
    if (deferred_key_ == key) {
        deferred_key_.clear();
        deferred_bypassable_ = false;
    }
}

void ActionSkillManager::forceIdle(const std::string& reason) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!current_.empty()) {
        if (on_skill_leaving_active) on_skill_leaving_active(current_);
        logTransitionLocked(current_, kIdle, reason);
    }
    phase_ = SkillPhase::Idle;
    current_.clear();
    pending_ = PendingRequest{};
    deferred_key_.clear();
    braking_ = false;
    brake_goal_.clear();
}

void ActionSkillManager::setChainCap(float seconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    chain_cap_seconds_ = seconds;
}

// ---- 内部实现（调用方必须已持 mutex_）----

std::string ActionSkillManager::gateCheckLocked(const std::string& name, bool bypass_zero_speed) {
    auto& def = skills_[name];
    const auto& ctx = last_ctx_;
    // 来源技能有专门的门就用它（例如从踏步按 B 只看零速 + 站姿）
    std::vector<AdmissionCondition>* conds = &def.admission_conditions;
    const auto from_it = def.admission_from.find(current_);
    if (!current_.empty() && from_it != def.admission_from.end()) conds = &from_it->second;
    for (auto& cond : *conds) {
        bool ok = true;
        const float dwell = cond.dwell_seconds;
        if (cond.type == "pose_error") {
            const auto& ref = cond.ref.empty() ? def : skills_[cond.ref];
            float max_err = 0;
            for (int i = 0; i < kLegJointCount; ++i) {
                max_err = std::max(max_err, std::fabs(ctx.sensors.q[static_cast<std::size_t>(i)] -
                                                        ref.joint_defaults[static_cast<std::size_t>(i)]));
            }
            ok = max_err <= cond.threshold;
        } else if (cond.type == "zero_speed") {
            // A 工程语义：杆回中 且 |轮 dq| 全程不超门限
            ok = (bypass_zero_speed ||
                  windowWithin(wheel_hist_, clock_, dwell, cond.threshold)) &&
                 sticksCentred(ctx, 0.05f);
        } else if (cond.type == "quiet_window") {
            ok = windowWithin(leg_hist_, clock_, dwell, cond.threshold);
        } else if (cond.type == "sticks_centered") {
            ok = sticksCentred(ctx, cond.threshold);
        } else if (cond.type == "upright") {
            ok = -ctx.gravity[2] >= cond.threshold;
        } else if (cond.type == "hold_time") {
            ok = phase_ == SkillPhase::Active && clock_ - entered_active_at_ >= cond.threshold;
        } else if (cond.type == "reared") {
            ok = ctx.gravity[0] <= cond.threshold && std::fabs(ctx.gravity[1]) <= cond.threshold2;
        }
        cond.met = ok;
        if (!ok) return "deferred: " + cond.type;
    }
    return "";
}

std::string ActionSkillManager::requestSwitchLocked(const std::string& name, bool forced,
                                                    bool bypass_zero_speed) {
    if (!skills_.count(name)) return "rejected: unknown skill";
    if (name == current_ && phase_ != SkillPhase::Idle) return "rejected: already active";

    if (degraded_lock_ && !forced) {
        pending_ = PendingRequest{};
        return "rejected: degraded (safety lock)";
    }

    if (phase_ == SkillPhase::Idle) {
        if (!forced) {
            const std::string gate = gateCheckLocked(name, bypass_zero_speed);
            if (!gate.empty()) return gate;
        }
        return beginSwitchLocked(name, forced, "key");
    }

    if (pending_.valid) return "rejected: queue occupied";

    if (!forced) {
        const auto& def = skills_[name];
        if (!def.allowed_from.empty() && !current_.empty() &&
            std::find(def.allowed_from.begin(), def.allowed_from.end(), current_) ==
                def.allowed_from.end()) {
            return "rejected: not allowed_from";
        }
        if (def.require_normal_safety && degraded_lock_) {
            return "rejected: safety not normal";
        }
        // 受理时即时过门：不满足则 deferred，状态不变
        const std::string gate = gateCheckLocked(name, bypass_zero_speed);
        if (!gate.empty()) return gate;
    }

    // A 工程语义：受理的下一拍就换控制器（retire_time = 0）；否则走退站链
    if (skills_[current_].retire_time == 0.0f &&
        (phase_ == SkillPhase::Active || phase_ == SkillPhase::Transition)) {
        return beginSwitchLocked(name, forced, "key");
    }

    pending_ = PendingRequest{name, std::chrono::steady_clock::now(), forced, true};

    if (phase_ == SkillPhase::Active) {
        phase_ = SkillPhase::Retiring;
        retiring_elapsed_ = 0.0f;
    }
    return "";
}

std::string ActionSkillManager::beginSwitchLocked(const std::string& name, bool forced,
                                                  const std::string& reason) {
    const auto& def = skills_[name];
    if (!forced) {
        if (!def.allowed_from.empty() && !current_.empty() &&
            std::find(def.allowed_from.begin(), def.allowed_from.end(), current_) ==
                def.allowed_from.end()) {
            return "rejected: not allowed_from";
        }
        if (def.require_normal_safety && degraded_lock_) {
            return "rejected: safety not normal";
        }
    }
    // 入场目标 = 切换前最后一拍输出；没有则取实测姿态、零增益
    JointTargets entry{};
    if (last_targets_valid_) {
        entry = last_targets_;
    } else {
        for (std::size_t i = 0; i < kJointCount; ++i) {
            entry[i].q = last_ctx_.sensors.q[i];
        }
    }
    const std::string from = current_.empty() ? std::string(kIdle) : current_;
    if (!current_.empty() && on_skill_leaving_active) on_skill_leaving_active(current_);
    backend_->resetWithEntry(name, entry);
    phase_ = SkillPhase::Arming;
    arming_elapsed_ = 0.0f;
    current_ = name;
    command_ = {0.0f, 0.0f, 0.0f};
    deferred_key_.clear();
    deferred_bypassable_ = false;
    braking_ = false;
    brake_goal_.clear();
    // A 工程会话上限的起算点：从登记的来源技能切入时重新起算（四足站定按 B → 起身）。
    // 上限关闭（0）时不起算，否则 "chain_timeout" 规则一进技能就满足
    if (chain_cap_seconds_ > 0.0f) {
        for (const auto& src : def.chain_reset_from) {
            if (src == from) {
                chain_armed_ = true;
                chain_started_at_ = clock_;
            }
        }
    }
    logTransitionLocked(from, name, reason);
    // B4：切入即产生该技能的目标，保护带 / 姿态守卫在此切换
    if (on_skill_armed) on_skill_armed(name, def);
    return "";
}

void ActionSkillManager::logTransitionLocked(const std::string& from, const std::string& to,
                                             const std::string& reason) {
    if (on_transition) on_transition(from, to, reason);
}

void ActionSkillManager::fireEmergencyLocked(const std::string& reason) {
    // 目标由执行层的紧急通道接管（被动阻尼），状态机回 Idle
    if (on_emergency) on_emergency(current_, reason);
    const std::string from = current_.empty() ? std::string(kIdle) : current_;
    if (!current_.empty() && on_skill_leaving_active) on_skill_leaving_active(current_);
    logTransitionLocked(from, kIdle, reason);
    phase_ = SkillPhase::Idle;
    current_.clear();
    pending_ = PendingRequest{};
    deferred_key_.clear();
    braking_ = false;
    brake_goal_.clear();
}

void ActionSkillManager::completeToNextLocked(const SkillDef& def, const std::string& reason) {
    const std::string next = def.next_on_complete;
    const std::string from = current_;
    if (next == "emergency") {
        fireEmergencyLocked(reason);
        return;
    }
    if (on_skill_leaving_active) on_skill_leaving_active(from);
    phase_ = SkillPhase::Idle;
    current_.clear();
    if (!next.empty() && next != kIdle && skills_.count(next)) {
        // Transition 完成 / 计时到点是无条件的
        beginSwitchLocked(next, true, reason);
    } else {
        logTransitionLocked(from, kIdle, reason);
    }
}

bool ActionSkillManager::evaluateAutoChainLocked(SkillDef& def, const SkillTickContext& ctx,
                                                  float dt, bool settled, bool fallen) {
    // 刹车期间只走"轮稳后切换"（见 tick），其余自动链一律不评估（A 工程 Brake 没有别的出口）
    if (braking_) return false;
    // 会话链上限到点时若处在没有兜底规则的技能里，计时作废，之后不再补发（A 工程同式）
    if (chain_armed_ && chain_cap_seconds_ > 0.0f &&
        clock_ - chain_started_at_ >= chain_cap_seconds_) {
        bool has_chain_rule = false;
        for (const auto& r : def.auto_chain_rules) {
            has_chain_rule = has_chain_rule || r.condition_type == "chain_timeout";
        }
        if (!has_chain_rule) chain_armed_ = false;
    }
    for (auto& rule : def.auto_chain_rules) {
        bool met = false;
        if (rule.condition_type == "rise_settled") {
            met = settled;
        } else if (rule.condition_type == "landed") {
            met = landed_;
        } else if (rule.condition_type == "fall") {
            met = fallen;
        } else if (rule.condition_type == "timeout") {
            met = def.max_duration > 0.0f && active_elapsed_ >= def.max_duration;
        } else if (rule.condition_type == "remote_lost") {
            met = !ctx.remote_valid;
        } else if (rule.condition_type == "chain_timeout") {
            met = chain_armed_ && clock_ - chain_started_at_ >= chain_cap_seconds_;
        } else {
            continue;  // 未知条件不触发
        }
        if (met) {
            rule.condition_elapsed += dt;
            rule.delay_elapsed += dt;
        } else {
            rule.condition_elapsed = 0;
            rule.delay_elapsed = 0;
        }
        // 必须以"条件满足"为前提：否则延迟为 0 的规则会在 0 >= 0 时无条件触发
        if (met && rule.delay_elapsed >= rule.delay_seconds) {
            if (rule.condition_type == "chain_timeout") chain_armed_ = false;  // 只兜底一次
            if (rule.next_skill == "emergency") {
                fireEmergencyLocked(rule.condition_type);
                return true;
            }
            if (rule.brake) {
                // A 工程 start_brake：留在本技能，指令立即清零，轮稳后再切到 next_skill
                braking_ = true;
                brake_next_ = rule.next_skill;
                brake_goal_.clear();
                brake_forced_ = rule.forced;
                brake_wheel_dq_ = rule.brake_wheel_dq;
                brake_dwell_s_ = rule.brake_dwell_s;
                brake_since_ = clock_;
                command_ = {0.0f, 0.0f, 0.0f};
                if (on_transition) on_transition(current_, "brake", rule.condition_type);
                return false;
            }
            const std::string result = requestSwitchLocked(rule.next_skill, rule.forced, false);
            if (result.empty()) return true;
            rule.delay_elapsed = 0;  // 失败则下一帧重试
        }
    }
    return false;
}

std::string ActionSkillManager::tryAbsorbPendingLocked(const SkillTickContext* ctx) {
    (void)ctx;
    if (!pending_.valid) return "";
    // 5s 过期撤销
    if (std::chrono::steady_clock::now() - pending_.queued_at > pending_ttl_) {
        pending_ = PendingRequest{};
        return "stale";
    }
    const auto name = pending_.name;
    const bool forced = pending_.forced;
    pending_ = PendingRequest{};
    return requestSwitchLocked(name, forced, false);
}

std::array<float, 3> ActionSkillManager::commandForLocked(const SkillDef& def,
                                                          const SkillTickContext& ctx) {
    const float lx = ctx.sticks[0], rx = ctx.sticks[1], ly = ctx.sticks[2];
    const float dz = def.stick_deadzone, full = def.stick_full;
    std::array<float, 3> target{0.0f, 0.0f, 0.0f};
    if (def.stick_map == "glide") {
        // A 工程 map_c1glide_joystick_command：LY → vx 落在 [floor, limit] 窗口；RX → wz；无 vy
        if (std::fabs(ly) > dz && def.vx_limit > 0.0f) {
            const float t = std::clamp((std::fabs(ly) - dz) / (full - dz), 0.0f, 1.0f);
            const float floor_v = std::min(def.vx_floor, def.vx_limit);
            const float mag = std::clamp(floor_v + t * (def.vx_limit - floor_v), floor_v, def.vx_limit);
            target[0] = std::copysign(mag, ly);
        }
        if (std::fabs(rx) > dz) {
            target[2] = std::clamp(-rx * def.wz_limit / full, -def.wz_limit, def.wz_limit);
        }
    } else {
        if (std::fabs(ly) > dz) target[0] = std::clamp(ly * def.vx_limit / full, -def.vx_limit, def.vx_limit);
        if (std::fabs(lx) > dz) target[1] = std::clamp(-lx * def.vy_limit / full, -def.vy_limit, def.vy_limit);
        if (std::fabs(rx) > dz) target[2] = std::clamp(-rx * def.wz_limit / full, -def.wz_limit, def.wz_limit);
    }
    const float dt = ctx.dt > 0.0f ? ctx.dt : 0.02f;
    for (int k = 0; k < 3; ++k) {
        const float d = target[static_cast<std::size_t>(k)] - command_[static_cast<std::size_t>(k)];
        const float rate = std::fabs(target[static_cast<std::size_t>(k)]) >
                                   std::fabs(command_[static_cast<std::size_t>(k)])
                               ? def.cmd_accel
                               : def.cmd_decel;
        const float m = rate > 0.0f ? rate * dt : std::fabs(d);
        command_[static_cast<std::size_t>(k)] += std::clamp(d, -m, m);
    }
    return command_;
}

JointTargets ActionSkillManager::stepBackendLocked(const std::string& skill,
                                                   const SkillTickContext& ctx,
                                                   const SkillDef* def) {
    std::array<float, 3> cmd = ctx.command;
    if (def && !def->stick_map.empty()) cmd = commandForLocked(*def, ctx);
    if (braking_) cmd = {0.0f, 0.0f, 0.0f};  // A 工程 Brake：零指令，杆量不参与
    BackendStepInfo info;
    info.gravity = ctx.gravity;
    info.dt = ctx.dt > 0.0f ? ctx.dt : 0.02f;
    return backend_->stepEx(skill, ctx.sensors, cmd, info);
}

ChannelOutput ActionSkillManager::tick(const SkillTickContext& context,
                                       const SafetyVerdict& safety) {
    std::lock_guard<std::mutex> lock(mutex_);
    ChannelOutput out{};
    if (!backend_) return out;

    degraded_lock_ = (safety.level >= DegradationLevel::SoftDamp);
    if (degraded_lock_) pending_ = PendingRequest{};

    const float dt = context.dt > 0.0f ? context.dt : 0.02f;
    clock_ += dt;
    last_ctx_ = context;
    for (auto& kv : held_) kv.second += dt;
    {
        float wmax = 0.0f, lmax = 0.0f;
        for (int i = 0; i < kLegJointCount; ++i) {
            lmax = std::max(lmax, std::fabs(context.sensors.dq[static_cast<std::size_t>(i)]));
        }
        for (int i = kLegJointCount; i < kJointCount; ++i) {
            wmax = std::max(wmax, std::fabs(context.sensors.dq[static_cast<std::size_t>(i)]));
        }
        pushWindow(wheel_hist_, clock_, wmax);
        pushWindow(leg_hist_, clock_, lmax);
    }
    // 条件检测（1127 常量）
    const float gx = context.gravity[0], gy = context.gravity[1], gz = context.gravity[2];
    if (gx <= kSettledGravityX && std::fabs(gy) <= kSettledRoll) {
        if (settled_since_ < 0.0f) settled_since_ = clock_ - dt;
    } else {
        settled_since_ = -1.0f;
    }
    const bool settled = settled_since_ >= 0.0f && clock_ - settled_since_ >= kSettledDwellS - 1e-6f;
    landed_frames_ = gz <= kLandedGravityZ ? landed_frames_ + 1 : 0;
    landed_ = landed_frames_ >= kLandedFrames;
    const bool fallen = gz > kFallGravityZ;

    // 被零速门推迟的按键长按 ≥ 1 s：越过零速门重试（其余门仍要过）
    if (!deferred_key_.empty() && deferred_bypassable_) {
        const auto it = held_.find(deferred_key_);
        if (it != held_.end() && it->second >= kHoldBypassS) {
            const std::string r = requestSwitchLocked(deferred_target_, false, true);
            deferred_key_.clear();
            deferred_bypassable_ = false;
            (void)r;
        }
    }

    switch (phase_) {
        case SkillPhase::Idle: {
            // 待机：无技能输出。Idle 期间目标由集成层自行下发，上一技能的输出不能再
            // 作为入场混合的起点（机器人姿态可能早已不同）
            last_targets_valid_ = false;
            // 带准入门的 Idle 切换请求在此逐拍评估
            if (pending_.valid) tryAbsorbPendingLocked(&context);
            break;
        }
        case SkillPhase::Arming: {
            arming_elapsed_ += dt;
            if (last_targets_valid_) {
                // 技能间切换：起点 = 上一拍输出，本拍原样保持。不直出新技能首帧——
                // 否则高增益技能（站立保持 200/4）切入时有一拍目标突跳
                transition_from_ = last_targets_;
            } else {
                // 从 Idle 切入（A3：首帧立即出目标）：起点 = 实测姿态、零增益
                const JointTargets first = stepBackendLocked(current_, context, &skills_[current_]);
                transition_from_ = JointTargets{};
                for (std::size_t i = 0; i < kJointCount; ++i) {
                    transition_from_[i].q = context.sensors.q[i];
                }
                transition_to_ = first;
                last_targets_ = first;
                last_targets_valid_ = true;
            }
            transition_elapsed_ = 0.0f;
            phase_ = SkillPhase::Transition;
            out = muxFromTargets(last_targets_);
            break;
        }
        case SkillPhase::Transition: {
            const auto it = skills_.find(current_);
            const SkillDef& def = it->second;
            transition_elapsed_ += dt;
            const JointTargets live = stepBackendLocked(current_, context, &def);
            transition_to_ = live;

            // transition_time <= 0：状态机不混合（后端自带入场混合）
            const bool no_blend = def.transition_time <= 0.0f;
            const float t = no_blend ? 1.0f : def.transition_time;
            bool done = no_blend;
            if (!done && transition_elapsed_ >= def.transition_timeout) {
                done = true;
            } else if (!done && transition_elapsed_ >= t) {
                if (def.transition_done_when.empty()) {
                    done = true;
                } else {
                    done = landed_ && transition_elapsed_ >= def.transition_min_time;
                }
            }
            const float alpha =
                done ? 1.0f : std::clamp(transition_elapsed_ / t, 0.0f, 1.0f);

            JointTargets blended{};
            blendTargets(blended, transition_from_, transition_to_, alpha);
            out = muxFromTargets(blended);
            last_targets_ = blended;

            if (done && alpha >= 1.0f) {
                phase_ = SkillPhase::Active;
                active_elapsed_ = 0.0f;
                entered_active_at_ = clock_;
                // B4: 进入 Active 时触发回调
                if (on_skill_entered_active) on_skill_entered_active(current_);
                tryAbsorbPendingLocked(&context);
            }
            break;
        }
        case SkillPhase::Active: {
            const auto it = skills_.find(current_);
            auto& def = it->second;  // non-const（auto_chain_rules 有运行态）
            active_elapsed_ += dt;
            const JointTargets targets = stepBackendLocked(current_, context, &def);
            out = muxFromTargets(targets);
            last_targets_ = targets;
            last_targets_valid_ = true;

            // ---- 刹车出口：进入刹车至少满 brake_dwell_s，且轮速最近 brake_dwell_s 内一直低于门限，
            // 再切到目标（Y → 趴下，否则回站）。A 工程 Brake 的 300 ms 从进入刹车起算，
            // 轮子本来就慢时也不会一进刹车就切走 ----
            if (braking_) {
                const std::string target = brake_goal_.empty() ? brake_next_ : brake_goal_;
                if (clock_ - brake_since_ >= brake_dwell_s_ - 1e-6f &&
                    windowWithin(wheel_hist_, clock_, brake_dwell_s_, brake_wheel_dq_)) {
                    requestSwitchLocked(target, brake_forced_, false);
                }
                break;
            }

            // ---- B1: 自动链（条件切换）----
            if (evaluateAutoChainLocked(def, context, dt, settled, fallen)) break;
            if (phase_ != SkillPhase::Active) break;

            // ---- 结束条件 / 计时上限 ----
            const float active_for = clock_ - entered_active_at_;
            const bool cap = def.max_duration > 0.0f && active_for >= def.max_duration;
            bool should_retire = false;
            if (def.type == SkillType::Transition) {
                // B2: 后端报告完成（磁带 / 脚本走完）或计时上限 → 下一个，不走退站。
                // 按时间截断磁带会让机器人提前跳到末姿态，所以以后端完成信号为准
                if (cap || backend_->finished(current_)) {
                    completeToNextLocked(def, cap ? "cap" : "finished");
                    break;
                }
            } else if (def.type == SkillType::Triggered) {
                should_retire = context.user_stop || landed_ || cap;
            } else if (cap) {
                // 常驻型计时上限（起身 10 s、踏步 180 s、站定 300 s……）
                completeToNextLocked(def, "cap");
                break;
            }

            if (should_retire) {
                phase_ = SkillPhase::Retiring;
                retiring_elapsed_ = 0.0f;
            }
            break;
        }
        case SkillPhase::Retiring: {
            const auto it = skills_.find(current_);
            const SkillDef& def = it->second;
            retiring_elapsed_ += dt;
            const JointTargets from = stepBackendLocked(current_, context, &def);
            out = muxFromTargets(from);
            last_targets_ = from;

            const float rt = def.retire_time >= 0.0f
                                 ? def.retire_time
                                 : (def.transition_time > 0.0f ? def.transition_time : 0.2f);
            if (retiring_elapsed_ >= rt) {
                // 排队技能带准入门：退站结束前逐拍评估，未满足则保持退站输出继续等，
                // 5s 过期撤销
                if (pending_.valid && !pending_.forced) {
                    if (std::chrono::steady_clock::now() - pending_.queued_at > pending_ttl_) {
                        pending_ = PendingRequest{};
                    } else if (!gateCheckLocked(pending_.name, false).empty()) {
                        break;
                    }
                }
                const std::string next =
                    pending_.valid ? pending_.name
                                   : (def.type != SkillType::Persistent
                                           ? def.next_on_complete
                                           : fallback_skill_);
                const bool forced = pending_.valid ? pending_.forced : false;
                pending_ = PendingRequest{};
                if (!current_.empty() && on_skill_leaving_active) on_skill_leaving_active(current_);
                const std::string from_name = current_;
                phase_ = SkillPhase::Idle;
                current_.clear();
                if (!next.empty() && next != kIdle && skills_.count(next)) {
                    beginSwitchLocked(next, forced, "retire");
                } else {
                    logTransitionLocked(from_name, kIdle, "retire");
                }
            }
            break;
        }
    }
    return out;
}

SkillPhase ActionSkillManager::phase() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return phase_;
}

std::string ActionSkillManager::currentSkill() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_;
}

std::string ActionSkillManager::pendingSwitch() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return pending_.valid ? pending_.name : std::string();
}

ChannelOutput ActionSkillManager::muxFromTargets(const JointTargets& targets) const {
    ChannelOutput out{};
    for (std::size_t i = 0; i < kJointCount; ++i) {
        out.q_des[i] = targets[i].q;
        out.dq_des[i] = targets[i].dq;
        out.tau_ff[i] = targets[i].tau;
        out.kp[i] = targets[i].kp;
        out.kd[i] = targets[i].kd;
        out.mask.set(i);
    }
    return out;
}

void ActionSkillManager::blendTargets(JointTargets& out, const JointTargets& from,
                                      const JointTargets& to, float alpha) {
    const float a = std::clamp(alpha, 0.0f, 1.0f);
    for (std::size_t i = 0; i < kJointCount; ++i) {
        out[i].q = from[i].q + a * (to[i].q - from[i].q);
        out[i].dq = from[i].dq + a * (to[i].dq - from[i].dq);
        out[i].kp = from[i].kp + a * (to[i].kp - from[i].kp);
        out[i].kd = from[i].kd + a * (to[i].kd - from[i].kd);
        out[i].tau = from[i].tau + a * (to[i].tau - from[i].tau);
    }
}

}  // namespace as2w


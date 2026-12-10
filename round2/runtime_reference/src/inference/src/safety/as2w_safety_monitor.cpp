// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// SafetyMonitor 实现：看门狗线程 20ms 纯决策 + 双缓冲裁决 + 单向降级链。
// 降级链动作经 SafetyHooks 下发（A2）；STOP 裁决仅置 send=false 与调用
// on_stop（停发动作由执行层完成，A7）。

#include "safety/as2w_safety_monitor.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace as2w {

using as2w_interface::kJointCount;
using as2w_interface::kLegJointCount;

SafetyMonitor::SafetyMonitor(SafetyConfig config) : config_(config) {}

SafetyMonitor::~SafetyMonitor() { stop(); }

void SafetyMonitor::onLowState(const as2w_interface::LowStateSnapshot::Sample& sample) {
    // 姿态解算：投影重力 = R^T * [0,0,-1]（与 A 工程/rise63 姿态守卫同式）；
    // 四元数 wxyz（body-to-world）
    const auto& q = sample.frame.imu_state.quaternion;
    const float w = q[0], x = q[1], y = q[2], z = q[3];
    const float gravity_x = -2.0f * (x * z - w * y);
    const float gravity_y = -2.0f * (y * z + w * x);
    const float gravity_z = 2.0f * (x * x + y * y) - 1.0f;
    const float upright = 1.0f - 2.0f * (x * x + y * y);

    std::lock_guard<std::mutex> lock(state_mutex_);
    last_lowstate_ = std::chrono::steady_clock::now();
    lowstate_seen_ = true;
    gravity_x_ = gravity_x;
    gravity_y_ = gravity_y;
    gravity_z_ = gravity_z;
    upright_ = upright;
    if (!guard_armed_) {
        guard_armed_ = true;
        guard_armed_at_ = last_lowstate_;
    }
}

SafetyVerdict SafetyMonitor::consumeVerdict() {
    // 主循环喂狗点（A4 停喂检测基准）
    {
        std::lock_guard<std::mutex> lock(state_mutex_);
        last_consume_ = std::chrono::steady_clock::now();
    }
    std::lock_guard<std::mutex> lock(verdict_mutex_);
    return verdict_;
}

SafetyVerdict SafetyMonitor::latestVerdict() const {
    std::lock_guard<std::mutex> lock(verdict_mutex_);
    return verdict_;
}

SafetyVerdict SafetyMonitor::validateAction(
    const as2w_interface::JointTargets& targets,
    const as2w_interface::JointSensors& sensors) {
    // 计数器统一在 state_mutex_ 下修改（requestReset / setActiveProfile 同锁）。
    // 钩子一律在释放 state_mutex_ 之后触发：on_fallback_stand 会进技能管理器的锁，
    // 而管理器在自身锁内经 on_skill_armed 调 setActiveProfile 取 state_mutex_，
    // 在持锁状态下发钩子会与之形成相反的加锁顺序。
    bool frame_reject = false;
    bool nan_escalate = false;
    bool warn_escalate = false;
    bool warn_log = false;
    bool hard_escalate = false;
    int warn_streak = 0;
    int hard_streak = 0;
    {
        std::lock_guard<std::mutex> state_lock(state_mutex_);

        // ---- NaN/Inf 检测（Prompt 2：帧级拒绝 + 坏帧计数） ----
        for (std::size_t i = 0; i < kJointCount; ++i) {
            const auto& t = targets[i];
            if (!std::isfinite(t.q) || !std::isfinite(t.dq) || !std::isfinite(t.kp) ||
                !std::isfinite(t.kd) || !std::isfinite(t.tau)) {
                frame_reject = true;  // 本帧直接拒绝下发
                ++bad_frame_streak_;
                nan_escalate = bad_frame_streak_ >= config_.bad_frame_threshold;
                break;
            }
        }

        if (!frame_reject) {
            // ---- A5 限幅带（A 工程 FieldGuard 同式：连续帧计数） ----
            const auto& lim = config_.limits;
            int warn_hits = 0, hard_hits = 0;
            for (std::size_t i = 0; i < kJointCount; ++i) {
                const bool is_leg = i < kLegJointCount;
                const auto& t = targets[i];
                // 实测 dq/tau 越带（近似：用实测值对带检查）
                const float dq = std::fabs(sensors.dq[i]);
                const float tau = std::fabs(sensors.tau[i]);
                if (is_leg) {
                    if (dq > lim.leg_dq_warn) ++warn_hits;
                    if (dq > lim.leg_dq_hard || tau > lim.leg_tau_hard) ++hard_hits;
                } else {
                    if (dq > lim.wheel_dq_warn) ++warn_hits;
                    if (dq > lim.wheel_dq_hard || tau > lim.wheel_tau_hard) ++hard_hits;
                }
                // PD 力矩近似 |kp*(q_t-q) + kd*(dq_t-dq)|（A 工程同式；站立档不查）
                if (lim.check_pd) {
                    const float pd = std::fabs(t.kp * (t.q - sensors.q[i]) +
                                               t.kd * (t.dq - sensors.dq[i]));
                    if (is_leg) {
                        if (pd > lim.leg_pd_warn) ++warn_hits;
                        if (pd > lim.leg_pd_hard) ++hard_hits;
                    } else {
                        if (pd > lim.wheel_pd_warn) ++warn_hits;
                        if (pd > lim.wheel_pd_hard) ++hard_hits;
                    }
                }
                // 目标单帧跳变（相对上一帧目标；切档后首帧基准未建立，不查）
                if (step_baseline_valid_) {
                    const float step = std::fabs(t.q - last_targets_q_[i]);
                    if (is_leg) {
                        if (step > lim.leg_step_warn) ++warn_hits;
                        if (step > lim.leg_step_hard) ++hard_hits;
                    } else {
                        if (step > lim.wheel_step_warn) ++warn_hits;
                        if (step > lim.wheel_step_hard) ++hard_hits;
                    }
                }
            }
            for (std::size_t i = 0; i < kJointCount; ++i) last_targets_q_[i] = targets[i].q;
            step_baseline_valid_ = true;

            if (hard_hits > 0) {
                warn_streak_ = 0;
                ++hard_streak_;
                hard_escalate = hard_streak_ >= lim.hard_frames;
            } else if (warn_hits > 0) {
                hard_streak_ = 0;
                ++warn_streak_;
                if (warn_streak_ >= lim.warn_frames) {
                    if (lim.warn_to_soft_damp) {
                        hard_escalate = true;
                    } else if (!lim.warn_log_only) {
                        warn_escalate = true;
                    } else {
                        // A 工程："warn 只记日志，hard 才急停"
                        warn_log = true;
                    }
                }
            } else {
                warn_streak_ = 0;
                hard_streak_ = 0;
            }
            warn_streak = warn_streak_;
            hard_streak = hard_streak_;

            // 坏帧清零（本帧有效）
            bad_frame_streak_ = 0;
        }
    }

    if (nan_escalate) {
        escalate(DegradationLevel::SoftDamp, "动作含 NaN/Inf 连续超标");
        dispatch(DegradationLevel::SoftDamp);
    } else if (hard_escalate) {
        escalate(DegradationLevel::SoftDamp, "限幅带 hard 连续 " +
                                                 std::to_string(hard_streak) + " 帧");
        dispatch(DegradationLevel::SoftDamp);
    } else if (warn_escalate) {
        escalate(DegradationLevel::FallbackStand, "限幅带 warn 连续 " +
                                                      std::to_string(warn_streak) + " 帧");
        dispatch(DegradationLevel::FallbackStand);
    } else if (warn_log) {
        recordLog(DegradationLevel::Normal, "限幅带 warn 连续 " + std::to_string(warn_streak) +
                                                " 帧（只记日志）");
    }

    std::lock_guard<std::mutex> vlock(verdict_mutex_);
    SafetyVerdict out = verdict_;
    if (frame_reject) {
        // 帧级拒绝：返回当前裁决但强制 send=false（主循环丢弃本帧）
        out.send = false;
        out.reason = "NaN/Inf in action frame";
    }
    return out;
}

void SafetyMonitor::setActiveProfile(const FieldSafetyProfile& profile) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    config_.limits = profile;
    // 切档时清连续帧计数与跳变基准：前一技能的目标不是新技能首帧的跳变基准
    warn_streak_ = 0;
    hard_streak_ = 0;
    step_baseline_valid_ = false;
}

FieldSafetyProfile SafetyMonitor::activeProfile() const {
    std::lock_guard<std::mutex> lock(state_mutex_);
    return config_.limits;
}

void SafetyMonitor::setAttitudeGuard(bool enabled, float delay_s, float gravity_x,
                                     float gravity_y) {
    AttitudeGuardConfig cfg;
    cfg.enabled = enabled;
    cfg.exemption_s = delay_s;
    cfg.reared_gravity_x = gravity_x;
    cfg.max_roll_gravity_y = gravity_y;
    setAttitudeGuard(cfg);
}

void SafetyMonitor::setAttitudeGuard(const AttitudeGuardConfig& cfg) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    config_.attitude_guard_enabled = cfg.enabled;
    config_.posture_guard_delay_s = cfg.exemption_s;
    config_.reared_gravity_x = cfg.reared_gravity_x;
    config_.max_roll_gravity_y = cfg.max_roll_gravity_y;
    config_.upright_guard_enabled = cfg.upright;
    config_.lost_gravity_z = cfg.lost_gravity_z;
    config_.posture_violation_dwell_s = cfg.violation_dwell_s;
    // 豁免窗从切入时刻重新起算（下一个 LowState 重新置位 guard_armed_at_）
    guard_armed_ = false;
    violation_since_ = std::chrono::steady_clock::time_point{};
}

void SafetyMonitor::start() {
    if (running_.exchange(true)) return;
    watchdog_started_at_ = std::chrono::steady_clock::now();
    watchdog_ = std::thread(&SafetyMonitor::watchdogLoop, this);
}

void SafetyMonitor::stop() {
    if (running_.exchange(false)) watchdog_.join();
}

void SafetyMonitor::requestFallbackStand(const std::string& reason) {
    escalate(DegradationLevel::FallbackStand, reason);
    dispatch(DegradationLevel::FallbackStand);
}

void SafetyMonitor::requestSoftDamp(const std::string& reason) {
    escalate(DegradationLevel::SoftDamp, reason);
    dispatch(DegradationLevel::SoftDamp);
}

void SafetyMonitor::requestStop(const std::string& reason) {
    escalate(DegradationLevel::Stop, reason);
    dispatch(DegradationLevel::Stop);
}

void SafetyMonitor::requestReset() {
    // 人工恢复（唯一出口）：清计数、回 Normal。两把锁分开取，避免嵌套锁序。
    {
        std::lock_guard<std::mutex> vlock(verdict_mutex_);
        verdict_ = SafetyVerdict{};
    }
    {
        std::lock_guard<std::mutex> slock(state_mutex_);
        warn_streak_ = 0;
        hard_streak_ = 0;
        bad_frame_streak_ = 0;
        guard_armed_ = false;
        violation_since_ = std::chrono::steady_clock::time_point{};
    }
    recordLog(DegradationLevel::Normal, "人工恢复复位");
}

std::vector<SafetyLogEntry> SafetyMonitor::dumpLog(std::size_t count) const {
    std::lock_guard<std::mutex> lock(log_mutex_);
    std::vector<SafetyLogEntry> out;
    const std::size_t n = std::min(count, log_count_);
    out.reserve(n);
    // 从最新往回取
    for (std::size_t k = 0; k < n; ++k) {
        const std::size_t idx =
            (log_head_ + 1000 - 1 - k) % 1000;
        out.push_back(log_[idx]);
    }
    return out;
}

void SafetyMonitor::setAttitudeForTest(float gravity_x, float gravity_y, float gravity_z) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    gravity_x_ = gravity_x;
    gravity_y_ = gravity_y;
    gravity_z_ = gravity_z;
    if (!guard_armed_) {
        guard_armed_ = true;
        guard_armed_at_ = std::chrono::steady_clock::now();
    }
}

void SafetyMonitor::watchdogLoop() {
    auto next = std::chrono::steady_clock::now();
    while (running_.load()) {
        next += config_.tick_period;
        std::this_thread::sleep_until(next);
        const auto now = std::chrono::steady_clock::now();

        // 1) lowstate 看门狗（Prompt 2：50ms 可配）
        bool lowstate_stale = false;
        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            lowstate_stale = !lowstate_seen_ ||
                             (now - last_lowstate_) > config_.lowstate_timeout;
        }
        if (lowstate_stale) {
            // 断流 → 直接软阻尼（越过技能管理器；A2 执行通路）
            escalate(DegradationLevel::SoftDamp, "LowState 断流/过期");
            dispatch(DegradationLevel::SoftDamp);
            continue;
        }

        // 2) 主循环停喂检测（A4：卡死保护——本模块关键验收路径）
        bool stalled = false;
        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            // 启动宽限期内不检测（主循环尚未开始消费属正常启动序）
            const bool in_grace =
                (now - watchdog_started_at_) < config_.startup_grace;
            stalled = !in_grace &&
                      (now - last_consume_) > config_.mainloop_stall;
        }
        if (stalled) {
            // 钩子在锁外触发（见 validateAction 的锁序说明）
            escalate(DegradationLevel::SoftDamp, "主循环停喂（疑似卡死）");
            dispatch(DegradationLevel::SoftDamp);
            continue;
        }

        // 3) 姿态保护（rise63 合同常量；豁免 delay 内的起身过程；违规须持续够久才动作）
        if (attitudeViolationSustained(now)) {
            escalate(DegradationLevel::FallbackStand, "姿态超限（投影重力越界）");
            dispatch(DegradationLevel::FallbackStand);
            continue;
        }

        // 4) 翻倒检测（A 工程 check_safety，所有状态生效，无豁免）
        bool flipped = false;
        {
            std::lock_guard<std::mutex> lock(state_mutex_);
            flipped = upright_ < config_.flip_upright_min;
        }
        if (flipped) {
            escalate(DegradationLevel::SoftDamp, "翻倒（直立度超限）");
            dispatch(DegradationLevel::SoftDamp);
        }
    }
}

// 姿态守卫的完整判定（持 state_mutex_）：豁免 posture_guard_delay_s 之后，判据为
//   后仰（rise63 / 滑行 / 冻结）：重力 x 须不高于 reared_gravity_x，|重力 y| 不超过 max_roll_gravity_y
//   直立丢失（A 工程 LandHold）：重力 z 不高于 lost_gravity_z，|重力 y| 不超过 max_roll_gravity_y
// 违规须连续保持 posture_violation_dwell_s 才返回 true（返回 true 后重新计时）
bool SafetyMonitor::attitudeViolationSustained(std::chrono::steady_clock::time_point now) {
    std::lock_guard<std::mutex> lock(state_mutex_);
    bool violated = config_.attitude_guard_enabled && guard_armed_ &&
                    std::chrono::duration<double>(now - guard_armed_at_).count() >=
                        config_.posture_guard_delay_s;
    if (violated) {
        violated = config_.upright_guard_enabled
                       ? (gravity_z_ > config_.lost_gravity_z ||
                          std::fabs(gravity_y_) > config_.max_roll_gravity_y)
                       : (gravity_x_ > config_.reared_gravity_x ||
                          std::fabs(gravity_y_) > config_.max_roll_gravity_y);
    }
    if (!violated) {
        violation_since_ = std::chrono::steady_clock::time_point{};
        return false;
    }
    if (violation_since_ == std::chrono::steady_clock::time_point{}) violation_since_ = now;
    const double held = std::chrono::duration<double>(now - violation_since_).count();
    if (held + 1e-9 < config_.posture_violation_dwell_s) return false;
    violation_since_ = std::chrono::steady_clock::time_point{};
    return true;
}

void SafetyMonitor::escalate(DegradationLevel target, const std::string& reason) {
    // 单向链：只能由软到硬推进（Normal < FallbackStand < SoftDamp < Stop）
    std::lock_guard<std::mutex> vlock(verdict_mutex_);
    if (static_cast<int>(target) <= static_cast<int>(verdict_.level)) return;
    verdict_.level = target;
    verdict_.reason = reason;
    // SoftDamp 及以上：主循环应停止下发目标（执行层由紧急通道接管）
    if (target >= DegradationLevel::SoftDamp) verdict_.send = false;
    recordLog(target, reason);
}

void SafetyMonitor::dispatch(DegradationLevel level) {
    // A2：钩子直达执行层/技能管理器（看门狗线程上下文）
    if (level >= DegradationLevel::SoftDamp && hooks_.on_soft_damp)
        hooks_.on_soft_damp(config_.soft_damp_kd);
    if (level >= DegradationLevel::FallbackStand && hooks_.on_fallback_stand)
        hooks_.on_fallback_stand();
    if (level >= DegradationLevel::Stop && hooks_.on_stop) hooks_.on_stop();
}

void SafetyMonitor::recordLog(DegradationLevel level, const std::string& reason) {
    // 环形缓冲写（调用方已持 verdict_mutex_ 或 state_mutex_，log 独立锁）
    std::lock_guard<std::mutex> lock(log_mutex_);
    log_[log_head_] = SafetyLogEntry{std::chrono::steady_clock::now(), level, reason};
    log_head_ = (log_head_ + 1) % 1000;
    if (log_count_ < 1000) ++log_count_;
}

}  // namespace as2w

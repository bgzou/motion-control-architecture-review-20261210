// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// as2w SafetyMonitor：独立安全监视模块（Prompt 2 + 融合方案 A2/A4/A5/A7 修订）。
//
// 设计原则（融合方案 §5.15.4）：
//  - 逻辑与执行分离：决策逻辑为纯函数性质的方法，由独立看门狗线程周期执行
//    （默认 20ms），主循环只消费裁决快照；
//  - A2（关键验收）：主循环卡死时守护仍在运行——看门狗线程经 SafetyHooks
//    直达执行层（emergencyPassive/emergencyStop），不经过主循环；
//  - A4：主循环停喂阈值 = max(3×主循环周期, 60ms) 起步（与 20ms 推理周期
//    自洽，避免 30ms=1.5 周期的误报）；
//  - A5：限幅带取 A 工程 FieldSafetyProfile 实测带（t15 默认值，rise63 由
//    skill.yaml 覆盖为放宽带），不新造 joint_lower/upper；
//  - A7：降级链 NORMAL→FALLBACK_STAND→SOFT_DAMP→STOP 单向推进，人工恢复；
//    STOP = 停止发布（停发由执行层完成，本模块只下达裁决）；
//  - SOFT_DAMP 帧语义（q 跟踪实测位置）由执行层 buildPassive 保证。
//
// 与既有 close_chain_safety_guard 并存、互不依赖（AGENTS.md 结构性新增纪律）。

#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "as2w_interface/frame_codec.hpp"
#include "as2w_interface/hg_types.hpp"
#include "as2w_interface/snapshot.hpp"

namespace as2w {

// ---- 限幅带（A5：A 工程 FieldSafetyProfile 默认带，t15 档；warn 连续 N 帧软降级，
// hard 连续 M 帧硬降级）----
struct FieldSafetyProfile {
    float leg_dq_warn = 5.0f, leg_dq_hard = 8.0f;
    float wheel_dq_warn = 8.0f, wheel_dq_hard = 12.0f;
    float leg_tau_warn = 35.0f, leg_tau_hard = 50.0f;
    float wheel_tau_warn = 8.0f, wheel_tau_hard = 12.0f;
    // PD 力矩近似 |kp*(q_target-q_measured) + kd*(dq_target-dq_measured)|（A 工程 FieldGuard 同式）
    float leg_pd_warn = 35.0f, leg_pd_hard = 50.0f;
    float wheel_pd_warn = 8.0f, wheel_pd_hard = 15.0f;
    float leg_step_warn = 0.20f, leg_step_hard = 0.35f;
    float wheel_step_warn = 15.0f, wheel_step_hard = 30.0f;
    int warn_frames = 5, hard_frames = 3;
    // PD 力矩带是否检查。A 工程的动态包络只对策略状态启用，起身磁带与站立保持（FixStand/FixSquat）明确排除在外（"Policy-only dynamic envelope. Known FixStand/FixSquat trajectories keep their separately validated timing"）；腿增益 200 下 PD 带无意义，站立档置 false，其余保持 true。
    bool check_pd = true;
    // warn 连续超限直接软阻尼（等同 A 工程 X 键紧急被动），不先走 FallbackStand。
    // 起身 / 保持途中强制切 stand 会以 200 增益跳到工厂站姿，比故障本身更危险。
    bool warn_to_soft_damp = false;
    // warn 连续超限只记日志、不改变状态（A 工程："warn 只记日志，hard 才急停"）。
    // 两者都为 false 时沿用原降级链：warn 连续 → FallbackStand。
    bool warn_log_only = true;
};

// 降级链（单向：只能由软到硬推进；恢复需人工 requestReset）
enum class DegradationLevel { Normal = 0, FallbackStand = 1, SoftDamp = 2, Stop = 3 };

// 裁决快照（主循环每周期无长锁读取）
struct SafetyVerdict {
    DegradationLevel level = DegradationLevel::Normal;
    bool send = true;  // false = 主循环应停止下发目标（STOP/停发裁决）
    std::string reason;
};

// 事件日志条目（环形缓冲 1000 条）
struct SafetyLogEntry {
    std::chrono::steady_clock::time_point stamp{};
    DegradationLevel level = DegradationLevel::Normal;
    std::string reason;
};

// 钩子（A2：执行通路倒置注入——接线在集成层完成，测试可注入桩）
struct SafetyHooks {
    // 强制迁移权：要求技能管理器切 stand（FallbackStand 级）
    std::function<void()> on_fallback_stand;
    // 软阻尼：要求执行层紧急阻尼（kd 参数，q 跟踪实测由执行层保证）
    std::function<void(float kd)> on_soft_damp;
    // 停止发布（A7：停发语义）
    std::function<void()> on_stop;
};

struct SafetyConfig {
    std::chrono::milliseconds lowstate_timeout{50};  // Prompt 2：50ms 可配
    std::chrono::milliseconds tick_period{20};       // 看门狗线程周期
    // A4：主循环停喂阈值 = max(3×主循环周期, 60ms)；默认 60ms（20ms 推理周期）
    std::chrono::milliseconds mainloop_stall{60};
    // 启动宽限（看门狗启动后该时间内不检测停喂——主循环尚未消费属正常启动序）
    std::chrono::milliseconds startup_grace{500};
    int bad_frame_threshold = 3;  // 坏帧连续 ≥3 → force_fallback
    // 姿态保护（默认 = rise63 交付合同常量：投影重力 X/Y 阈值；豁免前 1.2s）
    // ⚠️ 该守卫为 rise63 专属技能合同（站立机器人 gravity_x=0 会合法越界），
    // 由技能管理器在切入对应技能时 setAttitudeGuardEnabled(true) 按需开启
    bool attitude_guard_enabled = false;
    float posture_guard_delay_s = 1.2f;
    float reared_gravity_x = -0.50f;
    float max_roll_gravity_y = 0.60f;
    // 直立丢失守卫（A 工程 LandHold：FallGravityZMax .5 / FallRollAbs .6，持续 0.5 s 后急停）：
    // 重力 z 高于 lost_gravity_z 或滚转超过 max_roll_gravity_y 即违规，替代上面的后仰判据
    bool upright_guard_enabled = false;
    float lost_gravity_z = 0.50f;
    // 违规须持续多久才动作（A 工程滑行 / 冻结 0.3 s、四轮站定 0.5 s；0 = 一拍越界即动作）
    float posture_violation_dwell_s = 0.0f;
    float soft_damp_kd = 3.0f;  // SOFT_DAMP 阻尼值（A 工程默认档）
    // 翻倒检测（A 工程 check_safety：直立度 1-2(qx²+qy²) < -0.2 → 急停，所有状态生效）
    float flip_upright_min = -0.2f;
    FieldSafetyProfile limits;  // A5 限幅带
};

// 技能切入时整组切换的姿态守卫参数
struct AttitudeGuardConfig {
    bool enabled = false;
    float exemption_s = 0.0f;         // 切入后多少秒内不判（起身过程姿态大幅变化）
    float reared_gravity_x = -0.50f;  // 后仰判据：重力 x 须不高于此值
    float max_roll_gravity_y = 0.60f; // 滚转：|重力 y| 不得超过
    bool upright = false;             // true = 直立丢失判据（重力 z / 滚转），reared_gravity_x 不参与
    float lost_gravity_z = 0.50f;     // 直立丢失：重力 z 不得超过
    float violation_dwell_s = 0.0f;   // 违规须持续的时长；0 = 一拍越界即动作
};

class SafetyMonitor {
public:
    explicit SafetyMonitor(SafetyConfig config = {});
    ~SafetyMonitor();

    SafetyMonitor(const SafetyMonitor&) = delete;
    SafetyMonitor& operator=(const SafetyMonitor&) = delete;

    // 注入钩子（A2 执行通路 + 强制迁移权）
    void setHooks(SafetyHooks hooks) { hooks_ = std::move(hooks); }

    // ---- 数据供给（DDS 订阅回调 / 主循环调用） ----
    // onLowState：刷新接收时间戳并更新姿态缓存（来自执行层快照）
    void onLowState(const as2w_interface::LowStateSnapshot::Sample& sample);
    // consumeVerdict：主循环每周期调用（A4 停喂检测的喂狗点）
    SafetyVerdict consumeVerdict();

    // ---- 动作裁决（主循环下发前调用；纯函数性质） ----
    // NaN/Inf 检测 + A5 限幅带计数；返回裁决（send=false 表示拒绝本帧下发）。
    // sensors 为当前实测（用于 PD 力矩近似与目标跳变基准）。
    SafetyVerdict validateAction(const as2w_interface::JointTargets& targets,
                                 const as2w_interface::JointSensors& sensors);

    // ---- 看门狗线程 ----
    void start();
    void stop();
    // 手动触发（遥控通道 ESTOP / ESTOP_HARD 对接点）
    void requestFallbackStand(const std::string& reason);
    void requestSoftDamp(const std::string& reason);
    void requestStop(const std::string& reason);
    // 人工恢复（单向链的唯二出口之一；需操作员显式调用）
    void requestReset();

    // 裁决快照（读侧；不喂狗）
    SafetyVerdict latestVerdict() const;

    // 日志导出（GET_LOG 对接点）：最近 count 条
    std::vector<SafetyLogEntry> dumpLog(std::size_t count = 100) const;

    // 测试辅助：直接注入姿态（绕过 onLowState）
    void setAttitudeForTest(float gravity_x, float gravity_y, float gravity_z = -1.0f);
    // 技能按需启停姿态守卫（rise63 类技能切入时开启，切出时关闭）
    void setAttitudeGuardEnabled(bool enabled) {
        std::lock_guard<std::mutex> lock(state_mutex_);
        config_.attitude_guard_enabled = enabled;
    }
    // 技能切入时整组切换姿态守卫（开关 + 豁免时长 + 投影重力门限），豁免窗从切入
    // 时刻重新起算。四参数版本等同于后仰判据、违规不驻留
    void setAttitudeGuard(bool enabled, float delay_s, float gravity_x, float gravity_y);
    void setAttitudeGuard(const AttitudeGuardConfig& cfg);
    // ---- B4: 运行时切换限幅带（per-state 安全档）----
    void setActiveProfile(const FieldSafetyProfile& profile);
    // 当前生效的安全档（状态打印 / 测试）
    FieldSafetyProfile activeProfile() const;

private:
    void watchdogLoop();
    void escalate(DegradationLevel target, const std::string& reason);
    void recordLog(DegradationLevel level, const std::string& reason);
    bool attitudeViolationSustained(std::chrono::steady_clock::time_point now);
    void dispatch(DegradationLevel level);

    SafetyConfig config_;
    SafetyHooks hooks_;

    // 供给状态（喂狗点们）
    mutable std::mutex state_mutex_;
    std::chrono::steady_clock::time_point last_lowstate_{};
    std::chrono::steady_clock::time_point last_consume_{};
    std::chrono::steady_clock::time_point watchdog_started_at_{};  // 启动宽限基准
    bool lowstate_seen_ = false;
    float gravity_x_ = 0.0f, gravity_y_ = 0.0f;  // 投影重力（姿态守卫输入）
    float gravity_z_ = -1.0f;                     // 投影重力 z（直立丢失守卫输入）
    float upright_ = 1.0f;                        // 直立度 1-2(qx²+qy²)（翻倒检测输入）
    std::chrono::steady_clock::time_point guard_armed_at_{};
    bool guard_armed_ = false;
    std::chrono::steady_clock::time_point violation_since_{};  // 本轮姿态违规的起始（空 = 未违规）
    int bad_frame_streak_ = 0;

    // 限幅带计数（A5：连续帧计数；validateAction 与 requestReset / setActiveProfile 同锁访问）
    int warn_streak_ = 0;
    int hard_streak_ = 0;
    std::array<float, as2w_interface::kJointCount> last_targets_q_{};
    bool step_baseline_valid_ = false;  // 切档后首帧不查跳变（基准尚未建立）

    // 裁决双缓冲
    mutable std::mutex verdict_mutex_;
    SafetyVerdict verdict_;

    // 看门狗线程
    std::thread watchdog_;
    std::atomic<bool> running_{false};

    // 环形日志（1000 条）
    mutable std::mutex log_mutex_;
    std::array<SafetyLogEntry, 1000> log_{};
    std::size_t log_head_ = 0;  // 下一个写入位置
    std::size_t log_count_ = 0;
};

}  // namespace as2w

// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// 过渡后端：非 ONNX 技能的控制逻辑（中间状态执行器）。
// 实现 SkillPolicyBackend 接口，但内部不做推理——执行增益混合/姿态保持/磁带回放。
//
// 1127 实测合同：
//   ReturnStand：腿增益从策略输出混合到 factory 站立档（200/4），轮 dq 斜降 0，2.5s
//   LandHold：当前姿态保持（全部轮 kp=0/kd=0.5，腿位置锁定），1s
//   FixStand：磁带播放（131 帧 CSV），播放完自动进入下一技能

#pragma once

#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

#include "action_skill_manager.hpp"
#include "as2w_interface/frame_codec.hpp"
#include "core/tape_player.hpp"

namespace as2w {

using as2w_interface::JointTargets;
using as2w_interface::kJointCount;
using as2w_interface::kLegJointCount;

// ---- 增益混合后端（ReturnStand）----
// 从策略增益混合到目标增益（如 55/2 → 200/4），轮速斜降
class BlendBackend : public SkillPolicyBackend {
public:
    struct Config {
        float duration = 2.5f;              // 混合时长
        float dt = 0.02f;                   // 控制周期
        float from_kp = 55.0f, from_kd = 2.0f;   // 起始腿增益（策略输出档）
        float to_kp = 200.0f, to_kd = 4.0f;       // 目标腿增益（factory 站立档）
        float wheel_to_kd = 0.5f;                 // 目标轮阻尼
        std::array<float, 16> stand_pose{};        // 目标站姿（by-type 序）
        std::string next_skill = "stand";          // 完成后进入的技能
    };

    explicit BlendBackend(Config cfg) : cfg_(std::move(cfg)) {}

    void reset(const std::string& skill) override {
        elapsed_ = 0;
    }

    JointTargets step(const std::string& skill,
                      const as2w_interface::JointSensors& sensors,
                      const std::array<float, 3>& command) override {
        (void)skill;
        (void)command;
        elapsed_ += cfg_.dt;
        const float t = std::min(elapsed_ / cfg_.duration, 1.0f);
        // smoothstep 混合
        const float alpha = t * t * (3.0f - 2.0f * t);

        JointTargets out{};
        for (int i = 0; i < kLegJointCount; ++i) {
            // 位置目标：从当前实测混合到站姿
            out[i].q = sensors.q[i] + alpha * (cfg_.stand_pose[i] - sensors.q[i]);
            out[i].dq = 0;
            out[i].kp = cfg_.from_kp + alpha * (cfg_.to_kp - cfg_.from_kp);
            out[i].kd = cfg_.from_kd + alpha * (cfg_.to_kd - cfg_.from_kd);
        }
        for (int i = kLegJointCount; i < kJointCount; ++i) {
            out[i].q = 0;
            out[i].dq = 0;  // 轮速斜降
            out[i].kp = 0;
            out[i].kd = cfg_.wheel_to_kd;
        }
        return out;
    }

    bool done() const { return elapsed_ >= cfg_.duration; }
    const std::string& next_skill() const { return cfg_.next_skill; }

private:
    Config cfg_;
    float elapsed_ = 0;
};

// ---- 姿态保持后端（LandHold）----
// 当前姿态锁定：腿位置保持，轮速度归零
class HoldBackend : public SkillPolicyBackend {
public:
    struct Config {
        float duration = 1.0f;
        float dt = 0.02f;
        float hold_kp = 200.0f, hold_kd = 4.0f;  // 保持增益
        float wheel_kd = 0.5f;
        std::string next_skill = "return_stand";
    };

    explicit HoldBackend(Config cfg) : cfg_(std::move(cfg)) {}

    void reset(const std::string& skill) override {
        elapsed_ = 0;
        primed_ = false;
    }

    JointTargets step(const std::string& skill,
                      const as2w_interface::JointSensors& sensors,
                      const std::array<float, 3>& command) override {
        (void)skill;
        (void)command;
        if (!primed_) {
            // 第一帧锁定当前姿态
            for (int i = 0; i < kJointCount; ++i) hold_q_[i] = sensors.q[i];
            primed_ = true;
        }
        elapsed_ += cfg_.dt;

        JointTargets out{};
        for (int i = 0; i < kLegJointCount; ++i) {
            out[i].q = hold_q_[i];
            out[i].dq = 0;
            out[i].kp = cfg_.hold_kp;
            out[i].kd = cfg_.hold_kd;
        }
        for (int i = kLegJointCount; i < kJointCount; ++i) {
            out[i].q = 0;
            out[i].dq = 0;
            out[i].kp = 0;
            out[i].kd = cfg_.wheel_kd;
        }
        return out;
    }

    bool done() const { return elapsed_ >= cfg_.duration; }

private:
    Config cfg_;
    float elapsed_ = 0;
    bool primed_ = false;
    std::array<float, kJointCount> hold_q_{};
};

// ---- 磁带播放后端（FixStand：A 工程 A 键的起身，as2w_publish.cpp State::FixStand）----
// 逐拍语义与 A 工程一致：
//   - 首拍快照实测姿态 start；第 k 拍放磁带第 k 帧（第 0 帧不单独输出）；
//   - k <= blend_ticks（25 拍 = 0.5s）时目标 = start + (k/25)*(帧 - start)，吸收按键
//     时刻的姿态差异；腿增益全程 200/4 不混合，轮 kp 0 / kd 0.5；
//   - 第 n 拍（n = 磁带帧数）再次输出末帧后报告 finished，状态机据此切入下一技能。
// 播完后继续 step 返回末帧：切到保持技能前不能让机器人失去支撑。
class TapeBackend : public SkillPolicyBackend {
public:
    struct Config {
        std::string csv_path;
        float dt = 0.02f;
        int blend_ticks = 25;             // A 工程同值（0.5s @ 50Hz）
        as2w_interface::Mapping mapping;  // hip 系换算用（缺省构造 = 符号全 +1，即基线）
        std::string next_skill = "stand";
    };

    explicit TapeBackend(Config cfg)
        : cfg_(std::move(cfg)), tape_(cfg_.csv_path, cfg_.mapping) {}

    void reset(const std::string& skill) override {
        (void)skill;
        tape_.reset();
        tick_ = 0;
        primed_ = false;
        have_last_ = false;
    }

    JointTargets step(const std::string& skill,
                      const as2w_interface::JointSensors& sensors,
                      const std::array<float, 3>& command) override {
        (void)skill;
        (void)command;
        if (!primed_) {
            // 入场快照实测姿态（A 工程 A 键按下时的 interp.start）
            for (int i = 0; i < kLegJointCount; ++i) start_[i] = sensors.q[i];
            primed_ = true;
        }
        ++tick_;
        if (tick_ == 1) (void)tape_.step();  // current_tick 从 1 起：第 0 帧不单独输出
        if (!tape_.finished()) {
            last_ = tape_.step().targets;  // 第 k 拍 → 第 k 帧
            if (tick_ <= cfg_.blend_ticks) {
                const float a = static_cast<float>(tick_) /
                                static_cast<float>(cfg_.blend_ticks);
                for (int i = 0; i < kLegJointCount; ++i) {
                    last_[i].q = start_[i] + a * (last_[i].q - start_[i]);
                }
            }
            have_last_ = true;
        }
        // 第 n 拍及之后：保持末帧
        if (!have_last_) throw std::runtime_error("TapeBackend: tape has no frames");
        return last_;
    }

    bool finished(const std::string& skill) override {
        (void)skill;
        return tick_ >= tape_.total_frames();
    }

    int tick() const { return tick_; }
    int total_ticks() const { return tape_.total_frames(); }
    const std::string& next_skill() const { return cfg_.next_skill; }
    const std::array<float, kLegJointCount>& firstFrame() const { return tape_.first_frame(); }
    const std::array<float, kLegJointCount>& lastFrame() const { return tape_.last_frame(); }

private:
    Config cfg_;
    TapePlayer tape_;
    JointTargets last_{};
    std::array<float, kLegJointCount> start_{};
    int tick_ = 0;
    bool primed_ = false;
    bool have_last_ = false;
};

// ---- 定姿保持后端（FixedStand：A 工程站立保持）----
// 固定姿态 + 固定增益（factorystand 合同：腿 200/4，轮速度模式 kd 0.5）。不依赖传感器与模型。
class PoseHoldBackend : public SkillPolicyBackend {
public:
    struct Config {
        std::array<float, 16> pose{};  // 保持姿态（配置序）
        float leg_kp = 200.0f, leg_kd = 4.0f;
        float wheel_kd = 0.5f;
    };

    explicit PoseHoldBackend(Config cfg) : cfg_(std::move(cfg)) {}

    void reset(const std::string& skill) override { (void)skill; }

    JointTargets step(const std::string& skill,
                       const as2w_interface::JointSensors& sensors,
                       const std::array<float, 3>& command) override {
        (void)skill;
        (void)sensors;
        (void)command;
        JointTargets out{};
        for (int i = 0; i < kLegJointCount; ++i) {
            out[i].q = cfg_.pose[static_cast<std::size_t>(i)];
            out[i].dq = 0;
            out[i].kp = cfg_.leg_kp;
            out[i].kd = cfg_.leg_kd;
            out[i].tau = 0;
        }
        for (int i = kLegJointCount; i < kJointCount; ++i) {
            out[i].q = 0;
            out[i].dq = 0;
            out[i].kp = 0;
            out[i].kd = cfg_.wheel_kd;
            out[i].tau = 0;
        }
        return out;
    }

private:
    Config cfg_;
};

// ---- 趴下脚本后端（FixSquat：A 工程 Y 键趴下，as2w_publish.cpp State::FixSquat）----
// 起点取切换前最后一拍目标（resetWithEntry）。F1 收腿 1.5 s（大腿 +0.2、小腿 -0.3，
// kp 起点 → 35），F2 下放 2.5 s（到趴姿，kp 35 → 20），到位后 1 s kp 20 → 10、
// 2 s kp 10 → 0。腿 kd 恒 3，轮速度 0 / kd 2。7 s 走完报告 finished，状态机回 Idle。
class SquatBackend : public SkillPolicyBackend {
public:
    struct Config {
        // A 工程 make_prone（本仓库坐标：hip 取负）
        std::array<float, kLegJointCount> prone{0.5676f, -0.5725f, 0.593f, -0.604f,
                                                1.0f,    1.0f,    1.0f,   1.0f,
                                                -2.75f,  -2.75f,  -2.75f, -2.75f};
        float fold_thigh = 0.2f, fold_calf = 0.3f;
        int f1_ticks = 75, f2_ticks = 125;          // 1.5 s + 2.5 s @ 50 Hz
        float kp1 = 35.0f, kp2 = 20.0f, kd = 3.0f;
        int release1_ticks = 50, release2_ticks = 100;  // 1 s + 2 s
        float release_kp_mid = 10.0f;
        float wheel_kd = 2.0f;
    };

    explicit SquatBackend(Config cfg) : cfg_(std::move(cfg)) {}

    void reset(const std::string& skill) override {
        (void)skill;
        tick_ = 0;
        have_entry_ = false;
        folded_ = false;
    }

    void resetWithEntry(const std::string& skill,
                        const as2w_interface::JointTargets& entry) override {
        (void)skill;
        entry_ = entry;
        have_entry_ = true;
        tick_ = 0;
        folded_ = false;
    }

    as2w_interface::JointTargets step(const std::string& skill,
                                      const as2w_interface::JointSensors& sensors,
                                      const std::array<float, 3>& command) override {
        BackendStepInfo info;
        return stepEx(skill, sensors, command, info);
    }

    as2w_interface::JointTargets stepEx(const std::string& skill,
                                        const as2w_interface::JointSensors& sensors,
                                        const std::array<float, 3>& command,
                                        const BackendStepInfo& info) override {
        (void)skill;
        (void)command;
        (void)info;
        if (!have_entry_) {
            // 没有入场目标（从 Idle 切入）：以实测姿态、零增益为起点
            entry_ = JointTargets{};
            for (std::size_t i = 0; i < kJointCount; ++i) entry_[i].q = sensors.q[i];
            have_entry_ = true;
        }
        ++tick_;
        const int total = cfg_.f1_ticks + cfg_.f2_ticks;
        const int release_end = total + cfg_.release1_ticks + cfg_.release2_ticks;
        JointTargets out = entry_;
        float kp = 0.0f;
        if (tick_ <= cfg_.f1_ticks) {
            // F1：收腿（各电机以入场 kp 为起点）
            const float a = static_cast<float>(tick_) / static_cast<float>(cfg_.f1_ticks);
            for (int i = 0; i < kLegJointCount; ++i) {
                const auto k = static_cast<std::size_t>(i);
                out[k].q = entry_[k].q + a * (foldedQ(i) - entry_[k].q);
            }
            kp = entry_[4].kp + a * (cfg_.kp1 - entry_[4].kp);
        } else if (tick_ <= total) {
            // F2：从收腿位下放到趴姿（F2 起点取最后一拍 F1 目标）
            if (!folded_) {
                for (int i = 0; i < kLegJointCount; ++i) {
                    entry_[static_cast<std::size_t>(i)].q = foldedQ(i);
                }
                folded_ = true;
            }
            const float a = static_cast<float>(tick_ - cfg_.f1_ticks) / static_cast<float>(cfg_.f2_ticks);
            for (int i = 0; i < kLegJointCount; ++i) {
                const auto k = static_cast<std::size_t>(i);
                out[k].q = entry_[k].q + a * (cfg_.prone[k] - entry_[k].q);
            }
            kp = cfg_.kp1 + a * (cfg_.kp2 - cfg_.kp1);
        } else if (tick_ <= total + cfg_.release1_ticks) {
            // 到位后 1 s：kp 20 → 10
            const float a = static_cast<float>(tick_ - total) / static_cast<float>(cfg_.release1_ticks);
            for (int i = 0; i < kLegJointCount; ++i) out[static_cast<std::size_t>(i)].q = cfg_.prone[static_cast<std::size_t>(i)];
            kp = cfg_.kp2 + a * (cfg_.release_kp_mid - cfg_.kp2);
        } else if (tick_ <= release_end) {
            // 2 s：kp 10 → 0
            const float a = static_cast<float>(tick_ - total - cfg_.release1_ticks) /
                            static_cast<float>(cfg_.release2_ticks);
            for (int i = 0; i < kLegJointCount; ++i) out[static_cast<std::size_t>(i)].q = cfg_.prone[static_cast<std::size_t>(i)];
            kp = cfg_.release_kp_mid * (1.0f - a);
        } else {
            for (int i = 0; i < kLegJointCount; ++i) out[static_cast<std::size_t>(i)].q = cfg_.prone[static_cast<std::size_t>(i)];
        }
        for (int i = 0; i < kLegJointCount; ++i) {
            auto& m = out[static_cast<std::size_t>(i)];
            m.dq = 0.0f;
            m.kp = kp;
            m.kd = cfg_.kd;
            m.tau = 0.0f;
        }
        for (int i = kLegJointCount; i < kJointCount; ++i) {
            auto& m = out[static_cast<std::size_t>(i)];
            m.q = 0.0f;
            m.dq = 0.0f;
            m.kp = 0.0f;
            m.kd = cfg_.wheel_kd;
            m.tau = 0.0f;
        }
        return out;
    }

    bool finished(const std::string& skill) override {
        (void)skill;
        return tick_ >= cfg_.f1_ticks + cfg_.f2_ticks + cfg_.release1_ticks + cfg_.release2_ticks;
    }

private:
    // F1 末的收腿姿态：入场目标上大腿 +fold_thigh、小腿 -fold_calf（A 工程同式），并夹在
    // "入场目标 → 趴姿"之间，即收腿只朝趴姿方向收。从站姿出发时与 A 工程逐值相同；入场目标
    // 已在趴姿附近时（磁带途中按 Y）不夹紧会让小腿被推过机械限位
    float foldedQ(int i) const {
        const auto k = static_cast<std::size_t>(i);
        float q = entry_[k].q;
        if (i >= 4 && i < 8) {
            q += cfg_.fold_thigh;
        } else if (i >= 8) {
            q -= cfg_.fold_calf;
        }
        return std::clamp(q, std::min(entry_[k].q, cfg_.prone[k]), std::max(entry_[k].q, cfg_.prone[k]));
    }

    Config cfg_;
    as2w_interface::JointTargets entry_{};
    int tick_ = 0;
    bool have_entry_ = false;
    bool folded_ = false;
};

// ---- 冻结后端（RearHold 冻结最后一帧起身目标；LandHold 冻结最后一帧落地目标并把轮速斜降到 0）----
class FreezeBackend : public SkillPolicyBackend {
public:
    struct Config {
        float wheel_ramp_s = 0.0f;  // > 0：轮速度目标在该时长内线性降到 0（LandHold 0.5 s）
        float wheel_kd = -1.0f;     // >= 0：轮 kd 改为此值（LandHold 1.0）；< 0 保持入场值
    };

    explicit FreezeBackend(Config cfg) : cfg_(std::move(cfg)) {}

    void reset(const std::string& skill) override {
        (void)skill;
        have_entry_ = false;
        elapsed_ = 0.0f;
    }

    void resetWithEntry(const std::string& skill,
                        const as2w_interface::JointTargets& entry) override {
        (void)skill;
        entry_ = entry;
        have_entry_ = true;
        elapsed_ = 0.0f;
    }

    as2w_interface::JointTargets step(const std::string& skill,
                                      const as2w_interface::JointSensors& sensors,
                                      const std::array<float, 3>& command) override {
        BackendStepInfo info;
        return stepEx(skill, sensors, command, info);
    }

    as2w_interface::JointTargets stepEx(const std::string& skill,
                                        const as2w_interface::JointSensors& sensors,
                                        const std::array<float, 3>& command,
                                        const BackendStepInfo& info) override {
        (void)skill;
        (void)command;
        if (!have_entry_) {
            entry_ = JointTargets{};
            for (std::size_t i = 0; i < kJointCount; ++i) entry_[i].q = sensors.q[i];
            have_entry_ = true;
        }
        elapsed_ += info.dt;
        as2w_interface::JointTargets out = entry_;
        if (cfg_.wheel_ramp_s > 0.0f) {
            const float ramp = std::clamp(elapsed_ / cfg_.wheel_ramp_s, 0.0f, 1.0f);
            for (int i = kLegJointCount; i < kJointCount; ++i) {
                auto& m = out[static_cast<std::size_t>(i)];
                m.dq *= (1.0f - ramp);
                m.kp = 0.0f;
                if (cfg_.wheel_kd >= 0.0f) m.kd = cfg_.wheel_kd;
            }
        }
        return out;
    }

private:
    Config cfg_;
    as2w_interface::JointTargets entry_{};
    float elapsed_ = 0.0f;
    bool have_entry_ = false;
};

// ---- 下法脚本后端（RiseDescend：A 工程 as2w_publish.cpp State::RiseDescend）----
// 从后轮站姿回四足：前腿 1.5 s 先伸到站姿，轮速目标 -2.5 rad/s 在 1 s 内爬坡（机体受控
// 俯冲），后腿按机体俯仰进度混合到站姿；腿 kp 随进度升到 200，kd 4，轮 0/2。
// 完成 = 前腿到位 且 俯仰进度 >= 0.999 且已过 4 s；6 s 仍未完成则兜底结束。
class DescendBackend : public SkillPolicyBackend {
public:
    struct Config {
        std::array<float, kLegJointCount> stand_pose{};  // 站姿（本仓库坐标）
        float front_s = 1.5f, main_s = 2.5f, stall_s = 2.0f;
        float wheel_ramp_s = 1.0f, wheel_dq = -2.5f, wheel_kd = 2.0f;
        float leg_kp = 200.0f, leg_kd = 4.0f;
        float pitch_full = 0.85f * 1.5707963f;  // 俯仰进度归一化（弧度）
    };

    explicit DescendBackend(Config cfg) : cfg_(std::move(cfg)) {}

    void reset(const std::string& skill) override {
        (void)skill;
        have_entry_ = false;
        elapsed_ = 0.0f;
    }

    void resetWithEntry(const std::string& skill,
                        const as2w_interface::JointTargets& entry) override {
        (void)skill;
        entry_ = entry;
        have_entry_ = true;
        elapsed_ = 0.0f;
    }

    as2w_interface::JointTargets step(const std::string& skill,
                                      const as2w_interface::JointSensors& sensors,
                                      const std::array<float, 3>& command) override {
        (void)sensors;
        (void)command;
        BackendStepInfo info;
        return stepEx(skill, sensors, command, info);
    }

    as2w_interface::JointTargets stepEx(const std::string& skill,
                                        const as2w_interface::JointSensors& sensors,
                                        const std::array<float, 3>& command,
                                        const BackendStepInfo& info) override {
        (void)skill;
        (void)command;
        if (!have_entry_) {
            entry_ = JointTargets{};
            for (std::size_t i = 0; i < kJointCount; ++i) entry_[i].q = sensors.q[i];
            have_entry_ = true;
        }
        elapsed_ += info.dt;
        // 俯仰进度：机体水平时 phi = acos(-gx) = π/2 → 进度 1；后仰 90° 时 phi = 0 → 进度 0
        const float phi = std::acos(std::clamp(-info.gravity[0], -1.0f, 1.0f));
        const float prog = std::clamp(phi / cfg_.pitch_full, 0.0f, 1.0f);
        const float a1 = std::clamp(elapsed_ / cfg_.front_s, 0.0f, 1.0f);
        const float blend = std::max(a1, prog);
        as2w_interface::JointTargets out = entry_;
        for (int i = 0; i < kLegJointCount; ++i) {
            const auto k = static_cast<std::size_t>(i);
            const bool front = (i % 4) < 2;  // 配置序按型分组，每型内 FL, FR, RL, RR
            const float a = front ? a1 : prog;
            out[k].q = entry_[k].q + a * (cfg_.stand_pose[k] - entry_[k].q);
            out[k].dq = 0.0f;
            out[k].kp = entry_[k].kp + blend * (cfg_.leg_kp - entry_[k].kp);
            out[k].kd = cfg_.leg_kd;
            out[k].tau = 0.0f;
        }
        const float ramp = std::clamp(elapsed_ / cfg_.wheel_ramp_s, 0.0f, 1.0f);
        for (int i = kLegJointCount; i < kJointCount; ++i) {
            auto& m = out[static_cast<std::size_t>(i)];
            m.q = 0.0f;
            m.dq = cfg_.wheel_dq * ramp;
            m.kp = 0.0f;
            m.kd = cfg_.wheel_kd;
            m.tau = 0.0f;
        }
        done_ = (a1 >= 1.0f && prog >= 0.999f && elapsed_ >= cfg_.front_s + cfg_.main_s) ||
                elapsed_ > cfg_.front_s + cfg_.main_s + cfg_.stall_s;
        return out;
    }

    bool finished(const std::string& skill) override {
        (void)skill;
        return done_;
    }

private:
    Config cfg_;
    as2w_interface::JointTargets entry_{};
    float elapsed_ = 0.0f;
    bool have_entry_ = false;
    bool done_ = false;
};

}  // namespace as2w

// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// 条件检测器：1127 四合一实测阈值（代码分析确认）。
// 每个检测器是纯函数对象，输入传感器，输出是否满足。

#pragma once

#include <array>
#include <chrono>
#include <cmath>

#include "core/obs_builder.hpp"

namespace as2w {

// ---- rise_settled：b14000 后仰站稳检测（1127 实测常量）----
// 条件：gx ≤ −0.90 且 |gy| ≤ 0.30，持续 0.30 s
class RiseSettledDetector {
public:
    bool check(const ObsSensors& s, float dt) {
        const auto g = projectedGravity(s.quat_wxyz);
        if (g[0] <= -0.90f && std::abs(g[1]) <= 0.30f) {
            elapsed_ += dt;
        } else {
            elapsed_ = 0;
        }
        return elapsed_ >= 0.30f;
    }
    void reset() { elapsed_ = 0; }
private:
    float elapsed_ = 0;
};

// ---- landed：land 策略落地锁存（IMU 姿态代理，替代真 Fz）----
// 条件：gz ≤ −0.96，连续 N 帧（默认 3）
class LandedDetector {
public:
    explicit LandedDetector(int dwell_frames = 3) : dwell_(dwell_frames) {}
    bool check(const ObsSensors& s) {
        const auto g = projectedGravity(s.quat_wxyz);
        if (g[2] <= -0.96f) {
            ++count_;
        } else {
            count_ = 0;
        }
        return count_ >= dwell_;
    }
    void reset() { count_ = 0; }
private:
    int dwell_;
    int count_ = 0;
};

// ---- 零速门：滑行/踏步退出条件（1127 实测常量）----
// 条件：杆回中（|ly|,|lx|,|rx| 均 < 0.05）且 max|轮dq| ≤ threshold，持续 0.30 s
class ZeroSpeedGate {
public:
    ZeroSpeedGate(float wheel_dq_threshold = 2.0f, float dwell_seconds = 0.30f)
        : threshold_(wheel_dq_threshold), dwell_(dwell_seconds) {}
    bool check(const ObsSensors& s, const std::array<float,3>& command, float dt) {
        const bool sticks_centered =
            std::abs(command[0]) < 0.05f && std::abs(command[1]) < 0.05f &&
            std::abs(command[2]) < 0.05f;
        float max_wheel_dq = 0;
        for (int i = 12; i < 16; ++i) {
            max_wheel_dq = std::max(max_wheel_dq, std::abs(s.joint_dq[i]));
        }
        if (sticks_centered && max_wheel_dq <= threshold_) {
            elapsed_ += dt;
        } else {
            elapsed_ = 0;
        }
        return elapsed_ >= dwell_;
    }
    void reset() { elapsed_ = 0; }
private:
    float threshold_;
    float dwell_;
    float elapsed_ = 0;
};

// ---- 站姿误差门：B 门 / start 门 ----
// 条件：max|q_measured - q_target| ≤ threshold（默认 0.35 rad）
class PoseErrorGate {
public:
    explicit PoseErrorGate(float threshold = 0.35f) : threshold_(threshold) {}
    bool check(const ObsSensors& s, const std::array<float,16>& target_q) {
        float max_err = 0;
        for (int i = 0; i < 12; ++i) {
            max_err = std::max(max_err, std::abs(s.joint_q[i] - target_q[i]));
        }
        return max_err <= threshold_;
    }
private:
    float threshold_;
};

// ---- 安静窗：关节速度低于阈值 ----
class QuietWindowGate {
public:
    explicit QuietWindowGate(float leg_dq_threshold = 0.15f) : threshold_(leg_dq_threshold) {}
    bool check(const ObsSensors& s) {
        for (int i = 0; i < 12; ++i) {
            if (std::abs(s.joint_dq[i]) > threshold_) return false;
        }
        return true;
    }
private:
    float threshold_;
};

// ---- fall_detector：flatstep 跌倒检测（gz > -0.52 ≈ 59° 倾斜）----
class FallDetector {
public:
    explicit FallDetector(float gravity_z_threshold = -0.52f)
        : threshold_(gravity_z_threshold) {}
    bool check(const ObsSensors& s) {
        const auto g = projectedGravity(s.quat_wxyz);
        return g[2] > threshold_;
    }
private:
    float threshold_;
};

}  // namespace as2w

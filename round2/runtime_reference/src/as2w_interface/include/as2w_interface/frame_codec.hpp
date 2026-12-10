// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// LowCmd 组帧与 LowState 解码。全部语义逐行对齐 A 工程 as2w_publish.cpp：
//   - buildZeroTorque  ← fill_zero_torque(:877-891)：mode 0x01 + 全零增益 +
//     q 跟踪实测位置（HG 无 GO2W 的 PosStopF 停止语义；q 跟踪避免固件
//     越界检查拒帧——A 工程注释原话）
//   - buildPassive     ← fill_passive(:894-898)：零力矩 + 仅 kd 阻尼
//   - buildTargets     ← fill_targets(:918-941)：mode 0x01；腿（或 kp≠0 轴）
//     恒为位置模式（写 q、dq=0）；kp=0 的轴为速度模式（写 dq、q=0）；
//     坐标换算 sign*q + zero；mode_machine 镜像最新状态帧
//   - finalizeFrame    ← finish(:943-946)：帧尾 CRC（覆盖前 sizeof/4-1 字）
//
// 设计要点（融合方案 A1）：组帧发生在 500Hz 写线程的每次发送内，
// 使用"当时的最新状态快照"回填 mode_machine——本模块全部为无状态纯函数，
// 由写线程逐帧调用。

#pragma once

#include "as2w_interface/hg_types.hpp"
#include "as2w_interface/mapping.hpp"

namespace as2w_interface {

// 单关节命令（对齐 A 工程 MotorTarget{q, dq, kp, kd}；tau 恒 0 亦可表达）
struct JointCommand {
    float q = 0.0f;
    float dq = 0.0f;
    float kp = 0.0f;
    float kd = 0.0f;
    float tau = 0.0f;
};
using JointTargets = std::array<JointCommand, kJointCount>;

// 解码后的关节状态（配置序 16）
struct JointSensors {
    std::array<float, kJointCount> q{};
    std::array<float, kJointCount> dq{};
    std::array<float, kJointCount> tau{};
};

// ---- 组帧（发方向） ----

// 零力矩帧：mode 0x01、全零增益、q 跟踪实测（A 工程 WakeSequence 起始帧）
LowCmd buildZeroTorque(const LowState& state, const Mapping& mapping);

// 阻尼帧：零力矩基础上仅置 kd（A 工程 Passive/EmergencyDamping/SOFT_DAMP 语义）
LowCmd buildPassive(const LowState& state, const Mapping& mapping, float kd);

// 目标帧：mode 0x01、腿位置/轮速度混合模式、sign·q+zero（A 工程 fill_targets）
LowCmd buildTargets(const LowState& state, const Mapping& mapping,
                    const JointTargets& targets);

// 帧尾 CRC 填充（在写线程每次发送前调用）
void finalizeFrame(LowCmd& cmd);

// ---- 解码（收方向） ----

// 16 轴状态解码：q_joint = sign*(motor_state[slot].q - zero)（A 工程
// decodeEncoders 与 as2w_publish.cpp:4327-4332 的快照解码同语义）
JointSensors decodeJointSensors(const LowState& state, const Mapping& mapping);

// 帧完整性校验（A 工程 valid_startup_state:948-957 的 CRC 部分）：
// 16 个映射槽位的 q/dq/tau_est 有限 + 整帧 CRC 正确
bool lowStateFrameValid(const LowState& state, const Mapping& mapping);

}  // namespace as2w_interface

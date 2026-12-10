// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// as2w SkillPolicyBackend 实现：将 PolicyRunner + ObsBuilder 接入
// ActionSkillManager 的 SkillPolicyBackend 抽象（阶段 0b 接线层）。
//
// 职责：每个技能 tick 时——
//   1. 从 As2wRobotInterface::readSensors() 取传感器
//   2. 经 ObsBuilder 构建观测向量（t15 65 维 / rise63 53 维）
//   3. 送 PolicyRunner 推理（ONNX 或哑模型）
//   4. 动作后处理：线性律 + 轮控后处理器 → 16 维 JointTargets
//   5. 写回 effective_action 供下帧 obs
//
// ARMING（A3）：reset() 清 ObsRuntime（effective_action/tick/wheel_reference/was_zero）。

#pragma once

#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "action_skill_manager.hpp"
#include "as2w_interface/as2w_robot_interface.hpp"
#include "core/obs_builder.hpp"
#include "core/policy_runner.hpp"
#include "safety/as2w_safety_monitor.hpp"

namespace as2w {

// 技能定义（skill.yaml 装载后的完整形态，含策略常量）
struct As2wSkillDef {
    // 状态机相关（对齐 SkillDef，但这里是完整版含策略参数）
    std::string name;
    SkillType type = SkillType::Persistent;
    std::vector<std::string> allowed_from;
    float transition_time = 0.2f;
    float transition_min_time = 0.2f;
    float transition_timeout = 1.0f;
    float max_duration = 0.0f;
    std::string next_on_complete = "stand";
    bool require_normal_safety = true;

    // 观测/策略参数（t15 / rise63 合同常量，skill.yaml 声明）
    std::string model_name;                    // PolicyRunner 注册名
    // 非 ONNX 控制器（"" = 策略技能；"tape" = 磁带；"hold" = 定姿保持；"squat" = 趴下脚本；
    // "freeze" = 冻结；"descend" = 下法脚本）。见 RoutedBackend
    std::string controller;
    std::string tape_file;                   // controller == "tape" 时的 CSV（相对 models 目录）
    std::string model_file;                  // ONNX 文件（相对 models 目录；空 = 无模型）
    float wheel_kd_override = -1.0f;        // >= 0：轮 kd 强制改为此值（1127 发布端对起身 / 滑行的覆盖）
    // ---- 手动切换：按键 → 目标技能（"emergency" = 急停）----
    std::map<std::string, std::string> on_key;
    // ---- 杆量 → 速度指令（"" = 沿用集成层给的 command；"linear"；"glide"）----
    std::string stick_map;
    float stick_deadzone = 0.05f, stick_full = 0.85f, vx_floor = 0.0f;
    float cmd_accel = 0.0f, cmd_decel = 0.0f;
    float retire_time = -1.0f;              // 切换受理后当前技能的退站时长；0 = 立即切
    float wheel_ramp_s = 0.0f;              // freeze：轮速斜降到 0 的时长（LandHold 0.5）
    float wheel_kd_freeze = -1.0f;          // freeze：轮 kd（LandHold 1.0；< 0 保持入场值）
    int obs_size = 0;                          // 65 (t15) / 53 (rise63)
    int action_size = 0;                       // 14 (t15) / 16 (rise63)
    std::array<float, 16> joint_defaults{};     // 默认关节角
    float vx_limit = 0.0f;
    float vy_limit = 0.0f;
    float wz_limit = 0.0f;
    bool attitude_guard_enabled = false;       // rise63 专属
    float posture_guard_delay_s = 0.0f;
    float reared_gravity_x = 0.0f;
    float max_roll_gravity_y = 0.0f;
    bool upright_guard_enabled = false;        // A 工程 LandHold 的直立丢失守卫（重力 z / 滚转）
    float lost_gravity_z = 0.50f;
    float posture_violation_dwell_s = 0.0f;    // 违规须持续的时长；0 = 一拍即动作
    std::vector<std::string> chain_reset_from;  // 会话链上限的起算来源技能（A 工程只认 stand）
    // 后处理
    std::vector<float> leg_action_scale;       // 腿线性缩放（t15 0.35 / rise63 0.25）
    std::vector<float> wheel_action_scale;      // 轮线性缩放（rise63 5.0）
    float clip_actions = 0.0f;                  // rise63 ±100, t15 停用
    bool has_wheel_post_processor = false;      // t15 true, rise63 false
    FieldSafetyProfile limits;                  // A5 限幅带
    // ---- 1127 四合一新增字段 ----
    std::vector<AutoChainRule> auto_chain_rules;
    std::vector<AdmissionCondition> admission_conditions;
    std::map<std::string, std::vector<AdmissionCondition>> admission_from;
    std::vector<int> pol2cfg;
    std::vector<float> leg_scale_per_axis;
    std::vector<int> masked_action_indices;
    int history_size = 0;
    bool has_safety_profile = false;
    FieldSafetyProfile safety_profile;
    // ---- 1127 b14000 / land / glide 的合同常量（为空 / 非正 = 不启用，沿用旧 rise63 行为）----
    // 腿目标偏置，策略序 12 维：目标 q = bias[p] + 0.25 × wrapped[p]（配置轴 pol2cfg[p]）。
    // b14000 的 SupportBias 与 land 的 Bias 数值相同（每条腿不同，不是 joint_defaults 的 0/0.65/-1.3）
    std::vector<float> leg_bias;
    // 观测 q 参考，配置序 16 维（只用前 12）：glide 的 PoseReference，与其 PD 目标 PdReference 不同；空 = joint_defaults
    std::vector<float> obs_q_reference;
    // land：切换前最后一拍目标播种动作历史（1127 Controller::arm(previous_target)）；false = 历史清零
    bool seed_history_from_entry = false;
    // land：落地锁存前策略轴 12/13（FR/FL 脚轮）原始动作钳位到 ±front_raw_clip（<0 = 不钳）
    float front_raw_clip = -1.0f;
    float landed_gravity_z = -0.96f;  // land：重力 z ≤ 此值视为落地（IMU 代理）
    int landed_dwell_frames = 3;      // 连续多少帧落地才锁存
    // glide：机体系 → 任务系的固定四元数 wxyz（TaskInBody）；全零 = 不做任务系变换
    std::array<float, 4> task_in_body_wxyz{};
    // glide：交付的指令包装器（2 s 接管直通、航向保持、转向刹车、泊车），1127 glide_controller::wrapped_command 的逐行移植
    bool glide_wrapper = false;
};

// 传感器源抽象（测试可注入桩；实机注入 As2wRobotInterface）
class SensorSource {
public:
    virtual ~SensorSource() = default;
    virtual ObsSensors read() = 0;
};

// 实机传感器源：从 As2wRobotInterface 读取
class RobotSensorSource : public SensorSource {
public:
    explicit RobotSensorSource(as2w_interface::As2wRobotInterface* robot)
        : robot_(robot) {}
    ObsSensors read() override {
        ObsSensors out;
        const auto reading = robot_->readSensors();
        out.gyro = reading.imu.gyroscope;
        out.quat_wxyz = reading.imu.quaternion;
        for (int i = 0; i < 16; ++i) {
            out.joint_q[i] = reading.joints.q[i];
            out.joint_dq[i] = reading.joints.dq[i];
        }
        out.age_seconds = reading.age_seconds;
        return out;
    }

private:
    as2w_interface::As2wRobotInterface* robot_;
};

// SkillPolicyBackend 实现（ActionSkillManager 的注入方）
class As2wPolicyBackend : public SkillPolicyBackend {
public:
    As2wPolicyBackend(std::shared_ptr<PolicyRunner> runner,
                      std::shared_ptr<SensorSource> source)
        : runner_(std::move(runner)), source_(std::move(source)) {}

    // 注册技能定义
    void registerSkillDef(const As2wSkillDef& def);

    // SkillPolicyBackend 接口
    void reset(const std::string& skill) override;
    // 带入场目标的复位：land 用切换前最后一拍目标播种动作历史（交付的首帧合同，1127 arm(previous_target)）；
    // 其余技能等同 reset()
    void resetWithEntry(const std::string& skill,
                        const as2w_interface::JointTargets& entry) override;
    as2w_interface::JointTargets step(
        const std::string& skill,
        const as2w_interface::JointSensors& sensors,
        const std::array<float, 3>& command) override;

    // 获取指定技能的运行态（测试辅助）
    ObsRuntime* runtime(const std::string& skill);

    // 最近一拍的诊断量（与 1127 控制器的 last_observation() / last_raw_action() 同义）：
    // 策略合同序（b14000 / glide / land 为按腿 FR,FL,RR,RL；flatstep 为 FL,FR,RL,RR）。
    // 未步进过时为空
    const std::vector<float>& lastObs(const std::string& skill) const;
    const std::vector<float>& lastRawAction(const std::string& skill) const;

    // 注册的全部技能定义
    const std::map<std::string, As2wSkillDef>& defs() const { return defs_; }

private:
    std::shared_ptr<PolicyRunner> runner_;
    std::shared_ptr<SensorSource> source_;
    std::map<std::string, As2wSkillDef> defs_;
    std::map<std::string, ObsRuntime> runtimes_;
    std::map<std::string, std::vector<std::vector<float>>> glide_history_;  // glide 10×50 历史
    std::map<std::string, GlideWrapper> glide_wrapper_;                // glide 指令包装器状态
    std::map<std::string, std::vector<float>> last_obs_;        // 最近一拍观测向量（合同序）
    std::map<std::string, std::vector<float>> last_raw_;        // 最近一拍 ONNX 原始输出（合同序）
    static const std::vector<float> kEmptyVector;
};

}  // namespace as2w

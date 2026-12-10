// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// as2w skill.yaml 装载器（阶段 0b）。
// yaml-cpp 解析 → As2wSkillDef → registerSkillDef + ActionSkillManager::registerSkill
//
// controller 决定技能由哪个后端执行（RoutedBackend 按技能名路由）：
//   缺省 / ""  策略技能（ONNX，As2wPolicyBackend）
//   "hold"     定姿保持（PoseHoldBackend，站立保持）
//   "tape"     磁带回放（TapeBackend，起身；tape_file 相对 models 目录）

#pragma once

#include <string>
#include <vector>

#include "as2w_interface/mapping.hpp"
#include "core/routed_backend.hpp"
#include "core/skill_backend.hpp"

namespace as2w {

// 从 yaml 文件装载技能定义并注册到 backend + manager。
// yaml 格式（每个技能一个文件，skills/ 目录下）：
//
// name: stand
// type: persistent          # persistent | triggered | transition
// model: stand              # PolicyRunner 注册名（空 = 哑模型零输出）
// controller: hold          # 可选，见文件头；非 ONNX 技能不写 model
// tape_file: factorystand/stand_trajectory_official.csv   # controller == "tape" 时必填
// obs_size: 53              # 观测维度
// action_size: 16           # 动作维度
// transition_time: 0.2      # <= 0 = 状态机不做入场混合（后端自带）
// transition_timeout: 1.0
// max_duration: 0.0         # 触发型超时秒（0 = 常驻不限）
// next_on_complete: stand   # 触发型完成后的下一技能
// allowed_from: [idle, walk] # 邻接表（空 = 任意）
// joint_defaults: [0,0,0,0, 0.65,0.65,0.65,0.65, -1.3,-1.3,-1.3,-1.3, 0,0,0,0]
// vx_limit: 0.0
// wz_limit: 0.0
// attitude_guard: false
// admission_conditions:     # 准入门（切入前需全部满足）
//   - type: pose_error      #   pose_error | zero_speed | quiet_window | sticks_centered
//     threshold: 0.5
//     dwell_seconds: 0.0
// leg_action_scale: 0.25
// wheel_action_scale: 5.0
// clip_actions: 100.0
// has_wheel_post_processor: false
// limits:                    # A5 限幅带（缺省 = t15 档）
//   leg_dq_warn: 5
//   leg_dq_hard: 8
//   ...
// safety_profile:            # B4 per-state 安全档（切入时切给 SafetyMonitor，优先于 limits）
//   check_pd: true           #   PD 力矩带是否检查
//   warn_to_soft_damp: false #   warn 连续超限直接软阻尼
//   ...

// 装载单个 skill.yaml
As2wSkillDef loadSkillYaml(const std::string& path);

struct SkillLoadOptions {
    // 关节映射：磁带 hip 按映射的 hip 符号换算（A 工程 pose_in_map_frame 规则）。
    // 缺省 = 基线 r152 映射（符号全 +1）。
    as2w_interface::Mapping mapping = as2w_interface::makeR152MeasuredMapping();
    // 模型目录（磁带 CSV、ONNX 相对路径的基准）；空 = $AS2W_MODEL_DIR 或仓库默认路径
    std::string models_dir;
    // 现场可调的计时上限（< 0 = 用 yaml 值）：站定超时自动趴下、踏步上限自动回站
    float stand_hold_seconds = -1.0f;
    float flatstep_cap_seconds = -1.0f;
    // 现场可调的切换门限与包络（A 工程同名命令行参数；< 0 = 用 yaml 值）：
    // 滑行按 Y 的零速门、踏步出口零速门（start / B 共用）、踏步三轴包络
    float glide_exit_wheel_dq = -1.0f;
    float flatstep_exit_wheel_dq = -1.0f;
    float flatstep_vx = -1.0f, flatstep_vy = -1.0f, flatstep_wz = -1.0f;
};

// 装载目录下全部 skill.yaml（*.yaml）并注册。
// 返回成功加载数量；文件解析失败、controller 未知、磁带打不开或末帧不落在
// next_on_complete 的保持姿态上，均抛异常。
int loadSkillDirectory(const std::string& dir,
                       RoutedBackend& backend,
                       ActionSkillManager& manager,
                       const SkillLoadOptions& opts = {});

}  // namespace as2w


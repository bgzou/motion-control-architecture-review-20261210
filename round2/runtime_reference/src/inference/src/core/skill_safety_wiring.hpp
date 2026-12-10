// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// as2w 技能 ↔ 安全档接线（B4）。
// ActionSkillManager 只管相位，SafetyMonitor 只管裁决；这里把"技能切入"事件接到
// SafetyMonitor 的 per-state 安全档与姿态守卫上，ROS 壳与 native 壳共用一份接线。
//
// 接线前 SafetyMonitor 一直用构造时的默认档（t15 带），skill.yaml 里的
// safety_profile / attitude_guard 从未生效。

#pragma once

#include "action_skill_manager.hpp"
#include "safety/as2w_safety_monitor.hpp"

namespace as2w {

// 技能切入（Arming 开始）即切换 SafetyMonitor 的限幅带与姿态守卫：
//   - 限幅带取 skill.yaml 的 safety_profile（B4）；未声明时回落到该技能的 limits
//     （缺省 = t15 档），绝不沿用上一个技能的带；
//   - 姿态守卫按技能整组启停（开关 / 豁免时长 / 投影重力门限）。
// 须在装载技能之后、启动 SafetyMonitor 之前调用一次。
void wireSkillSafetyProfiles(ActionSkillManager& manager, SafetyMonitor& safety);

}  // namespace as2w


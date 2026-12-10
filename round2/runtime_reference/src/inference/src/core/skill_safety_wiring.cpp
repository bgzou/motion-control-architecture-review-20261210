// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688

#include "core/skill_safety_wiring.hpp"

namespace as2w {

void wireSkillSafetyProfiles(ActionSkillManager& manager, SafetyMonitor& safety) {
    manager.on_skill_armed = [&safety](const std::string&, const SkillDef& def) {
        safety.setActiveProfile(def.has_safety_profile ? def.safety_profile : def.limits);
        AttitudeGuardConfig guard;
        guard.enabled = def.attitude_guard_enabled;
        guard.exemption_s = def.posture_guard_delay_s;
        guard.reared_gravity_x = def.reared_gravity_x;
        guard.max_roll_gravity_y = def.max_roll_gravity_y;
        guard.upright = def.upright_guard_enabled;
        guard.lost_gravity_z = def.lost_gravity_z;
        guard.violation_dwell_s = def.posture_violation_dwell_s;
        safety.setAttitudeGuard(guard);
    };
}

}  // namespace as2w


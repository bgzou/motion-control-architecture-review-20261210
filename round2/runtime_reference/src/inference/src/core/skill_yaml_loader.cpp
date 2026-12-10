// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688

#include "core/skill_yaml_loader.hpp"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include <yaml-cpp/yaml.h>

#include "core/transition_backends.hpp"

namespace as2w {

static SkillType parseType(const std::string& s) {
    if (s == "persistent") return SkillType::Persistent;
    if (s == "triggered") return SkillType::Triggered;
    if (s == "transition") return SkillType::Transition;
    throw std::runtime_error("unknown skill type: " + s);
}

static FieldSafetyProfile parseLimits(const YAML::Node& node) {
    FieldSafetyProfile p;  // 缺省 = t15 档
    if (!node) return p;
    if (node["leg_dq_warn"]) p.leg_dq_warn = node["leg_dq_warn"].as<float>();
    if (node["leg_dq_hard"]) p.leg_dq_hard = node["leg_dq_hard"].as<float>();
    if (node["wheel_dq_warn"]) p.wheel_dq_warn = node["wheel_dq_warn"].as<float>();
    if (node["wheel_dq_hard"]) p.wheel_dq_hard = node["wheel_dq_hard"].as<float>();
    if (node["leg_tau_warn"]) p.leg_tau_warn = node["leg_tau_warn"].as<float>();
    if (node["leg_tau_hard"]) p.leg_tau_hard = node["leg_tau_hard"].as<float>();
    if (node["wheel_tau_warn"]) p.wheel_tau_warn = node["wheel_tau_warn"].as<float>();
    if (node["wheel_tau_hard"]) p.wheel_tau_hard = node["wheel_tau_hard"].as<float>();
    if (node["leg_pd_warn"]) p.leg_pd_warn = node["leg_pd_warn"].as<float>();
    if (node["leg_pd_hard"]) p.leg_pd_hard = node["leg_pd_hard"].as<float>();
    if (node["wheel_pd_warn"]) p.wheel_pd_warn = node["wheel_pd_warn"].as<float>();
    if (node["wheel_pd_hard"]) p.wheel_pd_hard = node["wheel_pd_hard"].as<float>();
    if (node["leg_step_warn"]) p.leg_step_warn = node["leg_step_warn"].as<float>();
    if (node["leg_step_hard"]) p.leg_step_hard = node["leg_step_hard"].as<float>();
    if (node["wheel_step_warn"]) p.wheel_step_warn = node["wheel_step_warn"].as<float>();
    if (node["wheel_step_hard"]) p.wheel_step_hard = node["wheel_step_hard"].as<float>();
    if (node["warn_frames"]) p.warn_frames = node["warn_frames"].as<int>();
    if (node["hard_frames"]) p.hard_frames = node["hard_frames"].as<int>();
    if (node["check_pd"]) p.check_pd = node["check_pd"].as<bool>();
    if (node["warn_to_soft_damp"]) p.warn_to_soft_damp = node["warn_to_soft_damp"].as<bool>();
    return p;
}

As2wSkillDef loadSkillYaml(const std::string& path) {
    YAML::Node root;
    try {
        root = YAML::LoadFile(path);
    } catch (const std::exception& e) {
        throw std::runtime_error("无法打开 skill.yaml: " + path + " (" + e.what() + ")");
    }

    As2wSkillDef def;
    def.name = root["name"].as<std::string>();
    def.type = parseType(root["type"].as<std::string>("persistent"));

    if (root["model"]) def.model_name = root["model"].as<std::string>();
    if (root["model_file"]) def.model_file = root["model_file"].as<std::string>();
    if (root["history_size"]) def.history_size = root["history_size"].as<int>();
    if (root["wheel_kd"]) def.wheel_kd_override = root["wheel_kd"].as<float>();
    if (root["controller"]) def.controller = root["controller"].as<std::string>();
    if (root["tape_file"]) def.tape_file = root["tape_file"].as<std::string>();
    if (root["wheel_ramp_s"]) def.wheel_ramp_s = root["wheel_ramp_s"].as<float>();
    if (root["freeze_wheel_kd"]) def.wheel_kd_freeze = root["freeze_wheel_kd"].as<float>();
    if (def.controller != "" && def.controller != "hold" && def.controller != "tape" &&
        def.controller != "squat" && def.controller != "freeze" && def.controller != "descend") {
        throw std::runtime_error("unknown controller '" + def.controller + "': " + path);
    }
    if (def.controller == "tape" && def.tape_file.empty()) {
        throw std::runtime_error("controller 'tape' requires tape_file: " + path);
    }
    if (root["on_key"]) {
        for (const auto& kv : root["on_key"]) {
            def.on_key[kv.first.as<std::string>()] = kv.second.as<std::string>();
        }
    }
    if (root["stick_map"]) def.stick_map = root["stick_map"].as<std::string>();
    if (root["stick_deadzone"]) def.stick_deadzone = root["stick_deadzone"].as<float>();
    if (root["stick_full"]) def.stick_full = root["stick_full"].as<float>();
    if (root["vx_floor"]) def.vx_floor = root["vx_floor"].as<float>();
    if (root["cmd_accel"]) def.cmd_accel = root["cmd_accel"].as<float>();
    if (root["cmd_decel"]) def.cmd_decel = root["cmd_decel"].as<float>();
    if (root["retire_time"]) def.retire_time = root["retire_time"].as<float>();
    if (root["obs_size"]) def.obs_size = root["obs_size"].as<int>();
    if (root["action_size"]) def.action_size = root["action_size"].as<int>();
    if (root["transition_time"]) def.transition_time = root["transition_time"].as<float>();
    if (root["transition_min_time"]) def.transition_min_time = root["transition_min_time"].as<float>();
    if (root["transition_timeout"]) def.transition_timeout = root["transition_timeout"].as<float>();
    if (root["max_duration"]) def.max_duration = root["max_duration"].as<float>();
    if (root["next_on_complete"]) def.next_on_complete = root["next_on_complete"].as<std::string>();
    if (root["require_normal_safety"]) def.require_normal_safety = root["require_normal_safety"].as<bool>();

    if (root["allowed_from"]) {
        def.allowed_from = root["allowed_from"].as<std::vector<std::string>>();
    }

    if (root["joint_defaults"]) {
        auto defaults = root["joint_defaults"].as<std::vector<float>>();
        if (defaults.size() != 16) {
            throw std::runtime_error("joint_defaults must have 16 values: " + path);
        }
        for (int i = 0; i < 16; ++i) def.joint_defaults[i] = defaults[i];
    }

    if (root["vx_limit"]) def.vx_limit = root["vx_limit"].as<float>();
    if (root["vy_limit"]) def.vy_limit = root["vy_limit"].as<float>();
    if (root["wz_limit"]) def.wz_limit = root["wz_limit"].as<float>();

    if (root["attitude_guard"]) {
        def.attitude_guard_enabled = root["attitude_guard"].as<bool>();
    }
    if (root["posture_guard_delay_s"]) def.posture_guard_delay_s = root["posture_guard_delay_s"].as<float>();
    if (root["reared_gravity_x"]) def.reared_gravity_x = root["reared_gravity_x"].as<float>();
    if (root["max_roll_gravity_y"]) def.max_roll_gravity_y = root["max_roll_gravity_y"].as<float>();
    if (root["upright_guard"]) def.upright_guard_enabled = root["upright_guard"].as<bool>();
    if (root["lost_gravity_z"]) def.lost_gravity_z = root["lost_gravity_z"].as<float>();
    if (root["posture_violation_dwell_s"]) {
        def.posture_violation_dwell_s = root["posture_violation_dwell_s"].as<float>();
    }
    if (root["chain_reset_from"]) {
        def.chain_reset_from = root["chain_reset_from"].as<std::vector<std::string>>();
    }

    if (root["leg_action_scale"]) {
        auto scales = root["leg_action_scale"].as<std::vector<float>>();
        def.leg_action_scale = scales;
    }
    if (root["wheel_action_scale"]) {
        auto scales = root["wheel_action_scale"].as<std::vector<float>>();
        def.wheel_action_scale = scales;
    }
    if (root["clip_actions"]) def.clip_actions = root["clip_actions"].as<float>();
    if (root["has_wheel_post_processor"]) {
        def.has_wheel_post_processor = root["has_wheel_post_processor"].as<bool>();
    }

    def.limits = parseLimits(root["limits"]);

    // ---- B1: 自动链规则 ----
    if (root["auto_chain"]) {
        for (const auto& rule : root["auto_chain"]) {
            AutoChainRule r;
            r.condition_type = rule["condition"].as<std::string>();
            r.delay_seconds = rule["delay_seconds"].as<float>(0.0f);
            r.next_skill = rule["next_skill"].as<std::string>();
            r.forced = rule["forced"].as<bool>(false);
            // 刹车规则：触发后留在本技能、指令清零，轮稳后再切（A 工程 Brake）
            r.brake = rule["brake"].as<bool>(false);
            r.brake_wheel_dq = rule["brake_wheel_dq"].as<float>(0.5f);
            r.brake_dwell_s = rule["brake_dwell_s"].as<float>(0.3f);
            def.auto_chain_rules.push_back(r);
        }
    }

    // ---- B3: 复合准入门 ----
    if (root["admission_conditions"]) {
        for (const auto& cond : root["admission_conditions"]) {
            AdmissionCondition c;
            c.type = cond["type"].as<std::string>();
            c.threshold = cond["threshold"].as<float>(0.0f);
            c.dwell_seconds = cond["dwell_seconds"].as<float>(0.0f);
            c.threshold2 = cond["threshold2"].as<float>(0.0f);
            if (cond["ref"]) c.ref = cond["ref"].as<std::string>();
            def.admission_conditions.push_back(c);
        }
    }
    // 按来源技能覆盖的准入门
    if (root["admission_from"]) {
        for (const auto& by_src : root["admission_from"]) {
            auto& list = def.admission_from[by_src.first.as<std::string>()];
            for (const auto& cond : by_src.second) {
                AdmissionCondition c;
                c.type = cond["type"].as<std::string>();
                c.threshold = cond["threshold"].as<float>(0.0f);
                c.dwell_seconds = cond["dwell_seconds"].as<float>(0.0f);
                c.threshold2 = cond["threshold2"].as<float>(0.0f);
                if (cond["ref"]) c.ref = cond["ref"].as<std::string>();
                list.push_back(c);
            }
        }
    }

    // ---- N2: per-policy 关节映射 ----
    if (root["pol2cfg"]) {
        def.pol2cfg = root["pol2cfg"].as<std::vector<int>>();
    }

    // ---- N3: 逐轴缩放 ----
    if (root["leg_scale_per_axis"]) {
        def.leg_scale_per_axis = root["leg_scale_per_axis"].as<std::vector<float>>();
    }

    // ---- N4: masked action indices ----
    if (root["masked_action_indices"]) {
        def.masked_action_indices = root["masked_action_indices"].as<std::vector<int>>();
    }

    // ---- 1127 b14000 / land / glide 的合同常量（长度写错在装载期报错，不留到运行期）----
    const auto read_fixed = [&root, &path](const char* key, std::size_t n) {
        const auto values = root[key].as<std::vector<float>>();
        if (values.size() != n) {
            throw std::runtime_error(std::string(key) + " must have " + std::to_string(n) +
                                     " values: " + path);
        }
        return values;
    };
    if (root["leg_bias"]) def.leg_bias = read_fixed("leg_bias", 12);
    if (root["obs_q_reference"]) def.obs_q_reference = read_fixed("obs_q_reference", 16);
    if (root["task_in_body_wxyz"]) {
        const auto q = read_fixed("task_in_body_wxyz", 4);
        for (int i = 0; i < 4; ++i) def.task_in_body_wxyz[static_cast<std::size_t>(i)] = q[static_cast<std::size_t>(i)];
    }
    if (root["seed_history_from_entry"]) {
        def.seed_history_from_entry = root["seed_history_from_entry"].as<bool>();
    }
    if (root["front_raw_clip"]) def.front_raw_clip = root["front_raw_clip"].as<float>();
    if (root["landed_gravity_z"]) def.landed_gravity_z = root["landed_gravity_z"].as<float>();
    if (root["landed_dwell_frames"]) {
        def.landed_dwell_frames = root["landed_dwell_frames"].as<int>();
    }
    if (root["glide_wrapper"]) def.glide_wrapper = root["glide_wrapper"].as<bool>();

    // ---- B4: per-state 安全档 ----
    if (root["safety_profile"]) {
        def.has_safety_profile = true;
        def.safety_profile = parseLimits(root["safety_profile"]);
    }

    return def;
}

int loadSkillDirectory(const std::string& dir,
                       RoutedBackend& backend,
                       ActionSkillManager& manager,
                       const SkillLoadOptions& opts) {
    namespace fs = std::filesystem;
    if (!fs::exists(dir)) {
        throw std::runtime_error("skills directory not found: " + dir);
    }

    std::string models_dir = opts.models_dir;
    if (models_dir.empty()) {
        if (const char* env = std::getenv("AS2W_MODEL_DIR")) models_dir = env;
    }
    if (models_dir.empty()) models_dir = "src/inference/robots/as2w/models";

    std::map<std::string, As2wSkillDef> defs;
    std::map<std::string, std::shared_ptr<TapeBackend>> tapes;

    int count = 0;
    for (const auto& entry : fs::directory_iterator(dir)) {
        if (entry.path().extension() != ".yaml" && entry.path().extension() != ".yml") {
            continue;
        }
        As2wSkillDef def = loadSkillYaml(entry.path().string());
        std::shared_ptr<TapeBackend> tape;
        if (def.controller.empty()) {
            backend.policy().registerSkillDef(def);
        } else if (def.controller == "hold") {
            PoseHoldBackend::Config cfg;
            cfg.pose = def.joint_defaults;
            backend.addController(def.name, std::make_shared<PoseHoldBackend>(cfg));
        } else if (def.controller == "squat") {
            backend.addController(def.name, std::make_shared<SquatBackend>(SquatBackend::Config{}));
        } else if (def.controller == "freeze") {
            FreezeBackend::Config cfg;
            cfg.wheel_ramp_s = def.wheel_ramp_s;
            cfg.wheel_kd = def.wheel_kd_freeze;
            backend.addController(def.name, std::make_shared<FreezeBackend>(cfg));
        } else if (def.controller == "descend") {
            DescendBackend::Config cfg;
            for (int i = 0; i < as2w_interface::kLegJointCount; ++i) {
                cfg.stand_pose[static_cast<std::size_t>(i)] = def.joint_defaults[static_cast<std::size_t>(i)];
            }
            backend.addController(def.name, std::make_shared<DescendBackend>(cfg));
        } else {
            TapeBackend::Config cfg;
            cfg.csv_path = models_dir + "/" + def.tape_file;
            cfg.mapping = opts.mapping;
            tape = std::make_shared<TapeBackend>(cfg);
            backend.addController(def.name, tape);
            tapes[def.name] = tape;
        }
        // 同步注册状态机层的 SkillDef（状态机元数据子集）
        SkillDef smDef;
        smDef.name = def.name;
        smDef.type = def.type;
        smDef.allowed_from = def.allowed_from;
        smDef.transition_time = def.transition_time;
        smDef.transition_min_time = def.transition_min_time;
        smDef.transition_timeout = def.transition_timeout;
        smDef.max_duration = def.max_duration;
        smDef.next_on_complete = def.next_on_complete;
        smDef.require_normal_safety = def.require_normal_safety;
        smDef.limits = def.limits;
        smDef.auto_chain_rules = def.auto_chain_rules;
        smDef.admission_conditions = def.admission_conditions;
        smDef.admission_from = def.admission_from;
        smDef.pol2cfg = def.pol2cfg;
        smDef.leg_scale_per_axis = def.leg_scale_per_axis;
        smDef.masked_action_indices = def.masked_action_indices;
        smDef.joint_defaults = def.joint_defaults;
        smDef.attitude_guard_enabled = def.attitude_guard_enabled;
        smDef.posture_guard_delay_s = def.posture_guard_delay_s;
        smDef.reared_gravity_x = def.reared_gravity_x;
        smDef.max_roll_gravity_y = def.max_roll_gravity_y;
        smDef.upright_guard_enabled = def.upright_guard_enabled;
        smDef.lost_gravity_z = def.lost_gravity_z;
        smDef.posture_violation_dwell_s = def.posture_violation_dwell_s;
        smDef.chain_reset_from = def.chain_reset_from;
        // ---- 1127 语义：按键表、杆量映射、退站时长 ----
        smDef.on_key = def.on_key;
        smDef.stick_map = def.stick_map;
        smDef.vx_limit = def.vx_limit;
        smDef.vy_limit = def.vy_limit;
        smDef.wz_limit = def.wz_limit;
        smDef.stick_deadzone = def.stick_deadzone;
        smDef.stick_full = def.stick_full;
        smDef.vx_floor = def.vx_floor;
        smDef.cmd_accel = def.cmd_accel;
        smDef.cmd_decel = def.cmd_decel;
        smDef.retire_time = def.retire_time;
        if (tape) {
            // 磁带技能的准入姿态 = 磁带首帧（与磁带同坐标系，不手工抄写）
            const auto& first = tape->firstFrame();
            for (int i = 0; i < as2w_interface::kLegJointCount; ++i) {
                smDef.joint_defaults[static_cast<std::size_t>(i)] = first[static_cast<std::size_t>(i)];
            }
        }
        // 现场可调的计时上限（A 工程同名命令行参数）
        if (def.name == "stand" && opts.stand_hold_seconds >= 0.0f) {
            smDef.max_duration = opts.stand_hold_seconds;
        }
        if (def.name == "step" && opts.flatstep_cap_seconds >= 0.0f) {
            smDef.max_duration = opts.flatstep_cap_seconds;
        }
        // 现场可调的切换门限与包络（A 工程同名命令行参数）：
        //   --glide-exit-wheel-dq     滑行按 Y 的零速门
        //   --flatstep-exit-wheel-dq  踏步出口零速门（start 回站、B 起身共用）
        //   --flatstep-vx/vy/wz       踏步三轴包络
        const auto set_zero_speed = [](std::vector<AdmissionCondition>& conds, float thr) {
            for (auto& c : conds) {
                if (c.type == "zero_speed") c.threshold = thr;
            }
        };
        if (def.name == "land" && opts.glide_exit_wheel_dq >= 0.0f) {
            set_zero_speed(smDef.admission_conditions, opts.glide_exit_wheel_dq);
        }
        if (def.name == "return_stand" && opts.flatstep_exit_wheel_dq >= 0.0f) {
            set_zero_speed(smDef.admission_from["step"], opts.flatstep_exit_wheel_dq);
        }
        if (def.name == "rise" && opts.flatstep_exit_wheel_dq >= 0.0f) {
            set_zero_speed(smDef.admission_from["step"], opts.flatstep_exit_wheel_dq);
        }
        if (def.name == "step") {
            if (opts.flatstep_vx >= 0.0f) smDef.vx_limit = opts.flatstep_vx;
            if (opts.flatstep_vy >= 0.0f) smDef.vy_limit = opts.flatstep_vy;
            if (opts.flatstep_wz >= 0.0f) smDef.wz_limit = opts.flatstep_wz;
        }
        if (def.has_safety_profile) {
            smDef.has_safety_profile = true;
            smDef.safety_profile = def.safety_profile;
        }
        manager.registerSkill(smDef);
        defs[def.name] = def;
        ++count;
    }

    // 磁带末帧必须落在 next_on_complete 技能的保持姿态上（A 工程装载期同款断言）。
    // hip 系换算或保持姿态写错时在这里暴露，而不是实机上以 200 增益站成镜像姿态。
    for (const auto& item : tapes) {
        const std::string& next = defs[item.first].next_on_complete;
        const auto target = defs.find(next);
        if (target == defs.end() || target->second.controller != "hold") continue;
        const auto& last = item.second->lastFrame();
        for (int i = 0; i < as2w_interface::kLegJointCount; ++i) {
            const auto k = static_cast<std::size_t>(i);
            if (std::fabs(last[k] - target->second.joint_defaults[k]) > 0.02f) {
                throw std::runtime_error(
                    "tape '" + item.first + "' does not end on the hold pose of '" + next +
                    "' (joint " + std::to_string(i) + ": tape " + std::to_string(last[k]) +
                    " vs pose " + std::to_string(target->second.joint_defaults[k]) + ")");
            }
        }
    }
    return count;
}

}  // namespace as2w

// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// as2w RoutedBackend：按技能名把 ActionSkillManager 的后端调用路由到不同实现。
//
// 背景：ActionSkillManager 只持有单个 SkillPolicyBackend。策略技能（ONNX）走
// As2wPolicyBackend；非 ONNX 技能（起身磁带 / 定姿保持 / 增益混合）走各自的
// 过渡后端。此前过渡后端（transition_backends.hpp）只有定义、没有任何接线，
// 所以 A 键实际跑的是 rise63 策略而非 A 工程验证过的起身磁带。
//
// 路由规则：技能在 controller 表中 → 用对应后端；否则 → 策略后端。

#pragma once

#include <map>
#include <memory>
#include <string>

#include "action_skill_manager.hpp"
#include "core/skill_backend.hpp"

namespace as2w {

class RoutedBackend : public SkillPolicyBackend {
public:
    explicit RoutedBackend(std::shared_ptr<As2wPolicyBackend> policy) : policy_(std::move(policy)) {}

    // 为技能登记非 ONNX 后端
    void addController(const std::string& skill, std::shared_ptr<SkillPolicyBackend> backend) {
        controllers_[skill] = std::move(backend);
    }

    bool hasController(const std::string& skill) const { return controllers_.count(skill) != 0; }

    void reset(const std::string& skill) override { backend(skill)->reset(skill); }

    void resetWithEntry(const std::string& skill,
                        const as2w_interface::JointTargets& entry) override {
        backend(skill)->resetWithEntry(skill, entry);
    }

    as2w_interface::JointTargets step(
        const std::string& skill, const as2w_interface::JointSensors& sensors, const std::array<float, 3>& command) override {
        return backend(skill)->step(skill, sensors, command);
    }

    as2w_interface::JointTargets stepEx(
        const std::string& skill, const as2w_interface::JointSensors& sensors,
        const std::array<float, 3>& command, const BackendStepInfo& info) override {
        return backend(skill)->stepEx(skill, sensors, command, info);
    }

    bool finished(const std::string& skill) override { return backend(skill)->finished(skill); }

    As2wPolicyBackend& policy() { return *policy_; }

private:
    SkillPolicyBackend* backend(const std::string& skill) {
        const auto it = controllers_.find(skill);
        return it != controllers_.end() ? it->second.get() : static_cast<SkillPolicyBackend*>(policy_.get());
    }

    std::shared_ptr<As2wPolicyBackend> policy_;
    std::map<std::string, std::shared_ptr<SkillPolicyBackend>> controllers_;
};

}  // namespace as2w

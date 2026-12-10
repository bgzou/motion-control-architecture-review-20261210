// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// 实机替代 1127 所需的会话语义测试（对应 A 工程 as2w_publish.cpp 的状态与常量）：
//   1 滑行遥控失联 → 刹车：留在 glide、指令立即清零、策略照常；轮稳后回站；期间 Y → 趴下、
//     A → 回站（State::Brake / remote_timeout_requests_brake）
//   2 会话链上限：从四足站定按 B 起算（从踏步按 B 不起算）；到点滑行落地、起身下法、站定趴下；
//     处在没有兜底规则的技能里到点则作废（kChainAbsoluteCapSeconds）
//   3 姿态守卫的违规驻留：滑行 / 冻结 0.3 s、四轮站定 0.5 s；四轮站定用直立丢失判据
//   4 起身磁带途中按 Y：受理的下一拍切趴下（State::FixStand 内的 start_squat）
//   5 现场旋钮：零速门与踏步包络的命令行覆盖
//   6 电机 / 板卡告警位监视：连续越界门限、只记录模式、位变化日志
//   7 运行数据落盘：四个文件、列数、行数
//   8 会话选项的合法性
//   9 落地首帧合同：动作历史由切换前最后一拍目标播种（起身则清零）；起身 / 落地的控制器守卫配置
// 期望值从 A 工程常量独立推导。skills/ 目录：环境变量 AS2W_SKILLS_DIR 优先，否则编译期仓库根下的 skills/。

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include <onnxruntime_cxx_api.h>

#include "action_skill_manager.hpp"
#include "as2w_protection.hpp"
#include "as2w_run_log.hpp"
#include "as2w_session.hpp"
#include "core/policy_runner.hpp"
#include "core/routed_backend.hpp"
#include "core/skill_backend.hpp"
#include "core/skill_safety_wiring.hpp"
#include "core/skill_yaml_loader.hpp"
#include "core/transition_backends.hpp"
#include "safety/as2w_safety_monitor.hpp"

static int g_failures = 0;
#define CHECK(cond, name)                                     \
    do {                                                      \
        if (cond) {                                           \
            std::printf("PASS %s\n", name);                   \
        } else {                                              \
            std::printf("FAIL %s\n", name);                   \
            ++g_failures;                                     \
        }                                                     \
        std::fflush(stdout);                                  \
    } while (0)

using namespace as2w;
using as2w_interface::JointSensors;
using as2w_interface::JointTargets;

static std::string skillsDir() {
    if (const char* env = std::getenv("AS2W_SKILLS_DIR")) return env;
    return AS2W_TEST_REPO_ROOT "/skills";
}

class NullSensorSource : public SensorSource {
public:
    ObsSensors read() override { return ObsSensors{}; }
};

// 记录型桩：策略技能不走 ONNX，只记录每次步进的技能与指令，输出常值目标
class Recorder : public SkillPolicyBackend {
public:
    void reset(const std::string& skill) override { last_skill = skill; }
    void resetWithEntry(const std::string& skill, const JointTargets& entry) override {
        last_skill = skill;
        entry_q.clear();
        for (std::size_t i = 0; i < entry.size(); ++i) entry_q.push_back(entry[i].q);
    }
    JointTargets step(const std::string& skill, const JointSensors&,
                      const std::array<float, 3>& command) override {
        last_skill = skill;
        last_command = command;
        ++calls;
        JointTargets t{};
        for (std::size_t i = 0; i < t.size(); ++i) {
            t[i].q = 0.1f;
            t[i].kp = 25.0f;
            t[i].kd = 0.8f;
        }
        return t;
    }
    std::string last_skill;
    std::vector<float> entry_q;
    std::array<float, 3> last_command{0.0f, 0.0f, 0.0f};
    int calls = 0;
};

struct Rig {
    std::shared_ptr<Ort::Env> env;
    std::shared_ptr<PolicyRunner> runner;
    std::shared_ptr<As2wPolicyBackend> policy;
    std::shared_ptr<RoutedBackend> router;
    std::shared_ptr<ActionSkillManager> mgr;
    std::shared_ptr<SafetyMonitor> safety;
    std::shared_ptr<Recorder> recorder = std::make_shared<Recorder>();

    Rig() {
        env = std::make_shared<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "field_semantics_test");
        runner = std::make_shared<PolicyRunner>(env.get());
        policy = std::make_shared<As2wPolicyBackend>(runner, std::make_shared<NullSensorSource>());
        router = std::make_shared<RoutedBackend>(policy);
        mgr = std::make_shared<ActionSkillManager>(router);
        safety = std::make_shared<SafetyMonitor>();
        wireSkillSafetyProfiles(*mgr, *safety);
    }

    // 装载真实 skills/（磁带 CSV 取仓库内 models/，任意工作目录都可运行），并把四个策略技能改接记录桩
    void load(SkillLoadOptions opts = SkillLoadOptions{}) {
        if (opts.models_dir.empty()) opts.models_dir = AS2W_TEST_REPO_ROOT "/src/inference/robots/as2w/models";
        loadSkillDirectory(skillsDir(), *router, *mgr, opts);
        for (const char* name : {"glide", "rise", "land", "step"}) router->addController(name, recorder);
    }

    const SkillDef* def(const char* name) const { return mgr->findSkill(name); }
};

static void run(Rig& rig, const SkillTickContext& ctx, int ticks) {
    const SafetyVerdict normal{};
    for (int i = 0; i < ticks; ++i) rig.mgr->tick(ctx, normal);
}

// 四足站立的上下文：实测关节角 = stand 的保持姿态、直立、轮速 0、杆回中
static SkillTickContext standContext(const Rig& rig) {
    SkillTickContext ctx;
    ctx.dt = 0.02f;
    ctx.gravity = {0.0f, 0.0f, -1.0f};
    const SkillDef* stand = rig.def("stand");
    if (stand) {
        for (std::size_t i = 0; i < as2w_interface::kLegJointCount; ++i) {
            ctx.sensors.q[i] = stand->joint_defaults[i];
        }
    }
    return ctx;
}

// 直切进滑行（等价于起身站稳后的自动链），到 Active
static void enterGlide(Rig& rig, SkillTickContext& ctx) {
    rig.mgr->requestSwitch("glide", true);
    ctx.gravity = {-1.0f, 0.0f, 0.0f};  // 后仰站姿
    run(rig, ctx, 5);
}

static bool cmdZero(const std::array<float, 3>& c) {
    return std::fabs(c[0]) < 1e-6f && std::fabs(c[1]) < 1e-6f && std::fabs(c[2]) < 1e-6f;
}

static const as2w::AutoChainRule* chainRule(const SkillDef* d) {
    if (!d) return nullptr;
    for (const auto& r : d->auto_chain_rules) {
        if (r.condition_type == "chain_timeout") return &r;
    }
    return nullptr;
}

// ---- 1：刹车 ----

static void testBrake() {
    {
        Rig rig;
        rig.load();
        SkillTickContext ctx;
        ctx.dt = 0.02f;
        enterGlide(rig, ctx);
        CHECK(rig.mgr->currentSkill() == "glide" && rig.mgr->phase() == SkillPhase::Active,
              "brake_glide_active");
        ctx.sticks = {0.0f, 0.0f, 0.8f};  // LY 向前：vx 应为正
        for (int i = as2w_interface::kLegJointCount; i < as2w_interface::kJointCount; ++i) ctx.sensors.dq[i] = 3.0f;
        run(rig, ctx, 25);
        CHECK(rig.recorder->last_command[0] > 0.01f, "brake_glide_has_command_before_loss");

        // 遥控短暂失效 0.1 s（< 200 ms）：不刹车
        ctx.remote_valid = false;
        run(rig, ctx, 5);
        ctx.remote_valid = true;
        run(rig, ctx, 5);
        CHECK(!rig.mgr->braking() && rig.mgr->currentSkill() == "glide", "brake_short_loss_ignored");

        // 失效 ≥ 200 ms：刹车。仍在 glide，下一拍起指令立即清零（不是按减速率慢慢降）
        ctx.remote_valid = false;
        ctx.sticks = {0.0f, 0.0f, 0.0f};
        run(rig, ctx, 11);
        CHECK(rig.mgr->braking() && rig.mgr->currentSkill() == "glide", "brake_latched_inside_glide");
        run(rig, ctx, 1);
        CHECK(cmdZero(rig.recorder->last_command), "brake_command_zeroed");
        CHECK(rig.recorder->calls > 0 && rig.recorder->last_skill == "glide", "brake_policy_keeps_running");

        // 轮子还在转（3 rad/s > 0.5）：一直保持刹车
        run(rig, ctx, 60);
        CHECK(rig.mgr->braking() && rig.mgr->currentSkill() == "glide", "brake_holds_until_wheels_quiet");

        // 轮稳（≤ 0.5 rad/s 持续 0.3 s）→ 回站
        for (int i = as2w_interface::kLegJointCount; i < as2w_interface::kJointCount; ++i) ctx.sensors.dq[i] = 0.0f;
        run(rig, ctx, 20);
        CHECK(!rig.mgr->braking() && rig.mgr->currentSkill() == "return_stand", "brake_exit_to_return_stand");
    }
    {
        // 轮子本来就慢（原地平衡）时失联：仍要在刹车态至少停满 0.3 s（A 工程从进入刹车起算）
        Rig rig;
        rig.load();
        SkillTickContext ctx;
        ctx.dt = 0.02f;
        enterGlide(rig, ctx);
        ctx.remote_valid = false;
        run(rig, ctx, 11);
        CHECK(rig.mgr->braking() && rig.mgr->currentSkill() == "glide", "brake_latched_with_quiet_wheels");
        run(rig, ctx, 5);  // 0.1 s
        CHECK(rig.mgr->braking() && rig.mgr->currentSkill() == "glide", "brake_minimum_dwell_enforced");
        run(rig, ctx, 15);  // 累计 0.4 s
        CHECK(!rig.mgr->braking() && rig.mgr->currentSkill() == "return_stand", "brake_quiet_wheels_exit_after_dwell");
    }
    {
        // 刹车期间按 Y：轮稳后去趴下；START / B 忽略
        Rig rig;
        rig.load();
        SkillTickContext ctx;
        ctx.dt = 0.02f;
        enterGlide(rig, ctx);
        for (int i = as2w_interface::kLegJointCount; i < as2w_interface::kJointCount; ++i) ctx.sensors.dq[i] = 2.0f;
        ctx.remote_valid = false;
        run(rig, ctx, 11);
        CHECK(rig.mgr->braking(), "brake_y_prereq_braking");
        CHECK(rig.mgr->pressKey("Y").empty(), "brake_y_accepted");
        rig.mgr->setKeyLevel("Y", false);
        CHECK(rig.mgr->pressKey("START") == "ignored", "brake_start_ignored");
        run(rig, ctx, 30);
        CHECK(rig.mgr->currentSkill() == "glide", "brake_y_waits_for_wheels");
        for (int i = as2w_interface::kLegJointCount; i < as2w_interface::kJointCount; ++i) ctx.sensors.dq[i] = 0.0f;
        run(rig, ctx, 20);
        CHECK(rig.mgr->currentSkill() == "squat" && !rig.mgr->braking(), "brake_y_exits_to_squat");
    }
    {
        // 刹车期间按 A：目标仍是回站
        Rig rig;
        rig.load();
        SkillTickContext ctx;
        ctx.dt = 0.02f;
        enterGlide(rig, ctx);
        ctx.remote_valid = false;
        run(rig, ctx, 11);
        CHECK(rig.mgr->pressKey("A").empty(), "brake_a_accepted");
        rig.mgr->setKeyLevel("A", false);
        run(rig, ctx, 20);
        CHECK(rig.mgr->currentSkill() == "return_stand", "brake_a_exits_to_return_stand");
    }
}

// ---- 2：会话链上限 ----

static void testChainCap() {
    {
        // 起身中到点 → 下法
        Rig rig;
        rig.load();
        rig.mgr->setChainCap(1.0f);
        SkillTickContext ctx = standContext(rig);
        rig.mgr->requestSwitch("stand", true);
        run(rig, ctx, 60);  // 入站 ≥ 0.5 s（B 门的 hold_time）
        CHECK(rig.mgr->pressKey("B").empty(), "chain_b_accepted_from_stand");
        rig.mgr->setKeyLevel("B", false);
        ctx.gravity = {-1.0f, 0.0f, 0.0f};
        run(rig, ctx, 45);
        CHECK(rig.mgr->currentSkill() == "rise", "chain_rise_before_cap");
        run(rig, ctx, 10);  // 累计 1.1 s ≥ 1.0 s
        CHECK(rig.mgr->currentSkill() == "descend", "chain_cap_rise_to_descend");
    }
    {
        // 上限关闭：从站定按 B 不会一起算就触发；起身 2 s 后按原路进滑行
        Rig rig;
        rig.load();
        rig.mgr->setChainCap(0.0f);
        SkillTickContext ctx = standContext(rig);
        rig.mgr->requestSwitch("stand", true);
        run(rig, ctx, 60);
        CHECK(rig.mgr->pressKey("B").empty(), "chain_cap_off_b_accepted");
        rig.mgr->setKeyLevel("B", false);
        ctx.gravity = {-1.0f, 0.0f, 0.0f};
        run(rig, ctx, 130);
        CHECK(rig.mgr->currentSkill() == "glide", "chain_cap_off_takes_normal_path");
    }
    {
        // 从踏步按 B 不起算：同样 1.0 s 的上限，起身后 1.2 s 仍在起身
        Rig rig;
        rig.load();
        rig.mgr->setChainCap(1.0f);
        SkillTickContext ctx = standContext(rig);
        rig.mgr->requestSwitch("step", true);
        run(rig, ctx, 40);
        CHECK(rig.mgr->currentSkill() == "step", "chain_step_entered");
        CHECK(rig.mgr->pressKey("B").empty(), "chain_b_accepted_from_step");
        rig.mgr->setKeyLevel("B", false);
        ctx.gravity = {-1.0f, 0.0f, 0.0f};
        run(rig, ctx, 60);
        CHECK(rig.mgr->currentSkill() == "rise", "chain_from_step_not_armed");
    }
    {
        // 滑行中到点 → 受控落地（起身站稳 2 s 后进滑行，上限 4 s）
        Rig rig;
        rig.load();
        rig.mgr->setChainCap(4.0f);
        SkillTickContext ctx = standContext(rig);
        rig.mgr->requestSwitch("stand", true);
        run(rig, ctx, 60);
        rig.mgr->pressKey("B");
        rig.mgr->setKeyLevel("B", false);
        ctx.gravity = {-1.0f, 0.0f, 0.0f};
        run(rig, ctx, 130);
        CHECK(rig.mgr->currentSkill() == "glide", "chain_glide_entered_before_cap");
        run(rig, ctx, 80);  // 累计约 4.2 s
        CHECK(rig.mgr->currentSkill() == "land", "chain_cap_glide_to_land");
    }
    {
        // 到点时处在没有兜底规则的技能里（下法）：计时作废，之后回到站定不再补发
        Rig rig;
        rig.load();
        rig.mgr->setChainCap(5.0f);
        SkillTickContext ctx = standContext(rig);
        rig.mgr->requestSwitch("stand", true);
        run(rig, ctx, 60);
        rig.mgr->pressKey("B");
        rig.mgr->setKeyLevel("B", false);
        ctx.gravity = {-1.0f, 0.0f, 0.0f};
        run(rig, ctx, 20);   // 起身 0.4 s
        rig.mgr->pressKey("A");  // 下法（没有 chain_timeout 规则）
        rig.mgr->setKeyLevel("A", false);
        CHECK(rig.mgr->currentSkill() == "descend", "chain_descend_entered");
        run(rig, ctx, 420);  // 下法 6.5 s 兜底回站，途中上限 5 s 已到
        CHECK(rig.mgr->currentSkill() == "stand", "chain_back_to_stand_after_cap_elapsed_in_descend");
        run(rig, ctx, 60);
        CHECK(rig.mgr->currentSkill() == "stand", "chain_disarmed_in_skill_without_rule");
    }
    {
        // 站定中到点 → 趴下
        Rig rig;
        rig.load();
        rig.mgr->setChainCap(8.0f);
        SkillTickContext ctx = standContext(rig);
        rig.mgr->requestSwitch("stand", true);
        run(rig, ctx, 60);
        rig.mgr->pressKey("B");
        rig.mgr->setKeyLevel("B", false);
        ctx.gravity = {-1.0f, 0.0f, 0.0f};
        run(rig, ctx, 20);
        rig.mgr->pressKey("A");
        rig.mgr->setKeyLevel("A", false);
        run(rig, ctx, 330);  // 下法 6.5 s 兜底回站（约 8.2 s，上限 8 s 自按 B 起算 = 9.2 s）
        CHECK(rig.mgr->currentSkill() == "stand", "chain_stand_reached_before_cap");
        run(rig, ctx, 80);   // 越过上限
        CHECK(rig.mgr->currentSkill() == "squat", "chain_cap_stand_to_squat");
    }
    {
        // 其余技能的兜底去向（结构核对）
        Rig rig;
        rig.load();
        const as2w::AutoChainRule* r = chainRule(rig.def("land_hold"));
        CHECK(r && r->next_skill == "squat" && r->forced, "chain_rule_land_hold_to_squat");
        r = chainRule(rig.def("rear_hold"));
        CHECK(r && r->next_skill == "descend" && r->forced, "chain_rule_rear_hold_to_descend");
        r = chainRule(rig.def("glide"));
        CHECK(r && r->next_skill == "land" && r->forced, "chain_rule_glide_to_land");
        CHECK(chainRule(rig.def("step")) == nullptr, "chain_rule_absent_on_step");
        const SkillDef* rise = rig.def("rise");
        CHECK(rise && rise->chain_reset_from.size() == 1 && rise->chain_reset_from[0] == "stand",
              "chain_reset_only_from_stand");
    }
}

// ---- 3：姿态守卫的违规驻留 ----

// 姿态守卫测试用的监视器配置：停喂 / 断流门限与启动宽限都拉到远大于测试时长，只留姿态守卫在起作用
// （测试不走主循环的 consumeVerdict，启动宽限必须覆盖"尚未喂狗"的阶段）
static SafetyConfig guardConfig() {
    SafetyConfig cfg;
    cfg.tick_period = std::chrono::milliseconds(10);
    cfg.startup_grace = std::chrono::seconds(10);
    cfg.lowstate_timeout = std::chrono::seconds(10);
    cfg.mainloop_stall = std::chrono::seconds(10);
    return cfg;
}

// 挂只计数的钩子（钩子里不能再调监视器，否则派发钩子会无限递归），并喂一帧正常 LowState
static void armGuardMonitor(SafetyMonitor& monitor, std::atomic<int>& escalations) {
    SafetyHooks hooks;
    hooks.on_fallback_stand = [&escalations] { ++escalations; };
    hooks.on_soft_damp = [](float) {};
    monitor.setHooks(hooks);
    as2w_interface::LowStateSnapshot::Sample sample;
    sample.valid = true;
    sample.received = std::chrono::steady_clock::now();
    sample.frame.imu_state.quaternion = {1.0f, 0.0f, 0.0f, 0.0f};
    monitor.onLowState(sample);
}

static void testGuardDwell() {
    using namespace std::chrono;
    {
        // 滑行 / 冻结：gx > -0.45 或 |gy| > 0.65 须持续 0.3 s
        std::atomic<int> escalations{0};
        SafetyMonitor monitor(guardConfig());
        armGuardMonitor(monitor, escalations);
        AttitudeGuardConfig guard;
        guard.enabled = true;
        guard.reared_gravity_x = -0.45f;
        guard.max_roll_gravity_y = 0.65f;
        guard.violation_dwell_s = 0.3f;
        monitor.setAttitudeGuard(guard);
        monitor.setAttitudeForTest(-1.0f, 0.0f, 0.0f);
        monitor.start();
        std::this_thread::sleep_for(milliseconds(50));
        monitor.setAttitudeForTest(0.0f, 0.0f, -1.0f);  // 前倾：gx 越界
        std::this_thread::sleep_for(milliseconds(180));
        CHECK(escalations.load() == 0, "guard_reared_short_violation_ignored");
        std::this_thread::sleep_for(milliseconds(250));
        CHECK(escalations.load() == 1, "guard_reared_sustained_violation_escalates");
        monitor.stop();
    }
    {
        // 越界不到驻留时间就恢复：计时清零，不会累积触发
        std::atomic<int> escalations{0};
        SafetyMonitor monitor(guardConfig());
        armGuardMonitor(monitor, escalations);
        AttitudeGuardConfig guard;
        guard.enabled = true;
        guard.reared_gravity_x = -0.45f;
        guard.max_roll_gravity_y = 0.65f;
        guard.violation_dwell_s = 0.3f;
        monitor.setAttitudeGuard(guard);
        monitor.setAttitudeForTest(-1.0f, 0.0f, 0.0f);
        monitor.start();
        std::this_thread::sleep_for(milliseconds(50));
        for (int k = 0; k < 4; ++k) {
            monitor.setAttitudeForTest(0.0f, 0.0f, -1.0f);  // 越界 0.2 s
            std::this_thread::sleep_for(milliseconds(200));
            monitor.setAttitudeForTest(-1.0f, 0.0f, 0.0f);  // 恢复 0.1 s
            std::this_thread::sleep_for(milliseconds(100));
        }
        CHECK(escalations.load() == 0, "guard_violation_timer_resets_when_clear");
        monitor.stop();
    }
    {
        // 四轮站定：gz > 0.5（翻到背上）或 |gy| > 0.6 须持续 0.5 s；俯仰（gx）不参与
        std::atomic<int> escalations{0};
        SafetyMonitor monitor(guardConfig());
        armGuardMonitor(monitor, escalations);
        AttitudeGuardConfig guard;
        guard.enabled = true;
        guard.upright = true;
        guard.lost_gravity_z = 0.5f;
        guard.max_roll_gravity_y = 0.6f;
        guard.violation_dwell_s = 0.5f;
        monitor.setAttitudeGuard(guard);
        monitor.setAttitudeForTest(1.0f, 0.0f, 0.0f);  // 大幅前倾但没翻到背上：不违规
        monitor.start();
        std::this_thread::sleep_for(milliseconds(150));
        CHECK(escalations.load() == 0, "guard_upright_pitch_not_violation");
        monitor.setAttitudeForTest(0.0f, 0.0f, 0.6f);  // 翻到背上 0.3 s
        std::this_thread::sleep_for(milliseconds(300));
        CHECK(escalations.load() == 0, "guard_upright_short_violation_ignored");
        monitor.setAttitudeForTest(0.0f, 0.0f, -1.0f);
        std::this_thread::sleep_for(milliseconds(80));
        monitor.setAttitudeForTest(0.0f, 0.7f, -1.0f);  // 侧翻约 44°
        std::this_thread::sleep_for(milliseconds(340));
        CHECK(escalations.load() == 0, "guard_upright_roll_needs_full_dwell");
        std::this_thread::sleep_for(milliseconds(250));
        CHECK(escalations.load() == 1, "guard_upright_sustained_roll_escalates");
        monitor.stop();
    }
    {
        // 装载后的真实配置：滑行 / 冻结 0.3 s，四轮站定 0.5 s 且走直立丢失判据
        Rig rig;
        rig.load();
        const SkillDef* glide = rig.def("glide");
        CHECK(glide && glide->attitude_guard_enabled && !glide->upright_guard_enabled &&
                  std::fabs(glide->posture_violation_dwell_s - 0.3f) < 1e-6f,
              "guard_config_glide_dwell_0p3");
        const SkillDef* hold = rig.def("rear_hold");
        CHECK(hold && hold->attitude_guard_enabled && std::fabs(hold->posture_violation_dwell_s - 0.3f) < 1e-6f,
              "guard_config_rear_hold_dwell_0p3");
        const SkillDef* land_hold = rig.def("land_hold");
        CHECK(land_hold && land_hold->attitude_guard_enabled && land_hold->upright_guard_enabled &&
                  std::fabs(land_hold->lost_gravity_z - 0.5f) < 1e-6f &&
                  std::fabs(land_hold->max_roll_gravity_y - 0.6f) < 1e-6f &&
                  std::fabs(land_hold->posture_violation_dwell_s - 0.5f) < 1e-6f &&
                  std::fabs(land_hold->posture_guard_delay_s) < 1e-6f,
              "guard_config_land_hold_upright_dwell_0p5");
        // 起身（1127 b14000 控制器内的后仰守卫）：切入 1.2 s 后 gx ≤ -0.50 且 |gy| ≤ 0.60，越界一拍即动作
        const SkillDef* rise = rig.def("rise");
        CHECK(rise && rise->attitude_guard_enabled && !rise->upright_guard_enabled &&
                  std::fabs(rise->posture_guard_delay_s - 1.2f) < 1e-6f &&
                  std::fabs(rise->reared_gravity_x + 0.5f) < 1e-6f &&
                  std::fabs(rise->max_roll_gravity_y - 0.6f) < 1e-6f &&
                  std::fabs(rise->posture_violation_dwell_s) < 1e-6f,
              "guard_config_rise_reared_after_1p2s");
        // 落地（1127 land 控制器内的跌倒守卫）：gz > 0.5 或 |gy| > 0.60 持续 0.2 s，切入即生效
        const SkillDef* land = rig.def("land");
        CHECK(land && land->attitude_guard_enabled && land->upright_guard_enabled &&
                  std::fabs(land->lost_gravity_z - 0.5f) < 1e-6f &&
                  std::fabs(land->max_roll_gravity_y - 0.6f) < 1e-6f &&
                  std::fabs(land->posture_violation_dwell_s - 0.2f) < 1e-6f &&
                  std::fabs(land->posture_guard_delay_s) < 1e-6f,
              "guard_config_land_fall_dwell_0p2");
    }
    {
        // 起身守卫的豁免窗（接线后的真实配置）：切入后 1.2 s 内机体还没后仰（gx = 0）不动作，1.2 s 后动作
        using namespace std::chrono;
        Rig rig;
        rig.load();
        std::atomic<int> escalations{0};
        SafetyMonitor monitor(guardConfig());
        wireSkillSafetyProfiles(*rig.mgr, monitor);
        armGuardMonitor(monitor, escalations);
        rig.mgr->on_skill_armed("rise", *rig.def("rise"));
        monitor.setAttitudeForTest(0.0f, 0.0f, -1.0f);  // 四足站立：还没立起
        monitor.start();
        std::this_thread::sleep_for(milliseconds(1000));
        CHECK(escalations.load() == 0, "guard_rise_exempt_during_rise");
        std::this_thread::sleep_for(milliseconds(500));
        // 驻留 0 = 越界期间每个看门狗周期都派发一次钩子（执行层的紧急阻尼幂等）
        CHECK(escalations.load() >= 1, "guard_rise_reared_required_after_1p2s");
        monitor.stop();
    }
}

// ---- 9：落地首帧合同（历史由切换前最后一拍目标播种）----

static void testLandSeeding() {
    Rig rig;
    rig.load();
    JointTargets entry{};
    // 配置序 1 = FR hip = 策略轴 0：q = bias[0] + 0.25 × 3 → 历史 3
    entry[1].q = 0.187595397233963f + 0.25f * 3.0f;
    entry[15].dq = 10.0f;  // 配置序 15 = RR 脚轮 = 策略轴 14 → 历史 2
    entry[13].dq = 50.0f;  // 配置序 13 = FR 脚轮 = 策略轴 12 → 历史 10（前轮钳位留给首帧动作后处理）
    rig.policy->resetWithEntry("land", entry);
    const auto* rt = rig.policy->runtime("land");
    CHECK(rt && std::fabs(rt->effective_action[0] - 3.0f) < 1e-4f &&
              std::fabs(rt->effective_action[14] - 2.0f) < 1e-4f &&
              std::fabs(rt->effective_action[12] - 10.0f) < 1e-4f &&
              std::fabs(rt->effective_action[15]) < 1e-6f && !rt->landed && rt->tick == 0,
          "land_history_seeded_from_entry");
    // 起身没有首帧合同：历史清零
    rig.policy->resetWithEntry("rise", entry);
    const auto* rt_rise = rig.policy->runtime("rise");
    CHECK(rt_rise && rt_rise->effective_action[0] == 0.0f, "rise_history_zero_on_entry");
}

// ---- 4：起身途中 Y ----

static void testTapeY() {
    Rig rig;
    rig.load();
    const SkillDef* stand_up = rig.def("stand_up");
    CHECK(stand_up && stand_up->retire_time == 0.0f, "tape_y_stand_up_switches_immediately");
    if (!stand_up) return;
    SkillTickContext ctx;
    ctx.dt = 0.02f;
    ctx.gravity = {0.0f, 0.0f, -1.0f};
    for (std::size_t i = 0; i < as2w_interface::kLegJointCount; ++i) {
        ctx.sensors.q[i] = stand_up->joint_defaults[i];  // 趴姿
    }
    run(rig, ctx, 1);  // 准入门在受理时按最近一拍上下文评估
    CHECK(rig.mgr->pressKey("A").empty(), "tape_y_a_accepted_from_prone");
    rig.mgr->setKeyLevel("A", false);
    run(rig, ctx, 50);  // 磁带第 50 拍附近
    CHECK(rig.mgr->currentSkill() == "stand_up", "tape_y_in_tape");
    CHECK(rig.mgr->pressKey("B") == "ignored" && rig.mgr->pressKey("START") == "ignored",
          "tape_y_b_start_ignored");
    rig.mgr->setKeyLevel("B", false);
    rig.mgr->setKeyLevel("START", false);
    CHECK(rig.mgr->pressKey("Y").empty(), "tape_y_y_accepted");
    rig.mgr->setKeyLevel("Y", false);
    // 受理即切（retire_time 0）：没有 0.2 s 的退站等待
    CHECK(rig.mgr->currentSkill() == "squat", "tape_y_switches_without_retire_delay");
}

// ---- 5：现场旋钮 ----

static void testKnobs() {
    Rig rig;
    SkillLoadOptions opts;
    opts.glide_exit_wheel_dq = 1.2f;
    opts.flatstep_exit_wheel_dq = 0.4f;
    opts.flatstep_vx = 0.1f;
    opts.flatstep_vy = 0.0f;
    opts.flatstep_wz = 0.0f;
    rig.load(opts);
    const SkillDef* land = rig.def("land");
    bool land_ok = false;
    if (land) {
        for (const auto& c : land->admission_conditions) {
            if (c.type == "zero_speed") land_ok = std::fabs(c.threshold - 1.2f) < 1e-6f;
        }
    }
    CHECK(land_ok, "knob_glide_exit_wheel_dq");
    const SkillDef* ret = rig.def("return_stand");
    bool ret_ok = false;
    if (ret) {
        const auto it = ret->admission_from.find("step");
        if (it != ret->admission_from.end()) {
            for (const auto& c : it->second) {
                if (c.type == "zero_speed") ret_ok = std::fabs(c.threshold - 0.4f) < 1e-6f;
            }
        }
    }
    CHECK(ret_ok, "knob_flatstep_exit_wheel_dq_on_return_stand");
    const SkillDef* rise = rig.def("rise");
    bool rise_ok = false;
    if (rise) {
        const auto it = rise->admission_from.find("step");
        if (it != rise->admission_from.end()) {
            for (const auto& c : it->second) {
                if (c.type == "zero_speed") rise_ok = std::fabs(c.threshold - 0.4f) < 1e-6f;
            }
        }
    }
    CHECK(rise_ok, "knob_flatstep_exit_wheel_dq_on_rise");
    const SkillDef* step = rig.def("step");
    CHECK(step && std::fabs(step->vx_limit - 0.1f) < 1e-6f && step->vy_limit == 0.0f &&
              step->wz_limit == 0.0f,
          "knob_flatstep_envelope");
    // 不给旋钮：用 yaml 值
    Rig plain;
    plain.load();
    const SkillDef* land2 = plain.def("land");
    bool yaml_ok = false;
    if (land2) {
        for (const auto& c : land2->admission_conditions) {
            if (c.type == "zero_speed") yaml_ok = std::fabs(c.threshold - 2.0f) < 1e-6f;
        }
    }
    CHECK(yaml_ok, "knob_default_is_yaml_value");
}

// ---- 6：电机 / 板卡告警位监视 ----

static void testProtection() {
    const auto map = as2w_interface::makeR152MeasuredMapping();
    as2w_interface::LowState state{};
    std::vector<std::string> events;
    ProtectionConfig cfg;
    ProtectionMonitor monitor(cfg, map, [&](const std::string& line) { events.push_back(line); });
    std::string reason;
    as2w_interface::MainBoardState board{};
    board.value = {48.0f, 24.0f, 1.5f, 0.0f, 0.0f, 0.0f};
    CHECK(!monitor.update(state, &board, 0.0f, &reason), "protection_clean_state_no_stop");
    CHECK(monitor.boardSeen() && std::fabs(monitor.boardValues()[0] - 48.0f) < 1e-6f,
          "protection_board_values_captured");
    // 电机错误位：4 拍不停，第 5 拍停
    state.motor_state[map[3].slot].motorstate = 0x1;
    bool stopped = false;
    for (int i = 0; i < 4; ++i) stopped = monitor.update(state, &board, 0.02f * i, &reason);
    CHECK(!stopped, "protection_error_below_threshold");
    stopped = monitor.update(state, &board, 0.1f, &reason);
    CHECK(stopped && reason.find("motorstate=0x1") != std::string::npos, "protection_error_stops_at_5th_tick");
    CHECK(!monitor.update(state, &board, 0.12f, &reason), "protection_reports_once_per_fault");
    state.motor_state[map[3].slot].motorstate = 0;
    CHECK(!monitor.update(state, &board, 0.14f, &reason), "protection_recovers_when_cleared");
    // 再次越界可以再次触发
    state.motor_state[map[3].slot].motorstate = 0x1;
    for (int i = 0; i < 4; ++i) monitor.update(state, &board, 0.2f + 0.02f * i, &reason);
    CHECK(monitor.update(state, &board, 0.3f, &reason), "protection_rearms_after_recovery");
    state.motor_state[map[3].slot].motorstate = 0;
    monitor.update(state, &board, 0.32f, &reason);
    // 告警位：第 50 拍才停（比错误位宽容）
    state.motor_state[map[5].slot].reserve[3] = 0x2;
    stopped = false;
    for (int i = 0; i < 49; ++i) {
        if (monitor.update(state, &board, 0.4f + 0.02f * i, &reason)) { stopped = true; break; }
    }
    CHECK(!stopped, "protection_warning_below_threshold");
    stopped = monitor.update(state, &board, 2.0f, &reason);
    CHECK(stopped && reason.find("warning=0x2") != std::string::npos, "protection_warning_stops_at_50th_tick");
    state.motor_state[map[5].slot].reserve[3] = 0;
    monitor.update(state, &board, 2.02f, &reason);
    // 板卡状态字：bit12 计入错误；其他位只记录
    board.state[0] = 0x1;
    stopped = false;
    for (int i = 0; i < 10; ++i) {
        if (monitor.update(state, &board, 2.1f + 0.02f * i, &reason)) { stopped = true; break; }
    }
    CHECK(!stopped, "protection_board_unknown_bit_logged_only");
    board.state[0] = 1u << 12;
    for (int i = 0; i < 4; ++i) monitor.update(state, &board, 2.4f + 0.02f * i, &reason);
    stopped = monitor.update(state, &board, 2.5f, &reason);
    CHECK(stopped && monitor.boardState() == (1u << 12), "protection_board_estop_bit_stops");
    // 位变化都有日志
    std::size_t changes = 0;
    for (const auto& e : events) {
        if (e.find("PROTECT change") != std::string::npos) ++changes;
    }
    CHECK(changes >= 5, "protection_logs_every_change");
    // 只记录模式
    ProtectionConfig log_only;
    log_only.error_stop_ticks = 0;
    log_only.warning_stop_ticks = 0;
    ProtectionMonitor quiet(log_only, map, [](const std::string&) {});
    state.motor_state[map[3].slot].motorstate = 0x1;
    bool any = false;
    for (int i = 0; i < 100; ++i) any = quiet.update(state, &board, 3.0f + 0.02f * i, &reason) || any;
    CHECK(!any, "protection_log_only_mode_never_stops");
}

// ---- 7：运行数据落盘 ----

static std::size_t countColumns(const std::filesystem::path& p, long* rows) {
    std::ifstream f(p);
    std::string line;
    std::getline(f, line);
    std::size_t cols = 1;
    for (const char c : line) {
        if (c == ',') ++cols;
    }
    *rows = 0;
    while (std::getline(f, line)) ++*rows;
    return cols;
}

static void testRunLog() {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "as2w_runlog_test";
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    RunLog::Config cfg;
    cfg.dir = dir.string();
    cfg.state_stride = 10;
    std::string path;
    {
        RunLog log(cfg);
        CHECK(log.enabled() && std::filesystem::exists(log.path()), "runlog_creates_session_dir");
        path = log.path();
        as2w_interface::LowCmd cmd{};
        cmd.mode_machine = 2;
        for (int i = 0; i < 25; ++i) log.lowcmd(cmd);
        as2w_interface::LowState state{};
        for (int i = 0; i < 55; ++i) log.lowstate(state);
        JointTargets targets{};
        for (int k = 0; k < 7; ++k) log.policy("glide", "Active", true, {0.1f, 0.0f, 0.2f}, targets);
        log.event("[glide] → brake (remote_lost)");
    }  // 析构：关闭并落盘
    long rows = 0;
    CHECK(countColumns(path + "/lowcmd.csv", &rows) == 82 && rows == 25, "runlog_lowcmd_rows_and_columns");
    // 55 帧、每 10 帧一行：第 0、10、20、30、40、50 帧各一行
    CHECK(countColumns(path + "/lowstate.csv", &rows) == 58 && rows == 6, "runlog_lowstate_decimated");
    CHECK(countColumns(path + "/policy.csv", &rows) == 55 && rows == 7, "runlog_policy_rows_and_columns");
    std::ifstream events(path + "/events.log");
    std::string line;
    std::getline(events, line);
    CHECK(line.find("[glide] → brake (remote_lost)") != std::string::npos, "runlog_events_line");
    {
        RunLog off(RunLog::Config{});
        off.lowcmd(as2w_interface::LowCmd{});
        off.event("ignored");
        CHECK(!off.enabled() && off.path().empty(), "runlog_disabled_writes_nothing");
    }
    {
        // 全速率：每帧一行（定位振荡用）。各用例用不同的上级目录：会话目录名只有秒级分辨率
        RunLog::Config full;
        full.dir = (dir / "full").string();
        full.state_stride = 1;
        std::string full_path;
        {
            RunLog log(full);
            full_path = log.path();
            for (int i = 0; i < 55; ++i) log.lowstate(as2w_interface::LowState{});
        }
        CHECK(countColumns(full_path + "/lowstate.csv", &rows) == 58 && rows == 55, "runlog_lowstate_full_rate");
    }
    {
        // 周期落盘：文件不关、RunLog 不析构，过一个周期后磁盘上就该有全部数据
        RunLog::Config periodic;
        periodic.dir = (dir / "periodic").string();
        periodic.flush_interval_ms = 20;
        RunLog log(periodic);
        as2w_interface::LowCmd cmd{};
        for (int i = 0; i < 25; ++i) log.lowcmd(cmd);
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        CHECK(countColumns(log.path() + "/lowcmd.csv", &rows) == 82 && rows == 25, "runlog_periodic_flush_to_disk");
    }
    {
        // 关闭周期落盘 = 旧行为：数据留在 stdio 缓冲里，析构才写完。
        // 只写 2 行（约 0.9 KB）：glibc 对 setvbuf(nullptr, …, 256K) 实际只给 8 KB 缓冲，musl 才按请求给 256 KB，
        // 行数必须少于两种缓冲都能容纳的量，用例才与 libc 无关
        RunLog::Config buffered;
        buffered.dir = (dir / "buffered").string();
        buffered.flush_interval_ms = 0;
        std::string buffered_path;
        {
            RunLog log(buffered);
            buffered_path = log.path();
            for (int i = 0; i < 2; ++i) log.lowcmd(as2w_interface::LowCmd{});
            std::ifstream probe(buffered_path + "/lowcmd.csv");
            std::string first;
            std::getline(probe, first);
            CHECK(probe.peek() == std::char_traits<char>::eof(), "runlog_no_periodic_flush_keeps_buffering");
        }
        CHECK(countColumns(buffered_path + "/lowcmd.csv", &rows) == 82 && rows == 2, "runlog_buffered_flushed_on_close");
    }
    {
        // 非法配置在构造时拒绝，先于任何运动
        RunLog::Config bad;
        bad.dir = (dir / "bad").string();
        bad.state_stride = 0;
        bool threw = false;
        try {
            RunLog log(bad);
        } catch (const std::invalid_argument&) {
            threw = true;
        }
        CHECK(threw, "runlog_rejects_bad_stride");
    }
    std::filesystem::remove_all(dir, ec);
}

// ---- 8：会话选项 ----

static void testSessionOptions() {
    SessionOptions opt;
    CHECK(applySessionOption(opt, "glide-exit-wheel-dq", "1.2") && std::fabs(opt.load.glide_exit_wheel_dq - 1.2f) < 1e-6f,
          "session_option_glide_exit_wheel_dq");
    CHECK(applySessionOption(opt, "log-dir", "/tmp/x") && opt.log_dir == "/tmp/x", "session_option_log_dir");
    CHECK(!applySessionOption(opt, "bogus", "1"), "session_option_unknown_rejected");
    bool threw = false;
    try {
        applySessionOption(opt, "glide-exit-wheel-dq", "0");
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw, "session_option_zero_gate_rejected");
    threw = false;
    try {
        applySessionOption(opt, "flatstep-exit-wheel-dq", "6.5");
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw, "session_option_gate_above_ceiling_rejected");
    threw = false;
    try {
        applySessionOption(opt, "flatstep-vx", "-1");
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw, "session_option_negative_envelope_rejected");
    CHECK(std::fabs(opt.chain_cap_seconds - 900.0f) < 1e-6f, "session_option_default_chain_cap_900");
    // 日志抽样步长：严格整数、1 到 1000
    CHECK(opt.log_state_stride == 10 && applySessionOption(opt, "lowstate-stride", "1") && opt.log_state_stride == 1,
          "session_option_lowstate_stride_1");
    CHECK(applySessionOption(opt, "lowstate-stride", "1000") && opt.log_state_stride == 1000,
          "session_option_lowstate_stride_1000");
    for (const char* bad : {"0", "1001", "2.5", "abc"}) {
        threw = false;
        try {
            applySessionOption(opt, "lowstate-stride", bad);
        } catch (const std::invalid_argument&) {
            threw = true;
        }
        if (!threw) std::printf("  (not rejected: lowstate-stride %s)\n", bad);
        CHECK(threw, "session_option_lowstate_stride_rejected");
    }
    CHECK(opt.log_state_stride == 1000, "session_option_lowstate_stride_unchanged_by_bad_value");
}

int main() {
    try {
        testBrake();
        testChainCap();
        testGuardDwell();
        testTapeY();
        testKnobs();
        testProtection();
        testRunLog();
        testSessionOptions();
        testLandSeeding();
    } catch (const std::exception& e) {
        std::printf("FAIL exception: %s\n", e.what());
        ++g_failures;
    }
    std::printf("FIELD-SEMANTICS %s (%d fail)\n", g_failures == 0 ? "PASS" : "FAIL", g_failures);
    return g_failures == 0 ? 0 : 1;
}

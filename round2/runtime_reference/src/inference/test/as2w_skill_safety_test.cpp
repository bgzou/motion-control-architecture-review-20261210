// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// SafetyMonitor（Prompt 2 四类关键用例：断流/NaN/姿态超限/主循环停喂）+
// ActionSkillManager（Prompt 3：相位流转/插值连续/触发超时/非法路径拒绝/
// 排队吸收与过期/过渡超时强制）组合测试。
// ⚠️ "主循环停喂后看门狗线程仍触发软阻尼"为 SafetyMonitor 关键验收用例。
//
// 时序方法：相位推进用轮询等待（有界拍数）而非固定拍数假设——Arming/Transition/
// Retiring 的推进拍数随配置变化，固定假设脆弱。

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <thread>

#include "action_skill_manager.hpp"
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
    } while (0)

using namespace as2w;
using as2w_interface::JointSensors;
using as2w_interface::JointTargets;

// ---- SafetyMonitor 测试辅助 ----
struct HookRecorder {
    std::atomic<int> fallback_calls{0};
    std::atomic<int> softdamp_calls{0};
    std::atomic<int> stop_calls{0};
    std::atomic<float> last_kd{0.0f};

    SafetyHooks hooks() {
        SafetyHooks h;
        h.on_fallback_stand = [this]() { ++fallback_calls; };
        h.on_soft_damp = [this](float kd) {
            ++softdamp_calls;
            last_kd.store(kd);
        };
        h.on_stop = [this]() { ++stop_calls; };
        return h;
    }
};

static SafetyConfig fastConfig() {
    // 缩短时序常量（测逻辑；默认常量另有 A 工程锚点）
    SafetyConfig cfg;
    cfg.lowstate_timeout = std::chrono::milliseconds(80);
    cfg.tick_period = std::chrono::milliseconds(5);
    cfg.mainloop_stall = std::chrono::milliseconds(50);
    cfg.startup_grace = std::chrono::milliseconds(30);
    cfg.bad_frame_threshold = 3;
    cfg.posture_guard_delay_s = 0.05;
    return cfg;
}

static void feedLowState(SafetyMonitor& monitor) {
    as2w_interface::LowStateSnapshot::Sample sample;
    sample.valid = true;
    sample.received = std::chrono::steady_clock::now();
    sample.frame.imu_state.quaternion = {1.0f, 0.0f, 0.0f, 0.0f};
    monitor.onLowState(sample);
}

static void testSafetyMonitor() {
    // ---- 用例 1：断流 → 软阻尼 ----
    {
        HookRecorder rec;
        SafetyMonitor monitor(fastConfig());
        monitor.setHooks(rec.hooks());
        monitor.start();
        std::this_thread::sleep_for(std::chrono::milliseconds(150));
        CHECK(monitor.latestVerdict().level == DegradationLevel::SoftDamp,
              "safety_lowstate_stale_softdamp");
        CHECK(rec.softdamp_calls.load() > 0, "safety_stale_hook_fired");
        monitor.stop();
    }
    // ---- 用例 1b：喂流正常则不触发（姿态守卫默认关；主循环正常消费裁决） ----
    {
        HookRecorder rec;
        SafetyMonitor monitor(fastConfig());
        monitor.setHooks(rec.hooks());
        monitor.start();
        for (int i = 0; i < 30; ++i) {
            feedLowState(monitor);
            monitor.consumeVerdict();  // 主循环每周期消费裁决（喂狗）
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        CHECK(monitor.latestVerdict().level == DegradationLevel::Normal,
              "safety_fed_stays_normal");
        monitor.stop();
    }
    // ---- 用例 2：NaN 序列（连续 3 帧 → SoftDamp；帧级 send=false） ----
    {
        HookRecorder rec;
        SafetyMonitor monitor(fastConfig());
        monitor.setHooks(rec.hooks());
        JointSensors sensors{};
        JointTargets bad{};
        bad[0].q = std::nanf("");
        // 前两帧：帧级拒绝但未达阈值
        SafetyVerdict v1 = monitor.validateAction(bad, sensors);
        CHECK(!v1.send, "safety_nan_frame_rejected");
        monitor.validateAction(bad, sensors);
        // 第三帧：达到阈值 → SoftDamp
        SafetyVerdict v3 = monitor.validateAction(bad, sensors);
        CHECK(monitor.latestVerdict().level == DegradationLevel::SoftDamp,
              "safety_nan_streak_softdamp");
        CHECK(!v3.send, "safety_nan_softdamp_send_false");
        CHECK(rec.softdamp_calls.load() > 0, "safety_nan_hook_fired");
    }
    // ---- 用例 3：姿态超限（按技能启用守卫；喂流避免断流抢先降级） ----
    {
        HookRecorder rec;
        SafetyMonitor monitor(fastConfig());
        monitor.setHooks(rec.hooks());
        monitor.setAttitudeGuardEnabled(true);   // rise63 类技能切入时开启
        monitor.setAttitudeForTest(0.1f, 0.0f);  // X=0.1 > reared_gravity_x(-0.50)
        monitor.start();
        // 持续喂流（含姿态）+ 主循环正常消费——断流与停喂均不触发，仅姿态触发
        for (int i = 0; i < 25; ++i) {
            as2w_interface::LowStateSnapshot::Sample sample;
            sample.valid = true;
            sample.received = std::chrono::steady_clock::now();
            sample.frame.imu_state.quaternion = {1.0f, 0.0f, 0.0f, 0.0f};
            monitor.onLowState(sample);
            monitor.setAttitudeForTest(0.1f, 0.0f);  // 覆盖姿态（onLowState 会重算）
            monitor.consumeVerdict();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        CHECK(monitor.latestVerdict().level == DegradationLevel::FallbackStand,
              "safety_attitude_violation_fallback");
        CHECK(rec.fallback_calls.load() > 0, "safety_attitude_hook_fired");
        monitor.stop();
    }
    // ---- 用例 4（关键验收）：主循环停喂后看门狗仍触发软阻尼 ----
    {
        HookRecorder rec;
        SafetyMonitor monitor(fastConfig());
        monitor.setHooks(rec.hooks());
        feedLowState(monitor);  // 有流
        monitor.start();
        // 不调用 consumeVerdict（模拟主循环卡死）；等过宽限 + 停喂阈值
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        CHECK(monitor.latestVerdict().level == DegradationLevel::SoftDamp,
              "safety_mainloop_stall_softdamp");
        CHECK(rec.softdamp_calls.load() > 0, "safety_stall_softdamp_hook_fired");
        CHECK(!monitor.latestVerdict().send, "safety_stall_send_false");
        monitor.stop();
    }
    // ---- 用例 4b（阳性对照）：正常消费则不误报 ----
    {
        HookRecorder rec;
        SafetyMonitor monitor(fastConfig());
        monitor.setHooks(rec.hooks());
        feedLowState(monitor);
        monitor.start();
        for (int i = 0; i < 40; ++i) {
            feedLowState(monitor);
            monitor.consumeVerdict();  // 主循环正常喂狗
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        CHECK(monitor.latestVerdict().level == DegradationLevel::Normal,
              "safety_mainloop_fed_no_false_positive");
        monitor.stop();
    }
    // ---- 单向链与人工恢复 ----
    {
        SafetyMonitor monitor(fastConfig());
        monitor.requestFallbackStand("test");
        CHECK(monitor.latestVerdict().level == DegradationLevel::FallbackStand,
              "safety_manual_fallback");
        monitor.requestSoftDamp("test");
        CHECK(monitor.latestVerdict().level == DegradationLevel::SoftDamp,
              "safety_escalate_softdamp");
        monitor.requestStop("test");
        CHECK(monitor.latestVerdict().level == DegradationLevel::Stop &&
                  !monitor.latestVerdict().send,
              "safety_stop_level");
        monitor.requestReset();
        CHECK(monitor.latestVerdict().level == DegradationLevel::Normal,
              "safety_manual_reset");
    }
    // ---- 日志环形缓冲 ----
    {
        SafetyMonitor monitor(fastConfig());
        for (int i = 0; i < 15; ++i) {
            monitor.requestFallbackStand("log-" + std::to_string(i));
            monitor.requestReset();
        }
        const auto log = monitor.dumpLog(10);
        CHECK(log.size() == 10, "safety_log_dump_size");
    }
}

// ---- ActionSkillManager 测试辅助 ----
class StubBackend : public SkillPolicyBackend {
public:
    void reset(const std::string& skill) override {
        resets.push_back(skill);
        steps = 0;
    }
    JointTargets step(const std::string& skill, const JointSensors& sensors,
                      const std::array<float, 3>& command) override {
        (void)sensors;
        (void)command;
        JointTargets t{};
        // 站姿技能：常值 0.1；行走技能：随步数缓慢爬升（测插值连续性）
        if (skill == "walk") {
            const float v = 0.1f + 0.001f * static_cast<float>(steps);
            for (std::size_t i = 0; i < 16; ++i) t[i].q = v;
        } else {
            for (std::size_t i = 0; i < 16; ++i) t[i].q = 0.1f;
        }
        for (std::size_t i = 0; i < 12; ++i) {
            t[i].kp = 55.0f;
            t[i].kd = 2.0f;
        }
        ++steps;
        return t;
    }
    std::vector<std::string> resets;
    int steps = 0;
};

static SkillDef makeDef(const std::string& name, SkillType type,
                        std::vector<std::string> allowed = {}) {
    SkillDef def;
    def.name = name;
    def.type = type;
    def.allowed_from = std::move(allowed);
    def.transition_time = 0.2f;   // 10 拍 @ 50Hz（+ARMING 1 拍 + RETIRING 10 拍）
    def.transition_min_time = 0.2f;
    def.transition_timeout = 1.0f;
    def.max_duration = type == SkillType::Triggered ? 0.4f : 0.0f;
    def.next_on_complete = "stand";
    return def;
}

static SafetyVerdict normalVerdict() { return SafetyVerdict{}; }

// 轮询等待相位（有界拍数，避免固定拍数假设）
static bool waitForPhase(ActionSkillManager& mgr, SkillPhase phase, int max_ticks,
                         const SkillTickContext& ctx) {
    for (int i = 0; i < max_ticks; ++i) {
        if (mgr.phase() == phase) return true;
        mgr.tick(ctx, normalVerdict());
    }
    return mgr.phase() == phase;
}

static void testSkillManager() {
    SkillTickContext ctx;
    ctx.dt = 0.02f;

    // ---- 非法 allowed_from 拒绝（排队入口前置校验） ----
    {
        auto backend = std::make_shared<StubBackend>();
        ActionSkillManager mgr(backend);
        mgr.registerSkill(makeDef("stand", SkillType::Persistent));
        mgr.registerSkill(makeDef("walk", SkillType::Persistent, {"stand"}));
        mgr.registerSkill(makeDef("jump", SkillType::Triggered, {"stand"}));

        CHECK(mgr.requestSwitch("stand").empty(), "skill_switch_stand_ok");
        CHECK(waitForPhase(mgr, SkillPhase::Active, 60, ctx), "skill_stand_active");
        CHECK(mgr.requestSwitch("walk").empty(), "skill_walk_allowed_from_stand");
        CHECK(waitForPhase(mgr, SkillPhase::Active, 80, ctx), "skill_walk_active");
        CHECK(mgr.currentSkill() == "walk", "skill_walk_current");
        // walk Active 后：jump 的 allowed_from 只有 stand → 排队入口直接拒绝
        const std::string rejected = mgr.requestSwitch("jump");
        CHECK(!rejected.empty() && rejected.find("not allowed_from") != std::string::npos,
              "skill_illegal_allowed_from_rejected");
    }

    // ---- 排队切换：Running 中请求 → 退站 → 吸收；队列占用语义 ----
    {
        auto backend = std::make_shared<StubBackend>();
        ActionSkillManager mgr2(backend);
        mgr2.registerSkill(makeDef("stand", SkillType::Persistent));
        mgr2.registerSkill(makeDef("walk", SkillType::Persistent, {"stand"}));
        mgr2.requestSwitch("stand");
        CHECK(waitForPhase(mgr2, SkillPhase::Active, 60, ctx), "skill_queue_stand_active");
        // stand Active 中请求 walk → 受理（进队列，触发退站链）
        CHECK(mgr2.requestSwitch("walk").empty(), "skill_queue_accepted");
        CHECK(mgr2.pendingSwitch() == "walk", "skill_pending_visible");
        // 队列已被 walk 占用 → 再请求 stand 被拒（单队列语义）
        CHECK(!mgr2.requestSwitch("stand").empty(), "skill_queue_occupied_rejected");
        // 退站完成 → walk 吸收并激活
        CHECK(waitForPhase(mgr2, SkillPhase::Active, 200, ctx),
              "skill_queued_switch_absorbed");
        CHECK(mgr2.currentSkill() == "walk", "skill_queued_absorbed_to_walk");
    }

    // ---- 触发型超时迁移（max_duration → next_on_complete） ----
    {
        auto backend = std::make_shared<StubBackend>();
        ActionSkillManager mgr3(backend);
        mgr3.registerSkill(makeDef("stand", SkillType::Persistent));
        mgr3.registerSkill(makeDef("jump", SkillType::Triggered, {"stand"}));
        mgr3.requestSwitch("stand");
        CHECK(waitForPhase(mgr3, SkillPhase::Active, 60, ctx), "skill_stand_active_3");
        mgr3.requestSwitch("jump");
        CHECK(waitForPhase(mgr3, SkillPhase::Active, 80, ctx), "skill_jump_active");
        CHECK(mgr3.currentSkill() == "jump", "skill_jump_current");
        // jump max_duration=0.4s（20 拍）→ 超时自动回 stand
        int guard = 0;
        while (mgr3.currentSkill() != "stand" && guard++ < 200) {
            mgr3.tick(ctx, normalVerdict());
        }
        CHECK(mgr3.currentSkill() == "stand",
              "skill_triggered_timeout_next_on_complete");
    }

    // ---- 插值连续性：Transition 期间相邻帧差有界 ----
    {
        auto backend = std::make_shared<StubBackend>();
        ActionSkillManager mgr4(backend);
        mgr4.registerSkill(makeDef("stand", SkillType::Persistent));
        mgr4.registerSkill(makeDef("walk", SkillType::Persistent, {"stand"}));
        mgr4.requestSwitch("stand");
        waitForPhase(mgr4, SkillPhase::Active, 60, ctx);
        mgr4.requestSwitch("walk");
        float prev = 0.0f;
        float max_jump = 0.0f;
        for (int i = 0; i < 40; ++i) {
            const ChannelOutput out = mgr4.tick(ctx, normalVerdict());
            const float cur = out.q_des[0];
            if (i > 0) max_jump = std::max(max_jump, std::fabs(cur - prev));
            prev = cur;
        }
        CHECK(max_jump < 0.05f, "skill_transition_interpolation_continuous");
    }

    // ---- 过渡超时上限：时钟强制完成 ----
    {
        auto backend = std::make_shared<StubBackend>();
        ActionSkillManager mgr5(backend);
        SkillDef longdef = makeDef("stand", SkillType::Persistent);
        longdef.transition_time = 10.0f;   // 永不自然完成
        longdef.transition_timeout = 1.0f; // 1s 强制
        mgr5.registerSkill(longdef);
        mgr5.requestSwitch("stand");
        int guard = 0;
        while (mgr5.phase() != SkillPhase::Active && guard++ < 100) {
            mgr5.tick(ctx, normalVerdict());
        }
        CHECK(mgr5.phase() == SkillPhase::Active, "skill_transition_timeout_forced");
    }

    // ---- 降级锁与强制迁移权 ----
    {
        auto backend = std::make_shared<StubBackend>();
        ActionSkillManager mgr6(backend);
        mgr6.registerSkill(makeDef("stand", SkillType::Persistent));
        mgr6.registerSkill(makeDef("walk", SkillType::Persistent, {"stand"}));
        mgr6.requestSwitch("stand");
        waitForPhase(mgr6, SkillPhase::Active, 60, ctx);
        mgr6.requestSwitch("walk");
        waitForPhase(mgr6, SkillPhase::Active, 200, ctx);
        CHECK(mgr6.currentSkill() == "walk", "skill_degrade_walk_active");
        SafetyVerdict degraded;
        degraded.level = DegradationLevel::SoftDamp;
        degraded.send = false;
        mgr6.requestSwitch("walk");  // 先排队一条（walk→walk 已激活会拒，改排 stand）
        const std::string r = mgr6.requestSwitch("stand");
        CHECK(r.empty(), "skill_prequeue_stand");
        mgr6.tick(ctx, degraded);  // 降级 tick：清空队列
        CHECK(mgr6.pendingSwitch().empty(), "skill_degraded_clears_queue");
        CHECK(!mgr6.requestSwitch("walk").empty(), "skill_degraded_rejects_switch");
        CHECK(mgr6.forceTransition("stand").empty(),
              "skill_forced_transition_reaches_stand");
    }
}

int main() {
    testSafetyMonitor();
    testSkillManager();
    if (g_failures == 0) {
        std::printf("as2w_skill_safety_test: ALL PASS\n");
        return 0;
    }
    std::printf("as2w_skill_safety_test: %d FAILURES\n", g_failures);
    return 1;
}

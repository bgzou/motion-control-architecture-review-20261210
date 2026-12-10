// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// 站立路径测试（A 工程 FixStand / FixedStand 合同，as2w_publish.cpp）。
//
//   1. 磁带 hip 系按映射符号换算（基线映射 hip +1 → 与 CSV 原值相反）
//   2. TapeBackend 逐拍回放 = A 工程 State::FixStand 公式（实测姿态 25 拍线性混合、
//      增益全程 200/4、第 k 拍放第 k 帧、第 n 拍末帧后 finished）
//   3. PoseHoldBackend = FixedStand 合同（工厂站姿 200/4，轮 0/0.5）
//   4. 真实 skills/ 装载：磁带末帧必须落在 stand 保持姿态（hip 写反即拒绝装载）
//   5. 准入门：非趴姿不启动磁带（Idle 入队路径与退站路径都覆盖）
//   6. 状态机：技能间切入不直出首帧；Idle 切入的混合起点是实测姿态
//   7. SafetyMonitor 站立档：PD 不查、PD 带 kd 项、warn 直接软阻尼、切档复位跳变基准、
//      姿态守卫整组切换
//   8. 接线：切入即切档；钩子在 state_mutex_ 之外触发（钩子内重入监视器锁不自锁）
//
// 期望值一律从 CSV 原值按 A 工程规则独立推导，不复用被测代码的换算。
// 运行目录须为仓库根（ctest 已设置）：读取 skills/*.yaml 与磁带 CSV。

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "action_skill_manager.hpp"
#include "as2w_interface/mapping.hpp"
#include "core/policy_runner.hpp"
#include "core/routed_backend.hpp"
#include "core/skill_backend.hpp"
#include "core/skill_safety_wiring.hpp"
#include "core/skill_yaml_loader.hpp"
#include "core/tape_player.hpp"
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
    } while (0)

using namespace as2w;
using as2w_interface::JointSensors;
using as2w_interface::JointTargets;
using as2w_interface::kJointCount;
using as2w_interface::kLegJointCount;
using LegFrame = std::array<float, kLegJointCount>;
using Frames = std::vector<LegFrame>;

static const char* kSkillsDir = "skills";
static const char* kTapeCsv =
    "src/inference/robots/as2w/models/factorystand/stand_trajectory_official.csv";
constexpr int kTapeFrames = 131;  // A 工程 FixStand：131 帧 @50Hz
constexpr int kBlendTicks = 25;   // A 工程 blend_ticks：0.5s 实测姿态混合

static bool near(float a, float b, float tol = 1e-5f) {
    return std::fabs(a - b) <= tol;
}

static SafetyVerdict normalVerdict() { return SafetyVerdict{}; }

// 读 CSV 原值（不做任何 hip 换算），作为独立基准
static Frames readRawTape(const std::string& path) {
    Frames out;
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        if (line.empty() || line[0] == '#') continue;
        LegFrame row{};
        std::size_t n = 0;
        std::stringstream cells(line);
        std::string cell;
        while (std::getline(cells, cell, ',') && n < kLegJointCount) {
            row[n++] = std::stof(cell);
        }
        if (n != kLegJointCount) break;
        out.push_back(row);
    }
    return out;
}

// 本仓库坐标（基线映射 hip 符号 +1）：hip 取负，其余原值（A 工程 pose_in_map_frame 规则）
static LegFrame inRepoFrame(const Frames& raw, int k) {
    LegFrame f = raw[static_cast<std::size_t>(std::clamp(k, 0, kTapeFrames - 1))];
    for (int i = 0; i < 4; ++i) f[static_cast<std::size_t>(i)] = -f[static_cast<std::size_t>(i)];
    return f;
}

// A 工程 State::FixStand 第 tick 拍的腿目标（start = 按键时刻实测姿态）：
// q = start + min(1, tick/25) * (tape[min(tick, n-1)] - start)
static LegFrame aFixStandTarget(const Frames& raw, const LegFrame& start, int tick) {
    const LegFrame frame = inRepoFrame(raw, tick);
    const float a = std::min(1.0f, static_cast<float>(tick) / static_cast<float>(kBlendTicks));
    LegFrame out{};
    for (int i = 0; i < kLegJointCount; ++i) {
        const auto j = static_cast<std::size_t>(i);
        out[j] = start[j] + a * (frame[j] - start[j]);
    }
    return out;
}

static void setLegs(JointSensors& s, const LegFrame& q) {
    s = JointSensors{};
    for (int i = 0; i < kLegJointCount; ++i) {
        s.q[static_cast<std::size_t>(i)] = q[static_cast<std::size_t>(i)];
    }
}

static JointTargets makeTargets(const ChannelOutput& out) {
    JointTargets t{};
    for (int i = 0; i < kJointCount; ++i) {
        const auto j = static_cast<std::size_t>(i);
        t[j].q = out.q_des[j];
        t[j].dq = out.dq_des[j];
        t[j].kp = out.kp[j];
        t[j].kd = out.kd[j];
        t[j].tau = out.tau_ff[j];
    }
    return t;
}

// ---- 1/2/3：磁带换算、逐拍回放、保持合同 ----

static void testTapeAndHold() {
    const Frames raw = readRawTape(kTapeCsv);
    CHECK(raw.size() == static_cast<std::size_t>(kTapeFrames), "tape_raw_has_131_frames");
    if (raw.size() != static_cast<std::size_t>(kTapeFrames)) return;

    // hip 系换算：基线映射（hip +1）→ hip 与 CSV 相反；hip -1 的映射 → 原值
    const auto base = as2w_interface::makeR152MeasuredMapping();
    TapePlayer plus(kTapeCsv, base);
    bool plus_ok = true;
    for (int i = 0; i < kLegJointCount; ++i) {
        const auto j = static_cast<std::size_t>(i);
        const float expect = i < 4 ? -raw[0][j] : raw[0][j];
        if (!near(plus.first_frame()[j], expect)) plus_ok = false;
    }
    CHECK(plus_ok, "tape_hip_negated_under_baseline_mapping");
    // 末帧 = DDS 侧工厂站姿：FL/RL hip -0.15、FR/RR +0.15（A 工程 FACTORY-STAND audit）
    const auto& last = plus.last_frame();
    CHECK(near(last[0], -0.15f, 0.02f) && near(last[1], 0.15f, 0.02f) &&
              near(last[2], -0.15f, 0.02f) && near(last[3], 0.15f, 0.02f) &&
              near(last[4], 0.60f, 0.02f) && near(last[8], -1.20f, 0.02f),
          "tape_ends_on_factory_stand_in_dds_frame");
    auto flip = base;
    for (int i = 0; i < 4; ++i) flip[static_cast<std::size_t>(i)].sign = -1.0f;
    TapePlayer minus(kTapeCsv, flip);
    CHECK(near(minus.first_frame()[0], raw[0][0]) && near(minus.last_frame()[1], raw.back()[1]),
          "tape_identity_under_hipsign_neg1_mapping");

    // 逐拍回放 = A 工程公式（起点故意偏离磁带首帧，混合必须有作用）
    TapeBackend::Config cfg;
    cfg.csv_path = kTapeCsv;  // 缺省映射 = 基线
    TapeBackend tape(cfg);
    LegFrame start{};
    for (int i = 0; i < kLegJointCount; ++i) {
        start[static_cast<std::size_t>(i)] = -0.3f + 0.07f * static_cast<float>(i);
    }
    JointSensors s{};
    setLegs(s, start);
    tape.reset("stand_up");
    bool seq_ok = true, gains_ok = true, fin_ok = true, blend_matters = false;
    for (int k = 1; k <= kTapeFrames; ++k) {
        const JointTargets t = tape.step("stand_up", s, {0.0f, 0.0f, 0.0f});
        const LegFrame expect = aFixStandTarget(raw, start, k);
        for (int i = 0; i < kLegJointCount; ++i) {
            const auto j = static_cast<std::size_t>(i);
            if (!near(t[j].q, expect[j], 1e-4f)) seq_ok = false;
            if (t[j].kp != 200.0f || t[j].kd != 4.0f || t[j].dq != 0.0f) gains_ok = false;
        }
        for (int i = kLegJointCount; i < kJointCount; ++i) {
            const auto j = static_cast<std::size_t>(i);
            if (t[j].kp != 0.0f || t[j].kd != 0.5f || t[j].dq != 0.0f || t[j].q != 0.0f) {
                gains_ok = false;
            }
        }
        if (tape.finished("stand_up") != (k == kTapeFrames)) fin_ok = false;
        if (k == 1) blend_matters = near(t[4].q, start[4], 0.05f);
    }
    CHECK(seq_ok, "tape_backend_matches_a_fixstand_tick_by_tick");
    CHECK(gains_ok, "tape_backend_gains_200_4_wheels_0_0p5");
    CHECK(fin_ok, "tape_backend_finished_on_tick_n");
    CHECK(blend_matters, "tape_backend_first_tick_near_measured_pose");
    // 混合结束后 = 纯磁带帧；播完继续 step 保持末帧
    tape.reset("stand_up");
    for (int k = 1; k <= 26; ++k) (void)tape.step("stand_up", s, {0.0f, 0.0f, 0.0f});
    const JointTargets at27 = tape.step("stand_up", s, {0.0f, 0.0f, 0.0f});
    CHECK(near(at27[4].q, inRepoFrame(raw, 27)[4], 1e-4f), "tape_backend_unblended_after_25_ticks");
    for (int k = 28; k <= kTapeFrames + 5; ++k) (void)tape.step("stand_up", s, {0.0f, 0.0f, 0.0f});
    const JointTargets held = tape.step("stand_up", s, {0.0f, 0.0f, 0.0f});
    CHECK(near(held[4].q, inRepoFrame(raw, kTapeFrames - 1)[4], 1e-4f) && held[4].kp == 200.0f,
          "tape_backend_holds_last_frame_after_finish");

    // 保持合同
    PoseHoldBackend::Config hcfg;
    for (int i = 0; i < 4; ++i) {
        hcfg.pose[static_cast<std::size_t>(i)] = i % 2 == 0 ? -0.15f : 0.15f;
    }
    for (int i = 4; i < 8; ++i) hcfg.pose[static_cast<std::size_t>(i)] = 0.60f;
    for (int i = 8; i < 12; ++i) hcfg.pose[static_cast<std::size_t>(i)] = -1.20f;
    PoseHoldBackend holdBackend(hcfg);
    const JointTargets h = holdBackend.step("stand", s, {0.0f, 0.0f, 0.0f});
    bool hold_ok = true;
    for (int i = 0; i < kLegJointCount; ++i) {
        const auto j = static_cast<std::size_t>(i);
        if (!near(h[j].q, hcfg.pose[j]) || h[j].kp != 200.0f || h[j].kd != 4.0f ||
            h[j].dq != 0.0f || h[j].tau != 0.0f) {
            hold_ok = false;
        }
    }
    for (int i = kLegJointCount; i < kJointCount; ++i) {
        const auto j = static_cast<std::size_t>(i);
        if (h[j].q != 0.0f || h[j].dq != 0.0f || h[j].kp != 0.0f || h[j].kd != 0.5f) hold_ok = false;
    }
    CHECK(hold_ok, "pose_hold_factory_stand_contract");
}

// ---- 装载 + 状态机 + 安全档 的组合夹具 ----

class NullSensorSource : public SensorSource {
public:
    ObsSensors read() override { return ObsSensors{}; }
};

struct Rig {
    std::shared_ptr<Ort::Env> env;
    std::shared_ptr<PolicyRunner> runner;
    std::shared_ptr<As2wPolicyBackend> policy;
    std::shared_ptr<RoutedBackend> router;
    std::shared_ptr<ActionSkillManager> mgr;
    std::shared_ptr<SafetyMonitor> safety;

    Rig() {
        env = std::make_shared<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "stand_path_test");
        runner = std::make_shared<PolicyRunner>(env.get());
        policy = std::make_shared<As2wPolicyBackend>(runner, std::make_shared<NullSensorSource>());
        router = std::make_shared<RoutedBackend>(policy);
        mgr = std::make_shared<ActionSkillManager>(router);
        safety = std::make_shared<SafetyMonitor>();
        wireSkillSafetyProfiles(*mgr, *safety);
    }
};

// 把 skills/ 拷到临时目录并改写 stand.yaml，返回装载错误信息（"(no error)" = 未拒绝）
static std::string tryLoadModifiedStand(const std::string& from, const std::string& to);

// ---- 4：真实 skills/ 装载 ----

static void testLoader() {
    {
        Rig rig;
        int loaded = 0;
        std::string err;
        try {
            loaded = loadSkillDirectory(kSkillsDir, *rig.router, *rig.mgr);
        } catch (const std::exception& e) {
            err = e.what();
        }
        CHECK(err.empty() && loaded >= 9, "loader_real_skills_dir_loads");
        if (!err.empty()) {
            std::printf("  loader error: %s\n", err.c_str());
            return;
        }
        CHECK(rig.router->hasController("stand_up") && rig.router->hasController("stand"),
              "loader_routes_tape_and_hold_controllers");
        CHECK(!rig.router->hasController("step") && rig.mgr->hasSkill("step"),
              "loader_keeps_policy_skills_on_policy_backend");
    }
    // 把 stand.yaml 的 hip 写反（A 的历史帧数值）：磁带末帧不再落在保持姿态上，拒绝装载
    const std::string mirrored = tryLoadModifiedStand(
        "[-0.15, 0.15, -0.15, 0.15, 0.60", "[0.15, -0.15, 0.15, -0.15, 0.60");
    CHECK(mirrored.find("does not end on the hold pose") != std::string::npos,
          "loader_rejects_mirrored_hold_pose");
    const std::string badctl = tryLoadModifiedStand("controller: hold", "controller: foo");
    CHECK(badctl.find("unknown controller") != std::string::npos,
          "loader_rejects_unknown_controller");
}

// ---- 5：准入门 ----

static void testStandUpAdmission(const Frames& raw) {
    Rig rig;
    loadSkillDirectory(kSkillsDir, *rig.router, *rig.mgr);

    // 趴姿 = 磁带首帧；站姿 = 磁带末帧（≈ stand 的保持姿态）
    const LegFrame prone = inRepoFrame(raw, 0);
    const LegFrame upright = inRepoFrame(raw, kTapeFrames - 1);

    SkillTickContext ctx;
    ctx.dt = 0.02f;

    // Idle 下按 A 且姿态是站姿：受理时即过准入门，被推迟（deferred），状态不变、无排队
    setLegs(ctx.sensors, upright);
    rig.mgr->tick(ctx, normalVerdict());  // 先喂一拍，让状态机拿到传感器上下文
    const std::string r_up = rig.mgr->requestSwitch("stand_up");
    CHECK(r_up.rfind("deferred:", 0) == 0, "standup_request_deferred_from_idle");
    CHECK(rig.mgr->pendingSwitch().empty(), "standup_not_queued");
    bool no_start = true;
    for (int i = 0; i < 20; ++i) {
        const ChannelOutput out = rig.mgr->tick(ctx, normalVerdict());
        if (rig.mgr->phase() != SkillPhase::Idle || out.mask.any()) no_start = false;
    }
    CHECK(no_start, "standup_not_started_when_not_prone");

    // 已在 stand（Active）时按 A：站姿不满足准入门 → 同样被推迟，保持输出不变
    rig.mgr->requestSwitch("stand");
    int guard = 0;
    while (rig.mgr->phase() != SkillPhase::Active && guard++ < 200) {
        rig.mgr->tick(ctx, normalVerdict());
    }
    CHECK(rig.mgr->phase() == SkillPhase::Active, "stand_active_before_pressing_a");
    rig.mgr->tick(ctx, normalVerdict());
    CHECK(rig.mgr->requestSwitch("stand_up").rfind("deferred:", 0) == 0,
          "standup_request_while_standing_deferred");
    bool hold_kept = true;
    for (int i = 0; i < 40; ++i) {
        const ChannelOutput out = rig.mgr->tick(ctx, normalVerdict());
        if (rig.mgr->currentSkill() != "stand" || !rig.mgr->pendingSwitch().empty()) {
            hold_kept = false;
        }
        for (int j = 0; j < kLegJointCount; ++j) {
            const auto k = static_cast<std::size_t>(j);
            if (!near(out.q_des[k], upright[k], 0.01f)) hold_kept = false;
        }
    }
    CHECK(hold_kept, "standup_blocked_while_standing");

    // 姿态回到趴姿：受理，磁带第 1 拍从实测趴姿起步
    setLegs(ctx.sensors, prone);
    rig.mgr->tick(ctx, normalVerdict());  // 让状态机看到趴姿
    CHECK(rig.mgr->requestSwitch("stand_up").empty(), "standup_starts_once_prone");
    rig.mgr->tick(ctx, normalVerdict());  // 技能间切入：Arming 拍保持上一拍输出
    const ChannelOutput t1 = rig.mgr->tick(ctx, normalVerdict());  // Transition（不混合）：磁带第 1 拍
    const LegFrame expect1 = aFixStandTarget(raw, prone, 1);
    bool first_ok = true;
    for (int i = 0; i < kLegJointCount; ++i) {
        const auto j = static_cast<std::size_t>(i);
        if (!near(t1.q_des[j], expect1[j], 1e-4f)) first_ok = false;
    }
    CHECK(first_ok, "standup_first_output_is_a_fixstand_tick1");

    // 站立档已切到：PD 不查、warn 直接软阻尼、跳变带为磁带推导值
    const FieldSafetyProfile p = rig.safety->activeProfile();
    CHECK(!p.check_pd && p.warn_to_soft_damp && near(p.leg_step_hard, 0.19f),
          "stand_profile_active_during_stand_up");
}

// Idle 切入 → 磁带 131 拍 → 自动进 stand：全程与 A 工程逐拍一致，且不触发站立档
static void testStandUpFullRun(const Frames& raw) {
    Rig rig;
    loadSkillDirectory(kSkillsDir, *rig.router, *rig.mgr);
    // 按键时刻姿态与趴姿有差异（仍在准入门 0.5 rad 之内），混合必须有作用
    LegFrame start = inRepoFrame(raw, 0);
    for (int i = 0; i < kLegJointCount; ++i) start[static_cast<std::size_t>(i)] += 0.3f;

    SkillTickContext ctx;
    ctx.dt = 0.02f;
    setLegs(ctx.sensors, start);
    rig.mgr->tick(ctx, normalVerdict());  // 先喂一拍（准入门在受理时评估传感器上下文）
    CHECK(rig.mgr->requestSwitch("stand_up").empty(), "fullrun_request_ok");

    bool seq_ok = true, gains_ok = true, skill_ok = true, safety_ok = true;
    for (int k = 1; k <= kTapeFrames; ++k) {
        const ChannelOutput out = rig.mgr->tick(ctx, normalVerdict());  // k=1：Arming 即磁带第 1 拍
        const LegFrame expect = aFixStandTarget(raw, start, k);
        for (int i = 0; i < kLegJointCount; ++i) {
            const auto j = static_cast<std::size_t>(i);
            if (!near(out.q_des[j], expect[j], 1e-4f)) seq_ok = false;
            if (out.kp[j] != 200.0f || out.kd[j] != 4.0f) gains_ok = false;
        }
        if (k < kTapeFrames && rig.mgr->currentSkill() != "stand_up") skill_ok = false;
        // 静止的传感器 + 已验证的磁带不应触发站立档
        rig.safety->validateAction(makeTargets(out), ctx.sensors);
        if (rig.safety->latestVerdict().level != DegradationLevel::Normal) safety_ok = false;
    }
    CHECK(seq_ok, "fullrun_matches_a_fixstand_all_131_ticks");
    CHECK(gains_ok, "fullrun_leg_gains_200_4");
    CHECK(skill_ok, "fullrun_tape_not_cut_short");
    CHECK(safety_ok, "fullrun_stand_profile_not_tripped_by_validated_tape");

    // 第 131 拍后自动进 stand：保持标称工厂站姿 200/4（磁带末帧与标称差 < 0.02 rad，
    // A 工程装载期同款容差）。每拍照常过 SafetyMonitor（真实主循环如此）
    const bool landed_stand = rig.mgr->currentSkill() == "stand";
    LegFrame nominal{};
    for (int i = 0; i < 4; ++i) nominal[static_cast<std::size_t>(i)] = i % 2 == 0 ? -0.15f : 0.15f;
    for (int i = 4; i < 8; ++i) nominal[static_cast<std::size_t>(i)] = 0.60f;
    for (int i = 8; i < 12; ++i) nominal[static_cast<std::size_t>(i)] = -1.20f;
    bool hold_ok = landed_stand;
    ChannelOutput held{};
    for (int i = 0; i < 32; ++i) {
        held = rig.mgr->tick(ctx, normalVerdict());
        rig.safety->validateAction(makeTargets(held), ctx.sensors);
    }
    for (int i = 0; i < kLegJointCount; ++i) {
        const auto j = static_cast<std::size_t>(i);
        if (!near(held.q_des[j], nominal[j]) || held.kp[j] != 200.0f || held.kd[j] != 4.0f) {
            hold_ok = false;
        }
        if (!near(inRepoFrame(raw, kTapeFrames - 1)[j], nominal[j], 0.02f)) hold_ok = false;
    }
    CHECK(hold_ok && rig.mgr->currentSkill() == "stand" &&
              rig.mgr->phase() == SkillPhase::Active,
          "fullrun_ends_in_stand_hold");

    // 站立档对真实异常仍然拦截：腿目标每帧跳 0.30 rad（> hard 0.19），连续 3 帧 → 软阻尼；
    // 前 2 帧 streak 不足，不降级
    JointTargets jump{};
    for (int i = 0; i < kLegJointCount; ++i) {
        const auto j = static_cast<std::size_t>(i);
        jump[j].kp = 200.0f;
        jump[j].kd = 4.0f;
        jump[j].q = held.q_des[j];
    }
    bool step_timing_ok = true;
    for (int f = 1; f <= 3; ++f) {
        for (int i = 0; i < kLegJointCount; ++i) jump[static_cast<std::size_t>(i)].q += 0.30f;
        rig.safety->validateAction(jump, ctx.sensors);
        const auto level = rig.safety->latestVerdict().level;
        if (f < 3 ? level != DegradationLevel::Normal : level != DegradationLevel::SoftDamp) {
            step_timing_ok = false;
        }
    }
    CHECK(step_timing_ok, "stand_profile_step_hard_trips");
}

// ---- 6：技能间切入不直出首帧；Idle 切入的混合起点是实测姿态 ----

class TableBackend : public SkillPolicyBackend {
public:
    // 每个技能输出常值 (q, kp)
    std::map<std::string, std::pair<float, float>> table;
    void reset(const std::string&) override {}
    JointTargets step(const std::string& skill, const JointSensors&,
                      const std::array<float, 3>&) override {
        const auto& v = table.at(skill);
        JointTargets t{};
        for (std::size_t i = 0; i < kJointCount; ++i) {
            t[i].q = v.first;
            t[i].kp = v.second;
            t[i].kd = 1.0f;
        }
        return t;
    }
};

static SkillDef tableDef(const std::string& name, SkillType type, float transition) {
    SkillDef def;
    def.name = name;
    def.type = type;
    def.transition_time = transition;
    def.transition_min_time = transition;
    def.transition_timeout = transition + 1.0f;
    return def;
}

static void testSwitchContinuity() {
    auto backend = std::make_shared<TableBackend>();
    backend->table = {{"a", {0.0f, 40.0f}}, {"b", {1.0f, 200.0f}}};
    ActionSkillManager mgr(backend);
    mgr.registerSkill(tableDef("a", SkillType::Persistent, 0.2f));
    SkillDef b = tableDef("b", SkillType::Persistent, 0.2f);
    b.allowed_from = {"a"};
    mgr.registerSkill(b);
    SkillTickContext ctx;
    ctx.dt = 0.02f;
    mgr.requestSwitch("a");
    int guard = 0;
    while (mgr.phase() != SkillPhase::Active && guard++ < 200) mgr.tick(ctx, normalVerdict());
    mgr.tick(ctx, normalVerdict());

    mgr.requestSwitch("b");
    bool first_ok = false, seen_b = false;
    float prev = 0.0f, max_step = 0.0f, final_q = 0.0f, final_kp = 0.0f;
    for (int i = 0; i < 40; ++i) {
        const ChannelOutput out = mgr.tick(ctx, normalVerdict());
        if (!seen_b && mgr.currentSkill() == "b") {
            seen_b = true;
            // Arming 拍：保持 a 的最后一拍（q=0, kp=40），不是 b 的首帧 q=1.0
            first_ok = near(out.q_des[4], 0.0f) && out.kp[4] == 40.0f;
            prev = out.q_des[4];
            continue;
        }
        if (seen_b) {
            max_step = std::max(max_step, std::fabs(out.q_des[4] - prev));
            prev = out.q_des[4];
            final_q = out.q_des[4];
            final_kp = out.kp[4];
        }
    }
    CHECK(seen_b && first_ok, "switch_skill_to_skill_arming_tick_holds_previous_output");
    CHECK(max_step <= 0.1f + 1e-6f && near(final_q, 1.0f) && final_kp == 200.0f,
          "switch_blend_ramps_without_spike");
}

static void testIdleEntryOrigin() {
    auto backend = std::make_shared<TableBackend>();
    // hold0 输出 0；pass 是触发型，跑完回 Idle；ramp 输出 1.0（入场混合 0.2s）
    backend->table = {{"hold0", {0.0f, 100.0f}},
                      {"pass", {0.0f, 100.0f}},
                      {"ramp", {1.0f, 100.0f}}};
    ActionSkillManager mgr(backend);
    mgr.registerSkill(tableDef("hold0", SkillType::Persistent, 0.02f));
    SkillDef pass = tableDef("pass", SkillType::Triggered, 0.02f);
    pass.max_duration = 0.04f;
    pass.next_on_complete = "none";  // 退站后无下一技能 → Idle
    mgr.registerSkill(pass);
    mgr.registerSkill(tableDef("ramp", SkillType::Persistent, 0.2f));

    SkillTickContext ctx;
    ctx.dt = 0.02f;
    mgr.requestSwitch("hold0");
    for (int i = 0; i < 6; ++i) mgr.tick(ctx, normalVerdict());  // hold0 → Active，输出 0
    mgr.requestSwitch("pass");
    int guard = 0;
    while (mgr.phase() != SkillPhase::Idle && guard++ < 200) mgr.tick(ctx, normalVerdict());
    CHECK(mgr.phase() == SkillPhase::Idle, "idle_reached_after_triggered_skill");

    // 机器人在 Idle 期间已换到别的姿态：混合起点必须是此刻的实测姿态
    for (int i = 0; i < kJointCount; ++i) ctx.sensors.q[static_cast<std::size_t>(i)] = 0.5f;
    mgr.tick(ctx, normalVerdict());  // Idle 拍：作废上一技能的输出
    mgr.requestSwitch("ramp");
    mgr.tick(ctx, normalVerdict());  // Arming（Idle 切入）：首帧直接出目标
    const ChannelOutput blend = mgr.tick(ctx, normalVerdict());  // Transition α=0.1
    CHECK(near(blend.q_des[4], 0.55f), "idle_entry_blends_from_measured_pose");
}

static std::string tryLoadModifiedStand(const std::string& from, const std::string& to) {
    namespace fs = std::filesystem;
    const fs::path tmp = fs::temp_directory_path() / "as2w_stand_path_test";
    fs::remove_all(tmp);
    fs::create_directories(tmp);
    std::string err;
    Rig rig;
    try {
        for (const auto& entry : fs::directory_iterator(kSkillsDir)) {
            const std::string ext = entry.path().extension().string();
            if (ext != ".yaml" && ext != ".yml") continue;
            fs::copy_file(entry.path(), tmp / entry.path().filename());
        }
        std::ifstream in(tmp / "stand.yaml");
        std::stringstream buf;
        buf << in.rdbuf();
        std::string text = buf.str();
        const std::size_t at = text.find(from);
        if (at == std::string::npos) throw std::runtime_error("pattern missing: " + from);
        text.replace(at, from.size(), to);
        std::ofstream(tmp / "stand.yaml") << text;
        loadSkillDirectory(tmp.string(), *rig.router, *rig.mgr);
        err = "(no error)";
    } catch (const std::exception& e) {
        err = e.what();
    }
    fs::remove_all(tmp);
    return err;
}

// ---- 7：SafetyMonitor 站立档 ----

static FieldSafetyProfile wideProfile() {
    FieldSafetyProfile p;
    p.leg_dq_warn = p.leg_dq_hard = p.wheel_dq_warn = p.wheel_dq_hard = 1e6f;
    p.leg_tau_warn = p.leg_tau_hard = p.wheel_tau_warn = p.wheel_tau_hard = 1e6f;
    p.leg_pd_warn = p.leg_pd_hard = p.wheel_pd_warn = p.wheel_pd_hard = 1e6f;
    p.leg_step_warn = p.leg_step_hard = p.wheel_step_warn = p.wheel_step_hard = 1e6f;
    return p;
}

static SafetyConfig fastConfig() {
    SafetyConfig cfg;
    cfg.lowstate_timeout = std::chrono::milliseconds(80);
    cfg.tick_period = std::chrono::milliseconds(5);
    cfg.mainloop_stall = std::chrono::milliseconds(50);
    cfg.startup_grace = std::chrono::milliseconds(30);
    return cfg;
}

static void feedLowState(SafetyMonitor& m) {
    as2w_interface::LowStateSnapshot::Sample sample;
    sample.valid = true;
    sample.received = std::chrono::steady_clock::now();
    sample.frame.imu_state.quaternion = {1.0f, 0.0f, 0.0f, 0.0f};
    m.onLowState(sample);
}

// 腿目标偏离实测 1 rad，增益 200/4（站立档下若仍查 PD 必然超带）
static JointTargets farTarget() {
    JointTargets t{};
    for (int i = 0; i < kLegJointCount; ++i) {
        const auto j = static_cast<std::size_t>(i);
        t[j].q = 1.0f;
        t[j].kp = 200.0f;
        t[j].kd = 4.0f;
    }
    return t;
}

static void testStandSafetyProfile() {
    const JointSensors still{};

    // PD 不查
    {
        SafetyMonitor m;
        FieldSafetyProfile p;
        p.check_pd = false;
        m.setActiveProfile(p);
        const JointTargets t = farTarget();
        for (int f = 0; f < 20; ++f) m.validateAction(t, still);
        CHECK(m.latestVerdict().level == DegradationLevel::Normal,
              "safety_check_pd_off_ignores_pd_error");
    }
    // 对照：PD 查（缺省）→ 同样的帧硬降级
    {
        SafetyMonitor m;
        const JointTargets t = farTarget();
        for (int f = 0; f < 3; ++f) m.validateAction(t, still);
        CHECK(m.latestVerdict().level == DegradationLevel::SoftDamp,
              "safety_check_pd_on_trips_same_frames");
    }
    // PD 带 kd 项：kp=0 时只靠 |kd*(dq_t - dq)|
    {
        SafetyMonitor m;
        FieldSafetyProfile p;  // check_pd = true；warn 走原降级链以便观察
        p.warn_log_only = false;
        p.leg_dq_warn = 100.0f;
        p.leg_dq_hard = 200.0f;  // dq 带不参与
        p.leg_pd_warn = 20.0f;
        p.leg_pd_hard = 1000.0f;
        m.setActiveProfile(p);
        JointSensors s{};
        s.dq[0] = 10.0f;  // pd = |4*(0-10)| = 40 > warn 20
        JointTargets t{};
        t[0].kd = 4.0f;
        bool timing_ok = true;
        for (int f = 1; f <= 5; ++f) {
            m.validateAction(t, s);
            // warn 连续 5 帧才升级
            if ((m.latestVerdict().level == DegradationLevel::Normal) != (f < 5)) timing_ok = false;
        }
        CHECK(timing_ok, "safety_pd_uses_kd_term");
    }
    // warn 直接软阻尼（不先走 FallbackStand）
    {
        SafetyMonitor m;
        FieldSafetyProfile p;
        p.check_pd = false;
        p.warn_to_soft_damp = true;
        m.setActiveProfile(p);
        JointSensors s{};
        s.dq[0] = 6.0f;  // > leg_dq_warn 5，< leg_dq_hard 8
        std::atomic<int> soft{0};
        SafetyHooks h;
        h.on_soft_damp = [&soft](float) { ++soft; };
        m.setHooks(h);
        const JointTargets t{};
        bool timing_ok = true;
        for (int f = 1; f <= 5; ++f) {
            m.validateAction(t, s);
            const auto level = m.latestVerdict().level;
            if (f < 5 ? level != DegradationLevel::Normal : level != DegradationLevel::SoftDamp) {
                timing_ok = false;
            }
        }
        CHECK(timing_ok && soft.load() > 0, "safety_warn_to_soft_damp");
    }
    // 切档：档位生效 + 跳变基准复位
    {
        SafetyMonitor m;
        m.setActiveProfile(wideProfile());
        JointSensors s{};
        s.dq[0] = 6.0f;
        const JointTargets zero{};
        bool wide_ok = true;
        for (int f = 0; f < 3; ++f) {
            m.validateAction(zero, s);
            if (m.latestVerdict().level != DegradationLevel::Normal) wide_ok = false;
        }
        CHECK(wide_ok, "safety_wide_profile_in_effect");
        m.setActiveProfile(FieldSafetyProfile{});  // 缺省窄档：leg_step_hard 0.35
        CHECK(near(m.activeProfile().leg_step_hard, 0.35f), "safety_active_profile_reports_switch");
        JointTargets t{};
        for (int i = 0; i < kLegJointCount; ++i) t[static_cast<std::size_t>(i)].q = 5.0f;
        m.validateAction(t, still);  // 切档后首帧：跳 5 rad 不计
        bool timing_ok = true;
        for (int f = 1; f <= 3; ++f) {
            for (int i = 0; i < kLegJointCount; ++i) t[static_cast<std::size_t>(i)].q += 0.5f;
            m.validateAction(t, still);
            // 之后每帧真跳 0.5 rad：第 1、2 帧 streak 不足，第 3 帧才软阻尼
            if ((m.latestVerdict().level == DegradationLevel::Normal) != (f < 3)) timing_ok = false;
        }
        CHECK(timing_ok, "safety_profile_switch_resets_step_baseline");
    }
    // 姿态守卫整组切换 + 豁免窗从切入时刻重起算
    {
        SafetyMonitor m(fastConfig());
        m.setAttitudeForTest(-0.55f, 0.0f);  // 先布防（guard_armed_at_ = t0）
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        m.setAttitudeGuard(true, 0.08f, -0.60f, 0.60f);  // 技能切入：门限 -0.60
        bool early_normal = true, late_tripped = false;
        m.start();
        const auto t0 = std::chrono::steady_clock::now();
        for (int i = 0; i < 45; ++i) {
            feedLowState(m);
            m.setAttitudeForTest(-0.55f, 0.0f);  // -0.55 > -0.60：按切入时给的门限判越限
            m.consumeVerdict();
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
            const double ms = std::chrono::duration<double, std::milli>(
                                  std::chrono::steady_clock::now() - t0)
                                  .count();
            const auto level = m.latestVerdict().level;
            if (ms < 60.0 && level != DegradationLevel::Normal) early_normal = false;
            if (ms > 150.0 && level == DegradationLevel::FallbackStand) late_tripped = true;
        }
        m.stop();
        CHECK(early_normal, "safety_attitude_guard_delay_restarts_on_skill_entry");
        CHECK(late_tripped, "safety_attitude_guard_uses_skill_thresholds");
    }
}

// ---- 8：接线 ----

static void testWiring() {
    auto backend = std::make_shared<TableBackend>();
    backend->table = {{"wide", {0.0f, 100.0f}}, {"narrow", {0.0f, 100.0f}}};
    ActionSkillManager mgr(backend);
    SkillDef wide = tableDef("wide", SkillType::Persistent, 0.2f);
    wide.has_safety_profile = true;
    wide.safety_profile = wideProfile();
    SkillDef narrow = tableDef("narrow", SkillType::Persistent, 0.2f);
    narrow.has_safety_profile = true;
    narrow.safety_profile = wideProfile();
    narrow.safety_profile.leg_dq_warn = 1.0f;
    narrow.safety_profile.leg_dq_hard = 2.0f;
    mgr.registerSkill(wide);
    mgr.registerSkill(narrow);
    SafetyMonitor m;
    wireSkillSafetyProfiles(mgr, m);

    SkillTickContext ctx;
    ctx.dt = 0.02f;
    JointSensors s{};
    s.dq[0] = 6.0f;
    const JointTargets zero{};
    CHECK(mgr.requestSwitch("wide").empty(), "wiring_wide_requested");
    bool wide_ok = true;
    for (int f = 0; f < 5; ++f) {
        m.validateAction(zero, s);
        if (m.latestVerdict().level != DegradationLevel::Normal) wide_ok = false;
    }
    CHECK(wide_ok, "wiring_wide_profile_in_effect");

    CHECK(mgr.requestSwitch("narrow").empty(), "wiring_narrow_requested");
    // 切入前（退站期间）仍是 wide 档
    bool still_wide = true;
    for (int i = 0; i < 3; ++i) {
        mgr.tick(ctx, normalVerdict());
        m.validateAction(zero, s);
        if (m.latestVerdict().level != DegradationLevel::Normal) still_wide = false;
    }
    CHECK(still_wide, "wiring_profile_kept_until_armed");
    int guard = 0;
    while (mgr.currentSkill() != "narrow" && guard++ < 100) mgr.tick(ctx, normalVerdict());
    CHECK(mgr.currentSkill() == "narrow", "wiring_narrow_armed");
    for (int f = 0; f < 3; ++f) m.validateAction(zero, s);
    CHECK(m.latestVerdict().level == DegradationLevel::SoftDamp, "wiring_profile_switched_on_arm");
}

// 钩子必须在 state_mutex_ 之外触发：钩子内重入监视器（activeProfile 取同一把非递归锁），
// 若钩子是在持锁状态下被调用会自锁死（表现为测试挂死 → ctest 超时）
static void testHookLockOrder() {
    auto backend = std::make_shared<TableBackend>();
    backend->table = {{"stand", {0.0f, 200.0f}}};
    ActionSkillManager mgr(backend);
    mgr.registerSkill(tableDef("stand", SkillType::Persistent, 0.2f));
    SafetyMonitor m(fastConfig());
    wireSkillSafetyProfiles(mgr, m);
    std::atomic<int> reentered{0};
    SafetyHooks h;
    h.on_soft_damp = [&m, &reentered](float) {
        (void)m.activeProfile();
        ++reentered;
    };
    h.on_fallback_stand = [&m, &mgr, &reentered] {
        (void)m.activeProfile();
        mgr.forceTransition("stand");  // 状态机锁内经 on_skill_armed 再取 state_mutex_
        ++reentered;
    };
    h.on_stop = [&m, &reentered] {
        (void)m.activeProfile();
        ++reentered;
    };
    m.setHooks(h);

    // 1) validateAction 的 NaN 升级路径
    JointTargets bad{};
    bad[0].q = std::nanf("");
    for (int f = 0; f < 3; ++f) m.validateAction(bad, JointSensors{});
    const int after_nan = reentered.load();
    CHECK(m.latestVerdict().level == DegradationLevel::SoftDamp && after_nan > 0,
          "locks_validate_action_hooks_fire_outside_state_lock");

    // 2) 看门狗停喂路径（持续喂 LowState，只让"主循环停喂"触发）
    m.requestReset();
    feedLowState(m);
    m.start();
    for (int i = 0; i < 10; ++i) {
        feedLowState(m);
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    m.stop();
    CHECK(m.latestVerdict().level == DegradationLevel::SoftDamp && reentered.load() > after_nan,
          "locks_watchdog_hooks_fire_outside_state_lock");
    CHECK(mgr.currentSkill() == "stand", "locks_hook_can_reenter_manager_and_monitor");
}

int main() {
    const Frames raw = readRawTape(kTapeCsv);
    if (raw.size() != static_cast<std::size_t>(kTapeFrames)) {
        std::printf("FAIL tape_raw_has_131_frames (got %zu from %s; run from repo root)\n",
                    raw.size(), kTapeCsv);
        return 1;
    }
    testTapeAndHold();
    testLoader();
    testStandUpAdmission(raw);
    testStandUpFullRun(raw);
    testSwitchContinuity();
    testIdleEntryOrigin();
    testStandSafetyProfile();
    testWiring();
    testHookLockOrder();
    if (g_failures == 0) {
        std::printf("as2w_stand_path_test: ALL PASS\n");
        return 0;
    }
    std::printf("as2w_stand_path_test: %d FAILURES\n", g_failures);
    return 1;
}

// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// 端到端集成测试：DDS 模拟 LowState → 全管线 → DDS 验证 LowCmd。
//
// 覆盖：DDS 收 → As2wRobotInterface 快照 → RobotSensorSource → ObsBuilder
//       → PolicyRunner（真 ONNX）→ SafetyMonitor → SkillManager
//       → setTargets → 500Hz 写线程 → CRC 组帧 → DDS 发
//
// 不需要真机——同进程 DDS 环回模拟机器人。

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <thread>

#include "action_skill_manager.hpp"
#include "as2w_interface/as2w_crc32.hpp"
#include "as2w_interface/as2w_robot_interface.hpp"
#include "as2w_interface/cyclonedds_transport.hpp"
#include "as2w_interface/frame_codec.hpp"
#include "as2w_interface/mapping.hpp"
#include "as2w_interface/snapshot.hpp"
#include "core/obs_builder.hpp"
#include "core/policy_runner.hpp"
#include "core/skill_backend.hpp"
#include "safety/as2w_safety_monitor.hpp"

#include "unitree/idl/hg/generated_types.hpp"
#include <dds/dds.hpp>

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
using as2w_interface::As2wRobotInterface;
using as2w_interface::CycloneDdsTransport;
using as2w_interface::JointTargets;
using as2w_interface::LowState;
using as2w_interface::makeR152MeasuredMapping;
using as2w_interface::Mapping;
using HgLowCmd = unitree_hg::msg::dds_::LowCmd_;
using HgLowState = unitree_hg::msg::dds_::LowState_;

int main() {
    setenv("CYCLONEDDS_URI",
           "<CycloneDDS><Domain><General><Interfaces>"
           "<NetworkInterface name=\"lo\"/>"
           "</Interfaces></General></Domain></CycloneDDS>", 1);

    std::printf("=== AS2W 端到端集成测试 ===\n\n");
    const auto map = makeR152MeasuredMapping();

    // ---- DDS 对端（模拟机器人）----
    dds::domain::DomainParticipant participant(0);
    dds::topic::Topic<HgLowState> state_topic(participant, "rt/lowstate");
    dds::topic::Topic<HgLowCmd> cmd_topic(participant, "rt/lowcmd");
    dds::pub::Publisher publisher(participant);
    dds::sub::Subscriber subscriber(participant);
    dds::pub::DataWriter<HgLowState> state_writer(publisher, state_topic);
    dds::sub::DataReader<HgLowCmd> cmd_reader(subscriber, cmd_topic);

    // 收到的 LowCmd 统计
    std::atomic<int> cmd_count{0};
    std::atomic<bool> cmd_mode_ok{false};
    std::atomic<float> cmd_leg_q{999};
    std::atomic<uint32_t> cmd_crc{0};

    // ---- 被测管线 ----
    auto transport = std::make_unique<CycloneDdsTransport>();
    As2wRobotInterface robot(map, std::move(transport));
    auto sensor_source = std::make_shared<RobotSensorSource>(&robot);

    // ONNX 推理
    auto ort_env = std::make_shared<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "e2e");
    auto runner = std::make_shared<PolicyRunner>(ort_env.get());
    bool model_ok = false;
    try {
        // 绝对路径（不依赖 ctest WORKING_DIRECTORY）
        const std::string model_path = std::string(CMAKE_CURRENT_SOURCE_DIR_) +
            "/robots/as2w/models/as2w_layered_t15.onnx";
        runner->load("stand", model_path, 65, 14);
        model_ok = true;
        std::printf("  t15 model loaded: %s\n", model_path.c_str());
    } catch (const std::exception& e) {
        std::printf("  ⚠️ model not loaded: %s (running with dummy)\n", e.what());
    }
    CHECK(model_ok, "model_load");

    auto backend = std::make_shared<As2wPolicyBackend>(runner, sensor_source);
    auto skills = std::make_shared<ActionSkillManager>(backend);
    // 安全钩子（测试配置：模拟机器人静止 + Wake 等待期间不 tick——放宽全部阈值）
    SafetyConfig test_cfg;
    test_cfg.startup_grace = std::chrono::milliseconds(10000);  // 覆盖整个 Wake 等待
    auto& lim = test_cfg.limits;
    lim.leg_dq_warn = 500; lim.leg_dq_hard = 800;
    lim.wheel_dq_warn = 800; lim.wheel_dq_hard = 1200;
    lim.leg_tau_warn = 500; lim.leg_tau_hard = 800;
    lim.wheel_tau_warn = 200; lim.wheel_tau_hard = 300;
    lim.leg_pd_warn = 500; lim.leg_pd_hard = 800;
    lim.wheel_pd_warn = 200; lim.wheel_pd_hard = 300;
    lim.leg_step_warn = 10; lim.leg_step_hard = 15;
    lim.wheel_step_warn = 200; lim.wheel_step_hard = 300;
    auto safety = std::make_shared<SafetyMonitor>(test_cfg);

    // 注册技能
    As2wSkillDef def;
    def.name = "stand";
    def.type = SkillType::Persistent;
    def.obs_size = 65;
    def.action_size = 14;
    def.joint_defaults = t15Defaults();
    def.transition_time = 0.2f;
    def.transition_timeout = 1.0f;
    def.has_wheel_post_processor = true;
    backend->registerSkillDef(def);
    SkillDef smDef;
    smDef.name = "stand";
    smDef.type = SkillType::Persistent;
    smDef.transition_time = 0.2f;
    smDef.transition_timeout = 1.0f;
    skills->registerSkill(smDef);

    // 安全钩子
    SafetyHooks hooks;
    hooks.on_soft_damp = [&](float kd) { robot.emergencyPassive(kd); };
    hooks.on_stop = [&]() { robot.emergencyStop(); };
    safety->setHooks(hooks);
    safety->start();

    // ---- 模拟 LowState 发布 + LowCmd 接收线程 ----
    std::atomic<bool> running{true};

    std::thread feeder([&]() {
        while (running.load()) {
            HgLowState st{};
            st.mode_machine(1);
            st.imu_state().quaternion() = {1.0f, 0, 0, 0};
            st.imu_state().gyroscope() = {0, 0, 0};
            for (int i = 0; i < 16; ++i) {
                auto& m = st.motor_state()[map[i].slot];
                m.mode(1);
                m.q(def.joint_defaults[i]);
                m.dq(0);
            }
            st.crc(as2w_interface::as2wCrc32(
                reinterpret_cast<const std::uint32_t*>(&st),
                (sizeof(HgLowState) >> 2) - 1));
            state_writer.write(st);
            // 安全监视器喂狗：LowState 新鲜度检测
            {
                as2w_interface::LowStateSnapshot::Sample sample;
                sample.valid = true;
                sample.received = std::chrono::steady_clock::now();
                sample.frame.imu_state.quaternion = {1.0f, 0, 0, 0};
                sample.frame.imu_state.gyroscope = {0, 0, 0};
                for (int i = 0; i < 16; ++i) {
                    sample.frame.motor_state[map[i].slot].q =
                        def.joint_defaults[i];
                    sample.frame.motor_state[map[i].slot].dq = 0;
                    sample.frame.motor_state[map[i].slot].tau_est = 0;
                }
                safety->onLowState(sample);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    });

    std::thread checker([&]() {
        while (running.load()) {
            auto samples = cmd_reader.take();
            for (const auto& s : samples) {
                if (s.info().valid()) {
                    ++cmd_count;
                    const auto& d = s.data();
                    cmd_mode_ok = d.motor_cmd()[3].mode() == 0x01;
                    cmd_leg_q.store(d.motor_cmd()[3].q());
                    cmd_crc.store(d.crc());
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
    });

    // ---- 启动机器人（唤醒 + 写线程）----
    robot.start();
    std::printf("\n等待 WakeSequence...\n");
    int waited = 0;
    while (robot.wakePhase() != As2wRobotInterface::WakePhase::Ready &&
           waited++ < 300) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(robot.wakePhase() == As2wRobotInterface::WakePhase::Ready,
          "wake_reached_ready");

    // ---- 全管线推理循环（50 帧 @ 50Hz）----
    std::printf("\n全管线推理循环 (50 帧)...\n");
    CHECK(skills->requestSwitch("stand").empty(), "skill_switch_ok");

    for (int frame = 0; frame < 50; ++frame) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));

        auto verdict = safety->consumeVerdict();
        SkillTickContext ctx;
        ctx.dt = 0.02f;
        ctx.command = {0, 0, 0};
        auto channel_out = skills->tick(ctx, verdict);

        JointTargets targets{};
        for (int i = 0; i < 16; ++i) {
            targets[i].q = channel_out.q_des[i];
            targets[i].dq = channel_out.dq_des[i];
            targets[i].kp = channel_out.kp[i];
            targets[i].kd = channel_out.kd[i];
            targets[i].tau = channel_out.tau_ff[i];
        }

        const auto sensors = robot.readSensors();
        auto sv = safety->validateAction(targets, sensors.joints);
        if (verdict.send && sv.send) {
            robot.setTargets(targets);
        }
    }

    // 等待 LowCmd 到达对端
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    running.store(false);
    feeder.join();
    checker.join();
    robot.shutdown();
    safety->stop();

    // ---- 验收 ----
    std::printf("\n=== 验收报告 ===\n");
    CHECK(cmd_count.load() > 0, "lowcmd_frames_published");
    std::printf("  LowCmd 帧数: %d\n", cmd_count.load());
    CHECK(cmd_mode_ok.load(), "lowcmd_mode_0x01");
    CHECK(cmd_crc.load() != 0, "lowcmd_crc_present");
    // 安全裁决验证：模拟机器人静止、策略输出必然产生 PD 偏差。
    // 接受 Normal（安全带足够宽时）或 FallbackStand（合理降级），
    // 但不接受 SoftDamp/Stop（管线未失控）
    const auto sv_level = safety->latestVerdict().level;
    std::printf("  safety level: %d (%s)\n", static_cast<int>(sv_level),
                sv_level == DegradationLevel::Normal ? "Normal" :
                sv_level == DegradationLevel::FallbackStand ? "FallbackStand" :
                sv_level == DegradationLevel::SoftDamp ? "SoftDamp" : "Stop");
    std::printf("  safety reason: %s\n", safety->latestVerdict().reason.c_str());
    CHECK(sv_level <= DegradationLevel::FallbackStand, "safety_no_hard_degrade");
    CHECK(skills->phase() == SkillPhase::Active, "skill_reached_active");
    CHECK(sensor_source->read().age_seconds >= 0,
          "sensor_source_dds_connected");
    std::printf("  sensor age: %.3f s\n", sensor_source->read().age_seconds);

    std::printf("\n=== 端到端: %s ===\n", g_failures == 0 ? "ALL PASS" : "FAILURES");
    std::printf("验证: DDS收 → 快照 → IMU/关节解码 → obs → ONNX → 后处理");
    std::printf(" → 安全 → 技能 → 目标 → 500Hz写 → CRC → DDS发\n");
    return g_failures == 0 ? 0 : 1;
}

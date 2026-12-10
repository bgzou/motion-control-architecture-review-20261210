// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// as2w_control：OHOS native 壳。
// 当前能力：
//   --self-test          自检（CRC 基准向量 / r152 映射 / 组帧语义 / 编解码往返 /
//                        技能相位机冒烟）
//   --dry-run [golden]   纯软件演练（阶段 3 前置，机器人不动）：不创建 DDS 实体，
//                        不发送任何网络数据。A) 我方帧与 A 工程 dump_frame golden
//                        逐字节比对；B) 合成 LowState 喂入真实 As2wRobotInterface
//                        写线程，各阶段帧与 golden 逐字节比对
//   --pad-shadow [...]   手柄影子演练：真实手柄 → 解码 → 指令映射，全部只记录；
//                        不创建 DDS 实体，不向机器人发送任何数据
//   --run [...]          实机运行：完整主循环（src/inference/src/as2w_session.cpp，与 HIL
//                        无头壳共用同一份，HIL 测试台的场景就是它的行为）。需要
//                        DDS_TRANSPORT=ON 且 AS2W_RUN=ON 的构建，并显式给
//                        --i-confirm-lowcmd-publish。输入 = 原厂遥控（LowState 遥控字段），
//                        可选 F710（--pad-level N）。--log-dir 把 LowCmd / LowState / 策略目标
//                        落成 CSV，对应 1127 的 debug_lowcmd / debug_policy；四个文件每秒落盘一次，
//                        --lowstate-stride N 选 LowState 抽样（缺省 10 → 100 Hz，1 → 全速率）
//   --preflight [...]    一键预检（只读）：自检、资产清单与 SHA-256、LowState 链路、电机已卸力、
//                        趴姿、控制权是否已让出。全过退出码 0
//   --restore [...]      一键收工：SelectMode("ai") 把控制权还给原厂运控并回读确认（1127 的
//                        motion-select eth0 ai）。会让机器人从趴下起立，需 --i-confirm-select-ai
// 控制权让出（开跑前）用独立命令：as2w_control_release prepare --i-confirm-release
// 部署：hdc file send 推送到 /data/as2w/ 后 ./as2w_control --self-test
//      或 ./as2w_control --dry-run /data/as2w/a_dump_frame_ref.txt
//      或 ./as2w_control --pad-shadow 30 0 /dev/input/event5
//      或 LD_LIBRARY_PATH=/data/as2w/lib ./as2w_control --run --i-confirm-lowcmd-publish
//           --skills /data/as2w/skills --models /data/as2w/models

#include <csignal>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <array>
#include <atomic>
#include <filesystem>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "action_skill_manager.hpp"
#include "a_dump_frame_parity.hpp"
#include "as2w_interface/as2w_crc32.hpp"
#include "as2w_interface/frame_codec.hpp"
#include "as2w_interface/mapping.hpp"
#include "gamepad/gamepad_input.hpp"
#include "gamepad/pad_command_mapper.hpp"
#include "safety/as2w_safety_monitor.hpp"
#include "sha256.hpp"
#ifdef AS2W_HAS_DDS
#include <onnxruntime_cxx_api.h>

#include "as2w_interface/as2w_robot_interface.hpp"
#include "as2w_interface/cyclonedds_transport.hpp"
#include "as2w_interface/unitree_api_client.hpp"
#include "as2w_session.hpp"
#include "core/policy_runner.hpp"
#include "core/routed_backend.hpp"
#include "core/skill_backend.hpp"
#include "core/skill_safety_wiring.hpp"
#include "core/skill_yaml_loader.hpp"
#endif

using namespace as2w;
using as2w_interface::JointSensors;
using as2w_interface::JointTargets;
using as2w_interface::LowState;
using as2w_interface::Mapping;

static int g_fail = 0;
static int g_pass = 0;

static void check(bool ok, const char* name) {
    if (ok) {
        ++g_pass;
        std::printf("PASS %s\n", name);
    } else {
        ++g_fail;
        std::printf("FAIL %s\n", name);
    }
}

// CRC 基准向量（Python 孪生实现生成，与 test/as2w_crc32_test.cpp 同源）
static void selfTestCrc() {
    const struct {
        std::vector<std::uint32_t> words;
        std::uint32_t expect;
    } cases[] = {
        {{0x00000000u}, 0xC704DD7Bu},
        {{0x00000001u}, 0xC3C5C0CCu},
        {{0xFFFFFFFFu}, 0x00000000u},
        {{0x12345678u}, 0xDF8A8A2Bu},
        {{0x00ABCDEFu, 0x11223344u}, 0x31C1BC17u},
        {{0xA5A5A5A5u, 0xA5A5A5A5u, 0xA5A5A5A5u, 0xA5A5A5A5u}, 0x27295222u},
        {{0xDEADBEEFu, 0xCAFEBABEu, 0x0BADCAFEu}, 0x1C471C53u},
    };
    for (std::size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const auto& c = cases[i];
        const std::uint32_t actual =
            as2w_interface::as2wCrc32(c.words.data(),
                                      static_cast<std::uint32_t>(c.words.size()));
        check(actual == c.expect, "crc_vector");
    }
}

static void selfTestMappingCodec() {
    const Mapping map = as2w_interface::makeR152MeasuredMapping();
    check(map[0].slot == 3 && map[1].slot == 0 && map[2].slot == 9 &&
              map[3].slot == 6 && map[12].slot == 13 && map[15].slot == 14,
          "r152_baseline_slots");

    // 构造合法 LowState
    LowState st{};
    st.mode_machine = 1;
    st.imu_state.quaternion = {1.0f, 0.0f, 0.0f, 0.0f};
    for (std::size_t i = 0; i < as2w_interface::kJointCount; ++i) {
        auto& m = st.motor_state[map[i].slot];
        m.mode = 1;
        m.q = 0.05f * static_cast<float>(i);
        m.dq = 0.01f;
        m.tau_est = 0.2f;
    }
    st.crc = as2w_interface::as2wCrc32(
        reinterpret_cast<const std::uint32_t*>(&st),
        static_cast<std::uint32_t>((sizeof(LowState) >> 2) - 1));
    check(as2w_interface::lowStateFrameValid(st, map), "lowstate_crc_valid");

    // 组帧语义：腿位置 / 轮速度
    JointTargets targets{};
    for (std::size_t i = 0; i < as2w_interface::kJointCount; ++i) {
        targets[i].q = 0.1f;
        targets[i].dq = 2.0f;
        targets[i].kp = (i < as2w_interface::kLegJointCount) ? 55.0f : 0.0f;
        targets[i].kd = 2.0f;
    }
    const auto cmd = as2w_interface::buildTargets(st, map, targets);
    bool legs_ok = true, wheels_ok = true;
    for (std::size_t i = 0; i < as2w_interface::kJointCount; ++i) {
        const auto& out = cmd.motor_cmd[map[i].slot];
        if (out.mode != 0x01) { legs_ok = wheels_ok = false; }
        if (i < as2w_interface::kLegJointCount) {
            if (out.kp != 55.0f || std::fabs(out.q - 0.1f) > 1e-6 || out.dq != 0.0f)
                legs_ok = false;
        } else {
            if (out.kp != 0.0f || std::fabs(out.dq - 2.0f) > 1e-6 || out.q != 0.0f)
                wheels_ok = false;
        }
    }
    check(legs_ok, "targets_legs_position_mode");
    check(wheels_ok, "targets_wheels_velocity_mode");

    // 零力矩帧：q 跟踪实测（A 工程 fill_zero_torque 合同）
    const auto zt = as2w_interface::buildZeroTorque(st, map);
    bool zt_ok = true;
    for (std::size_t i = 0; i < as2w_interface::kJointCount; ++i) {
        const auto& out = zt.motor_cmd[map[i].slot];
        if (out.mode != 0x01 || out.kp != 0 || out.kd != 0 ||
            std::fabs(out.q - st.motor_state[map[i].slot].q) > 1e-6)
            zt_ok = false;
    }
    check(zt_ok, "zero_torque_tracks_measured");

    // 阻尼帧
    const auto passive = as2w_interface::buildPassive(st, map, 3.0f);
    bool pv_ok = true;
    for (std::size_t i = 0; i < as2w_interface::kJointCount; ++i) {
        const auto& out = passive.motor_cmd[map[i].slot];
        if (out.kd != 3.0f || out.kp != 0) pv_ok = false;
    }
    check(pv_ok, "passive_kd_only");

    // 编解码往返（sign/zero 基线 +1/0：电机值即关节值）
    LowState st2 = st;
    for (std::size_t i = 0; i < as2w_interface::kJointCount; ++i) {
        st2.motor_state[map[i].slot].q = cmd.motor_cmd[map[i].slot].q;
        st2.motor_state[map[i].slot].dq = cmd.motor_cmd[map[i].slot].dq;
    }
    const auto sensors = as2w_interface::decodeJointSensors(st2, map);
    bool rt_ok = true;
    for (std::size_t i = 0; i < as2w_interface::kJointCount; ++i) {
        if (i < as2w_interface::kLegJointCount) {
            if (std::fabs(sensors.q[i] - 0.1f) > 1e-5) rt_ok = false;
        } else {
            if (std::fabs(sensors.dq[i] - 2.0f) > 1e-5) rt_ok = false;
        }
    }
    check(rt_ok, "encode_decode_roundtrip");
}

// 技能相位机冒烟（桩后端，无 ONNX/DDS/线程依赖）
class SelfTestBackend : public SkillPolicyBackend {
public:
    void reset(const std::string& skill) override { (void)skill; }
    JointTargets step(const std::string& skill, const JointSensors& sensors,
                      const std::array<float, 3>& command) override {
        (void)sensors;
        (void)command;
        JointTargets t{};
        for (std::size_t i = 0; i < as2w_interface::kJointCount; ++i) t[i].q = 0.1f;
        (void)skill;
        return t;
    }
};

static void selfTestSkillPhases() {
    auto backend = std::make_shared<SelfTestBackend>();
    ActionSkillManager mgr(backend);
    SkillDef def;
    def.name = "stand";
    def.type = SkillType::Persistent;
    def.transition_time = 0.2f;
    def.transition_min_time = 0.2f;
    def.transition_timeout = 1.0f;
    mgr.registerSkill(def);
    SkillDef walk = def;
    walk.name = "walk";
    walk.allowed_from = {"stand"};
    mgr.registerSkill(walk);

    check(mgr.requestSwitch("stand").empty(), "skill_switch_ok");
    SkillTickContext ctx;
    ctx.dt = 0.02f;
    int ticks = 0;
    while (mgr.phase() != SkillPhase::Active && ticks++ < 60) {
        mgr.tick(ctx, SafetyVerdict{});
    }
    check(mgr.phase() == SkillPhase::Active, "skill_phase_flow");

    // 切到 walk（队列+退站链）
    check(mgr.requestSwitch("walk").empty(), "skill_walk_request_ok");
    ticks = 0;
    while (mgr.currentSkill() != "walk" && ticks++ < 200) {
        mgr.tick(ctx, SafetyVerdict{});
    }
    check(mgr.currentSkill() == "walk", "skill_walk_active");

    // 降级：非强制切换被拒；强制迁移权可达 stand（降级链路径）
    SafetyVerdict degraded;
    degraded.level = DegradationLevel::SoftDamp;
    degraded.send = false;
    mgr.tick(ctx, degraded);
    check(!mgr.requestSwitch("stand").empty(), "skill_degraded_rejects_normal");
    check(mgr.forceTransition("stand").empty(), "skill_forced_ok");
}

// SHA-256 三个已知向量（FIPS 180-4 附录与 NIST 例）：空串、"abc"、56 字节串（跨填充边界）
static void selfTestSha256() {
    as2w::Sha256 empty;
    check(empty.hex() == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
          "sha256_empty");
    as2w::Sha256 abc;
    const char kAbc[] = "abc";
    abc.update(reinterpret_cast<const std::uint8_t*>(kAbc), 3);
    check(abc.hex() == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad",
          "sha256_abc");
    as2w::Sha256 long56;
    const char kLong[] = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    long56.update(reinterpret_cast<const std::uint8_t*>(kLong), 56);
    check(long56.hex() == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1",
          "sha256_56_bytes");
}

// 纯软件 dry-run：全程不构造 DDS 传输（录制型传输层），不存在向机器人发送的路径
static int dryRun(const char* golden_path) {
    std::printf("=== as2w_control --dry-run（纯软件演练，不发送任何 DDS/网络数据）===\n");
    std::printf("golden: %s\n", golden_path);
    const Mapping map = as2w_interface::makeR152MeasuredMapping();
    int failures = 0;
    std::printf("[A] 确定性帧比对：我方帧编码器 vs A 工程 dump_frame（基线三帧）\n");
    failures += as2w_interface::a_parity::report(
        as2w_interface::a_parity::runParity(golden_path, map, false));
    std::printf("[B] 写线程 dry-run：合成 LowState → 真实 As2wRobotInterface → 录制帧 vs golden\n");
    failures += as2w_interface::a_parity::report(
        as2w_interface::a_parity::runWriterDryRun(map));
    std::printf("DRY-RUN %s (%d fail)\n", failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0 ? 0 : 1;
}

// 手柄影子演练：真实手柄 → 解码 → 指令映射，全部只记录；不创建 DDS 实体，机器人不动。
// 用法：--pad-shadow [seconds] [level] [device_path]
//   level 0 = 影子（动作只记录）；提高 level 可检验级别锁对不同动作的放行情况，
//   但钩子仍是空实现，不会产生任何实际效果。
static int padShadow(int argc, char** argv) {
    const int seconds = (argc > 2) ? std::atoi(argv[2]) : 30;
    const int level = (argc > 3) ? std::atoi(argv[3]) : 0;
    GamepadInput::Config icfg;
    if (argc > 4) icfg.device_path = argv[4];

    std::printf("=== as2w_control --pad-shadow（手柄影子演练，不发送任何 DDS/网络数据）===\n");
    std::printf("设备: %s, 时长 %d s, level %d（0 = 只记录）\n",
                icfg.device_path.empty() ? ("按名查找 " + icfg.device_name).c_str() : icfg.device_path.c_str(),
                seconds, level);

    GamepadInput pad(makeEvdevSource(icfg.device_name, icfg.device_path), icfg);
    PadConfig pcfg;
    pcfg.level = level;
    PadHooks hooks;  // 影子钩子：全部空实现
    hooks.switch_skill = [](const std::string&) -> std::string { return ""; };
    hooks.current_skill = [] { return std::string("stand"); };
    hooks.estop = [] {};
    hooks.set_cmd = [](float, float, float) {};
    hooks.on_event = [](const std::string& line) {
        std::printf("          %s\n", line.c_str());
        std::fflush(stdout);
    };
    PadCommandMapper mapper(pcfg, hooks);
    pad.on_connection_changed = [](const std::string& dev) {
        std::printf("          %s%s\n", dev.empty() ? "DISCONNECTED " : "CONNECTED ", dev.c_str());
        std::fflush(stdout);
    };
    pad.start();

    const auto t0 = std::chrono::steady_clock::now();
    auto next = t0;
    float since_print = 0.0f;
    while (std::chrono::steady_clock::now() - t0 < std::chrono::seconds(seconds)) {
        next += std::chrono::milliseconds(20);
        std::this_thread::sleep_until(next);
        const PadState s = pad.snapshot();
        const auto cmd = mapper.tick(s, 0.02f);
        since_print += 0.02f;
        if (since_print < 0.5f) continue;
        since_print = 0.0f;
        std::string btns;
        for (std::uint32_t i = 0; i < kPadButtonCount; ++i) {
            if (!s.pressed(static_cast<PadButton>(i))) continue;
            if (!btns.empty()) btns += '+';
            btns += padButtonName(static_cast<PadButton>(i));
        }
        const float elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - t0).count();
        std::printf("[%6.1fs] conn=%d btns=%-10s lx=%+.2f ly=%+.2f rx=%+.2f ry=%+.2f lt=%.2f rt=%.2f hat=(%+d,%+d)"
                    " | cmd=(%+.3f,%+.3f,%+.3f) gear=%d\n",
                    elapsed, s.connected ? 1 : 0, btns.empty() ? "-" : btns.c_str(), s.lx, s.ly, s.rx, s.ry,
                    s.lt, s.rt, s.hat_x, s.hat_y, cmd[0], cmd[1], cmd[2], mapper.gear());
        std::fflush(stdout);
    }
    pad.stop();
    std::printf("PAD-SHADOW 结束：事件 %llu 条\n", static_cast<unsigned long long>(pad.eventCount()));
    return 0;
}

#ifdef AS2W_HAS_DDS
static void onRunSignal(int) { as2w::requestSessionStop(); }

// DDS 类模式（--run / --preflight / --restore）共用的选项：会话选项由 as2w::applySessionOption
// 解析，这里只加各模式专用的开关。缺省值是 CPRO 上的部署路径；网卡缺省给 eth0 的机器人子网地址
// （多地址网卡必须按地址选）。返回 false = 用法错误（原因已打印）
struct RunArgs {
    as2w::SessionOptions session;
    float timeout_s = 5.0f;          // 等 LowState 首帧 / RPC 应答的上限
    bool confirm_lowcmd = false;     // --run
    bool confirm_select_ai = false;  // --restore
    std::string mode_name;           // --restore 的目标模式，缺省 ai
};

static bool parseRunArgs(int argc, char** argv, const char* mode, RunArgs& args) {
    args.session.nic = "192.0.2.100";
    args.session.skills_dir = "/data/as2w/skills";
    args.session.models_dir = "/data/as2w/models";
    try {
        for (int i = 2; i < argc; ++i) {
            const std::string a = argv[i];
            const auto next = [&]() -> std::string { return (i + 1 < argc) ? argv[++i] : ""; };
            if (a.rfind("--", 0) != 0) {
                std::fprintf(stderr, "unexpected argument for --%s: %s\n", mode, a.c_str());
                return false;
            }
            const std::string key = a.substr(2);
            if (key == "i-confirm-lowcmd-publish") {
                args.confirm_lowcmd = true;
            } else if (key == "i-confirm-select-ai") {
                args.confirm_select_ai = true;
            } else if (key == "timeout") {
                args.timeout_s = std::stof(next());
            } else if (key == "name") {
                args.mode_name = next();
            } else if (!as2w::applySessionOption(args.session, key, next())) {
                std::fprintf(stderr, "unknown --%s option: %s\n", mode, a.c_str());
                return false;
            }
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "--%s: bad option value (%s)\n", mode, e.what());
        return false;
    }
    return args.timeout_s > 0.0f;
}

static std::string msString(float seconds) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.0f", static_cast<double>(seconds * 1000.0f));
    return buf;
}

// 模型目录：与会话同一规则（显式 > $AS2W_MODEL_DIR > 仓库默认路径）
static std::string resolveModelsDir(const as2w::SessionOptions& opt) {
    std::string dir = opt.models_dir;
    if (dir.empty()) {
        if (const char* env = std::getenv("AS2W_MODEL_DIR")) dir = env;
    }
    if (dir.empty()) dir = "src/inference/robots/as2w/models";
    return dir;
}

// 预检 / 收工只需要趴姿基准，不需要传感器
struct NoSensors : as2w::SensorSource {
    as2w::ObsSensors read() override { return as2w::ObsSensors{}; }
};

// 技能栈（只装载、不运行）：预检与收工共用。Ort::Env 必须比 PolicyRunner 活得久，故声明在最前
struct SkillStack {
    Ort::Env ort_env{ORT_LOGGING_LEVEL_WARNING, "as2w_control"};
    std::shared_ptr<as2w::PolicyRunner> runner = std::make_shared<as2w::PolicyRunner>(&ort_env);
    std::shared_ptr<as2w::As2wPolicyBackend> policy =
        std::make_shared<as2w::As2wPolicyBackend>(runner, std::make_shared<NoSensors>());
    std::shared_ptr<as2w::RoutedBackend> router = std::make_shared<as2w::RoutedBackend>(policy);
    as2w::ActionSkillManager manager{router};
    as2w::SafetyMonitor safety;
    std::string models_dir;

    explicit SkillStack(const as2w::SessionOptions& opt) {
        as2w::wireSkillSafetyProfiles(manager, safety);
        as2w::SkillLoadOptions load = opt.load;
        models_dir = resolveModelsDir(opt);
        load.models_dir = models_dir;
        as2w::loadSkillDirectory(opt.skills_dir, *router, manager, load);  // 失败抛异常
    }

    // 起身磁带首帧 = 趴姿基准（与 A 键起身准入门同一参考）；门限 = 该门的 pose_error
    bool proneReference(std::array<float, as2w_interface::kLegJointCount>& prone, float& threshold,
                        std::string* error) const {
        const as2w::SkillDef* stand_up = manager.findSkill("stand_up");
        if (!stand_up) {
            if (error) *error = "skill 'stand_up' not found in the skills directory";
            return false;
        }
        for (std::size_t i = 0; i < as2w_interface::kLegJointCount; ++i) {
            prone[i] = stand_up->joint_defaults[i];
        }
        threshold = 0.5f;
        for (const auto& c : stand_up->admission_conditions) {
            if (c.type == "pose_error") threshold = c.threshold;
        }
        return true;
    }
};

// 采样 LowState：等首帧（≤ timeout_s），再采样 window_s 秒
struct LowStateSample {
    bool got = false;
    int first_frame_ms = -1;
    int rate_hz = 0;              // 采样窗口内的帧率
    int crc_bad = 0;
    as2w_interface::LowState latest{};
    float released_stable_s = 0;  // 16 轴电机 mode 全 0 且 mode_machine 不变的持续时长
    bool board_seen = false;      // 收到过 rt/lf/mainboardstate
    std::uint32_t board_state = 0;
    std::array<float, 3> board_values{};  // 电池电压 / 电机电压 / 母线电流
};

static LowStateSample sampleLowState(const std::string& nic, float timeout_s, float window_s,
                                     const as2w_interface::Mapping& map) {
    using Clock = std::chrono::steady_clock;
    LowStateSample out;
    as2w_interface::CycloneDdsTransport::Config config;
    config.nic = nic;
    as2w_interface::CycloneDdsTransport transport(config);
    std::atomic<int> frames{0};
    std::atomic<int> crc_bad{0};
    std::mutex mutex;
    as2w_interface::LowState latest{};
    Clock::time_point latest_at{};
    as2w_interface::MainBoardState board{};
    bool board_seen = false;
    transport.subscribeLowState([&](const as2w_interface::LowState& s) {
        std::lock_guard<std::mutex> lock(mutex);
        latest = s;
        latest_at = Clock::now();
        ++frames;
        if (!as2w_interface::lowStateFrameValid(s, map)) ++crc_bad;
    });
    transport.subscribeMainBoard([&](const as2w_interface::MainBoardState& b) {
        std::lock_guard<std::mutex> lock(mutex);
        board = b;
        board_seen = true;
    });

    const auto t0 = Clock::now();
    while (frames.load() == 0 &&
           Clock::now() - t0 < std::chrono::milliseconds(static_cast<long long>(timeout_s * 1000.0f))) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    if (frames.load() == 0) return out;
    out.got = true;
    out.first_frame_ms = static_cast<int>(
        std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - t0).count());
    const int f0 = frames.load();

    Clock::time_point stable_since{};
    std::uint8_t machine = 0;
    float stable_best = 0.0f;
    const auto t_end = Clock::now() + std::chrono::milliseconds(static_cast<long long>(window_s * 1000.0f));
    while (Clock::now() < t_end) {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        bool released = false;
        std::uint8_t machine_now = 0;
        {
            std::lock_guard<std::mutex> lock(mutex);
            released = latest_at != Clock::time_point{};
            for (std::size_t i = 0; i < as2w::kJointCount && released; ++i) {
                released = latest.motor_state[map[i].slot].mode == 0;
            }
            machine_now = latest.mode_machine;
        }
        const auto now = Clock::now();
        if (released && machine_now == machine) {
            if (stable_since == Clock::time_point{}) stable_since = now;
            stable_best = std::max(stable_best, std::chrono::duration<float>(now - stable_since).count());
        } else {
            machine = machine_now;
            stable_since = released ? now : Clock::time_point{};
        }
    }
    {
        std::lock_guard<std::mutex> lock(mutex);
        out.latest = latest;
        out.board_seen = board_seen;
        out.board_state = board.state[0];
        for (int k = 0; k < 3; ++k) out.board_values[static_cast<std::size_t>(k)] = board.value[static_cast<std::size_t>(k)];
    }
    out.rate_hz = frames.load() - f0;
    out.crc_bad = crc_bad.load();
    out.released_stable_s = stable_best;
    return out;
}

static std::string fileSha16(const std::string& path, long long* size) {
    if (size) *size = -1;
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return std::string();
    as2w::Sha256 sha;
    std::uint8_t buf[65536];
    std::size_t n = 0;
    long long total = 0;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) {
        sha.update(buf, n);
        total += static_cast<long long>(n);
    }
    std::fclose(f);
    if (size) *size = total;
    return sha.hex().substr(0, 16);
}
#endif

// 实机运行：装配全栈并在 DDS 接口上对接机器人；一场会话 = 一次完整循环（与 1127 相同）。
// 用法：--run --i-confirm-lowcmd-publish [--nic 地址] [--skills 目录] [--models 目录] [--log-dir 目录]
//        [--lowstate-stride N] [--pad-level N] [--pad-device 节点] [--stand-hold-seconds S]
//        [--flatstep-cap-seconds S] [--glide-exit-wheel-dq V] [--flatstep-exit-wheel-dq V]
//        [--flatstep-vx V] [--flatstep-vy V] [--flatstep-wz V] [--chain-cap-seconds S]
//        [--preposition-rate R] [--preposition-kp K] [--preposition-kd K]
//   --lowstate-stride：lowstate.csv 每 N 帧 LowState 记一行，缺省 10（100 Hz）；1 = 全速率约 1 kHz，
//   约 0.5 MB/s，只在定位振荡这类问题时用
static int runReal(int argc, char** argv) {
#ifdef AS2W_HAS_DDS
    RunArgs args;
    if (!parseRunArgs(argc, argv, "run", args)) return 2;
    const as2w::SessionOptions& opt = args.session;
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    std::printf("=== as2w_control --run（实机运行：会向机器人发布 LowCmd）===\n");
    std::printf("nic=%s skills=%s models=%s pad_level=%d pad_device=%s chain_cap=%.0fs log_dir=%s\n",
                opt.nic.c_str(), opt.skills_dir.c_str(), opt.models_dir.c_str(), opt.pad_level,
                opt.pad_device.empty() ? "(auto)" : opt.pad_device.c_str(),
                static_cast<double>(opt.chain_cap_seconds),
                opt.log_dir.empty() ? "(off)" : opt.log_dir.c_str());
    std::printf("零速门（rad/s）: 滑行 Y %.2f / 踏步出口 %.2f；踏步包络 vx %.2f vy %.2f wz %.2f（负数 = 用 yaml 值）\n",
                static_cast<double>(opt.load.glide_exit_wheel_dq),
                static_cast<double>(opt.load.flatstep_exit_wheel_dq),
                static_cast<double>(opt.load.flatstep_vx), static_cast<double>(opt.load.flatstep_vy),
                static_cast<double>(opt.load.flatstep_wz));
    if (!args.confirm_lowcmd) {
        std::printf("--run 会向机器人发布 LowCmd：确认后加 --i-confirm-lowcmd-publish。未确认，退出。\n");
        return 2;
    }
    std::signal(SIGINT, onRunSignal);
    std::signal(SIGTERM, onRunSignal);
    try {
        return as2w::runSession(opt);
    } catch (const std::exception& e) {
        std::fprintf(stderr, "as2w_control --run: %s\n", e.what());
        return 1;
    }
#else
    (void)argc;
    (void)argv;
    std::fprintf(stderr, "--run 需要 DDS_TRANSPORT=ON 且 AS2W_RUN=ON 的构建\n");
    return 2;
#endif
}

static int g_hard_failures = 0;

// 一行判定：PASS / FAIL（硬门槛，计入退出码）/ WARN（软门槛，只提示）
static void verdict(bool ok, bool hard, const char* name, const std::string& detail) {
    std::printf("%s %s %s  (%s)\n", ok ? "PASS" : (hard ? "FAIL" : "WARN"), hard ? "[硬]" : "[软]", name,
                detail.c_str());
    if (!ok && hard) ++g_hard_failures;
}

static float proneError(const as2w_interface::LowState& state, const as2w_interface::Mapping& map,
                        const std::array<float, as2w_interface::kLegJointCount>& prone) {
    float max_err = 0.0f;
    for (std::size_t i = 0; i < as2w_interface::kLegJointCount; ++i) {
        max_err = std::max(max_err, std::fabs(state.motor_state[map[i].slot].q - prone[i]));
    }
    return max_err;
}

// 预检（只读，不向机器人发任何动作）：对应 1127 会话脚本的 step1–4，外加 roboparty 自己的资产检查。
//   1 自检        CRC / 映射 / 组帧 / 相位机 / SHA-256（与 --self-test 相同）
//   2 资产        可执行文件、技能 yaml、模型：装载 + 预热，打印大小与 SHA-256 前 16 位，供与交付说明核对
//   3 链路        LowState 首帧、帧率、CRC、mode_machine
//   4 电机已卸力  16 轴电机 mode=0 持续 500 ms（硬）；趴姿在起身磁带首帧附近（软）
//   5 控制权      CheckMode 只读：name 为空才算原厂运控已让出
//   6 板卡状态    有帧则打印电池 / 母线
// 退出码 0 = 可以进入 --run；1 = 有硬门槛不过。
static int runPreflight(int argc, char** argv) {
#ifdef AS2W_HAS_DDS
    RunArgs args;
    if (!parseRunArgs(argc, argv, "preflight", args)) return 2;
    const as2w::SessionOptions& opt = args.session;
    g_hard_failures = 0;
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    std::printf("=== as2w_control --preflight（只读预检：不向机器人发任何动作）===\n");
    std::printf("nic=%s skills=%s models=%s\n", opt.nic.c_str(), opt.skills_dir.c_str(),
                opt.models_dir.c_str());

    // 1) 自检
    const int fail_before = g_fail;
    selfTestCrc();
    selfTestMappingCodec();
    selfTestSkillPhases();
    selfTestSha256();
    verdict(g_fail == fail_before, true, "自检", std::to_string(g_fail - fail_before) + " 项失败");

    // 2) 资产：清单 + 装载 + 预热
    std::array<float, as2w_interface::kLegJointCount> prone{};
    float prone_threshold = 0.5f;
    try {
        long long size = -1;
        std::string exe_sha;
        try {
            exe_sha = fileSha16(std::filesystem::read_symlink("/proc/self/exe").string(), &size);
        } catch (const std::exception&) {
            size = -1;
        }
        std::printf("ASSET exe    as2w_control  %lld B  %s\n", size, exe_sha.c_str());
        SkillStack stack(opt);
        for (const auto& entry : std::filesystem::directory_iterator(opt.skills_dir)) {
            if (entry.path().extension() != ".yaml" && entry.path().extension() != ".yml") continue;
            long long yaml_size = -1;
            const std::string sha = fileSha16(entry.path().string(), &yaml_size);
            std::printf("ASSET yaml   %s  %lld B  %s\n", entry.path().filename().string().c_str(),
                        yaml_size, sha.c_str());
        }
        for (const auto& kv : stack.policy->defs()) {
            const auto& def = kv.second;
            if (def.model_file.empty()) continue;
            const std::string path = stack.models_dir + "/" + def.model_file;
            long long model_size = -1;
            const std::string sha = fileSha16(path, &model_size);
            std::vector<int> extra_in, extra_out;
            if (def.history_size > 0) {
                extra_in = {def.history_size * def.obs_size, 3};
                extra_out = {def.action_size};
            }
            stack.runner->load(def.name, path, def.obs_size, def.action_size, extra_in, extra_out);
            std::vector<std::vector<float>> warm(static_cast<std::size_t>(1 + extra_in.size()));
            warm[0].assign(static_cast<std::size_t>(def.obs_size), 0.0f);
            for (std::size_t k = 0; k < extra_in.size(); ++k) {
                warm[k + 1].assign(static_cast<std::size_t>(extra_in[k]), 0.0f);
            }
            const auto t0 = std::chrono::steady_clock::now();
            stack.runner->inferMulti(def.name, warm);
            const float first_ms =
                std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count();
            std::printf("ASSET model  %s (%s: %d -> %d)  %lld B  %s  首次推理 %.1f ms\n", def.name.c_str(),
                        def.model_file.c_str(), def.obs_size, def.action_size, model_size, sha.c_str(), first_ms);
        }
        std::string error;
        if (!stack.proneReference(prone, prone_threshold, &error)) throw std::runtime_error(error);
        verdict(true, true, "资产", "技能、磁带与模型全部装载并预热");
    } catch (const std::exception& e) {
        prone_threshold = 0.0f;
        verdict(false, true, "资产", e.what());
    }

    // 3) 链路；4) 电机已卸力与趴姿
    const auto map = as2w_interface::makeR152MeasuredMapping();
    const LowStateSample sample = sampleLowState(opt.nic, args.timeout_s, 1.0f, map);
    verdict(sample.got, true, "LowState",
            sample.got ? "首帧 " + std::to_string(sample.first_frame_ms) + " ms"
                       : "超时：检查网卡 " + opt.nic + " 与机器人上电");
    if (sample.got) {
        verdict(sample.rate_hz >= 500, true, "LowState 帧率",
                std::to_string(sample.rate_hz) + " 帧/秒（期望约 1000）");
        verdict(sample.crc_bad == 0, true, "LowState CRC", std::to_string(sample.crc_bad) + " 帧校验失败");
        verdict(sample.latest.mode_machine == 2, true, "mode_machine",
                std::to_string(sample.latest.mode_machine) + "（期望 2）");
        verdict(sample.released_stable_s >= 0.5f, true, "电机已卸力",
                sample.released_stable_s >= 0.5f
                    ? "16 轴 mode=0 已稳定 500 ms"
                    : "有电机 mode 非 0：原厂运控仍在位，或另有写端");
        if (prone_threshold > 0.0f) {
            const float err = proneError(sample.latest, map, prone);
            verdict(err <= prone_threshold, false, "趴姿",
                    err <= prone_threshold
                        ? "关节在趴姿附近，最大偏差 " + std::to_string(err) + " rad"
                        : "不是趴姿，最大偏差 " + std::to_string(err) +
                              " rad：按 A 会被起身准入门拦下");
        }
        if (sample.board_seen) {
            std::printf("INFO 板卡状态  state=0x%x  battery=%.1fV motor=%.1fV %.1fA\n",
                        static_cast<unsigned>(sample.board_state),
                        static_cast<double>(sample.board_values[0]),
                        static_cast<double>(sample.board_values[1]),
                        static_cast<double>(sample.board_values[2]));
        } else {
            std::printf("INFO 板卡状态  rt/lf/mainboardstate 1 s 内无帧（不影响运行，只是没有电压 / 电流记录）\n");
        }
    }

    // 5) 控制权（只读 CheckMode）
    try {
        as2w_interface::UnitreeApiRpc::Config config;
        config.nic = opt.nic;
        config.timeout_s = args.timeout_s;
        as2w_interface::UnitreeApiRpc rpc(config);
        const auto mode = as2w_interface::api_client::checkMode(rpc);
        std::printf("  %s\n", as2w_interface::api_client::modeLine(mode).c_str());
        verdict(mode.rc == 0, true, "主控应答",
                mode.rc == 0 ? "CheckMode rc=0"
                             : "rc=" + std::to_string(mode.rc) +
                                   (mode.rc == as2w_interface::api_client::kRcTimeout ? "（超时：主控不可达）" : ""));
        const bool released = mode.rc == 0 && mode.name.empty();
        verdict(released, true, "控制权已让出",
                released ? "原厂运控已释放" : "原厂运控在位（" + mode.name + "）：先运行 as2w_control_release prepare");
    } catch (const std::exception& e) {
        verdict(false, true, "控制权", e.what());
    }

    const bool pass = g_hard_failures == 0;
    std::printf("PREFLIGHT %s（%d 项硬门槛不过%s）\n", pass ? "PASS" : "FAIL", g_hard_failures,
                pass ? "，可以进入 --run" : "");
    return pass ? 0 : 1;
#else
    (void)argc;
    (void)argv;
    std::fprintf(stderr, "--preflight 需要 DDS_TRANSPORT=ON 且 AS2W_RUN=ON 的构建\n");
    return 2;
#endif
}

// 收工：把控制权还给原厂运控（1127 的 motion-select eth0 ai）并回读确认。
// 实机实测 SelectMode("ai") 会直接让狗从趴下起立，所以先确认机器人是趴姿，并要求显式确认。
static int runRestore(int argc, char** argv) {
#ifdef AS2W_HAS_DDS
    RunArgs args;
    if (!parseRunArgs(argc, argv, "restore", args)) return 2;
    const as2w::SessionOptions& opt = args.session;
    const std::string target = args.mode_name.empty() ? "ai" : args.mode_name;
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    std::printf("=== as2w_control --restore（收工：把控制权还给原厂运控 %s）===\n", target.c_str());
    std::printf("SelectMode 会让机器人从趴下起立，周围留出空间。\n");
    if (!args.confirm_select_ai) {
        std::printf("未确认：加 --i-confirm-select-ai 才会发 SelectMode。退出。\n");
        return 2;
    }
    try {
        SkillStack stack(opt);
        std::array<float, as2w_interface::kLegJointCount> prone{};
        float threshold = 0.5f;
        std::string error;
        if (!stack.proneReference(prone, threshold, &error)) throw std::runtime_error(error);
        const auto map = as2w_interface::makeR152MeasuredMapping();
        const LowStateSample sample = sampleLowState(opt.nic, args.timeout_s, 0.5f, map);
        if (!sample.got) {
            std::printf("RESTORE FAIL（LowState 超时：检查网卡 %s 与机器人上电）\n", opt.nic.c_str());
            return 1;
        }
        const float err = proneError(sample.latest, map, prone);
        if (err > threshold) {
            std::printf("RESTORE FAIL（机器人不在趴姿：最大偏差 %.2f rad 超过 %.2f）。先让它趴下。\n",
                        static_cast<double>(err), static_cast<double>(threshold));
            return 1;
        }
        as2w_interface::UnitreeApiRpc::Config config;
        config.nic = opt.nic;
        config.timeout_s = args.timeout_s;
        as2w_interface::UnitreeApiRpc rpc(config);
        const auto before = as2w_interface::api_client::checkMode(rpc);
        std::printf("%s\n", as2w_interface::api_client::modeLine(before).c_str());
        if (before.rc == 0 && before.name == target) {
            std::printf("原厂运控已是 %s，无需切换\n", target.c_str());
            return 0;
        }
        const auto r = as2w_interface::api_client::selectMode(rpc, target);
        std::printf("MotionSwitcher SelectMode(\"%s\") rc=%d\n", target.c_str(), static_cast<int>(r.rc));
        std::this_thread::sleep_for(std::chrono::seconds(1));
        const auto after = as2w_interface::api_client::checkMode(rpc);
        std::printf("%s\n", as2w_interface::api_client::modeLine(after).c_str());
        const bool ok = r.rc == 0 && after.rc == 0 && after.name == target;
        std::printf("RESTORE %s\n", ok ? "PASS" : "FAIL");
        return ok ? 0 : 1;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "as2w_control --restore: %s\n", e.what());
        return 1;
    }
#else
    (void)argc;
    (void)argv;
    std::fprintf(stderr, "--restore 需要 DDS_TRANSPORT=ON 且 AS2W_RUN=ON 的构建\n");
    return 2;
#endif
}

int main(int argc, char** argv) {
    std::printf("as2w_control (OHOS native shell v0)\n");
    if (argc >= 2 && std::strcmp(argv[1], "--version") == 0) {
        std::printf("v0.5.0 self-test + dry-run + pad-shadow + run + preflight + restore\n");
        return 0;
    }
    // DDS 类模式：网卡不匹配、模型打不开等以异常抛出，这里统一打印后以 1 退出（不核心转储）
    try {
        if (argc >= 2 && std::strcmp(argv[1], "--run") == 0) {
            return runReal(argc, argv);
        }
        if (argc >= 2 && std::strcmp(argv[1], "--preflight") == 0) {
            return runPreflight(argc, argv);
        }
        if (argc >= 2 && std::strcmp(argv[1], "--restore") == 0) {
            return runRestore(argc, argv);
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "as2w_control: %s\n", e.what());
        return 1;
    }
    if (argc >= 2 && std::strcmp(argv[1], "--pad-shadow") == 0) {
        return padShadow(argc, argv);
    }
    if (argc >= 2 && std::strcmp(argv[1], "--dry-run") == 0) {
        // golden 路径缺省为部署目录下的 A 参考文件
        const char* golden = (argc >= 3) ? argv[2] : "/data/as2w/a_dump_frame_ref.txt";
        return dryRun(golden);
    }
    if (argc < 2 || std::strcmp(argv[1], "--self-test") != 0) {
        std::printf("用法: as2w_control --self-test | --dry-run [golden.txt] | --pad-shadow [秒] [level] [设备节点] | --version\n");
        std::printf("      as2w_control --preflight [--nic 地址] [--skills 目录] [--models 目录]\n");
        std::printf("      as2w_control --run --i-confirm-lowcmd-publish [--nic 地址] [--skills 目录] [--models 目录]\n");
        std::printf("                         [--log-dir 目录] [--lowstate-stride N] [--pad-level N] [--stand-hold-seconds S]\n");
        std::printf("                         [--flatstep-cap-seconds S]\n");
        std::printf("                         [--glide-exit-wheel-dq V] [--flatstep-exit-wheel-dq V] [--flatstep-vx V --flatstep-vy V --flatstep-wz V]\n");
        std::printf("                         [--chain-cap-seconds S] [--preposition-rate R] [--timeout S]\n");
        std::printf("      as2w_control --restore --i-confirm-select-ai [--nic 地址] [--skills 目录] [--models 目录]\n");
        std::printf("  --dry-run: 纯软件演练，不创建 DDS 实体，不向机器人发送任何数据\n");
        std::printf("  --pad-shadow: 手柄影子演练，只记录动作，不向机器人发送任何数据\n");
        std::printf("  --preflight: 只读预检（自检、资产、链路、控制权），不发任何动作\n");
        std::printf("  --run: 实机运行，向机器人发布 LowCmd；需要 DDS_TRANSPORT=ON 且 AS2W_RUN=ON 的构建\n");
        std::printf("  --restore: 收工，把控制权还给原厂运控（会让机器人起立）\n");
        return 1;
    }

    selfTestCrc();
    selfTestMappingCodec();
    selfTestSkillPhases();
    selfTestSha256();

    std::printf("SELF-TEST %s (%d pass, %d fail)\n",
                g_fail == 0 ? "PASS" : "FAIL", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

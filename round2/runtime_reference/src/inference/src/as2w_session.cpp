// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688

#include "as2w_session.hpp"

#include <array>
#include <atomic>
#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <onnxruntime_cxx_api.h>

#include "action_skill_manager.hpp"
#include "as2w_bringup.hpp"
#include "as2w_interface/as2w_robot_interface.hpp"
#include "as2w_interface/cyclonedds_transport.hpp"
#include "as2w_interface/hg_remote.hpp"
#include "as2w_interface/mapping.hpp"
#include "as2w_run_log.hpp"
#include "core/policy_runner.hpp"
#include "core/routed_backend.hpp"
#include "core/skill_backend.hpp"
#include "core/skill_safety_wiring.hpp"
#include "gamepad/gamepad_input.hpp"
#include "gamepad/pad_command_mapper.hpp"
#include "safety/as2w_safety_monitor.hpp"

namespace as2w {
namespace {

using Clock = std::chrono::steady_clock;

std::atomic<bool> g_stop{false};

// 状态机键名 → 两路输入上对应的按键：原厂遥控的按键位、F710 的逻辑键
struct KeyDef {
    const char* name;
    std::uint16_t hg_bit;
    PadButton pad;
};

constexpr KeyDef kKeys[] = {
    {"A", as2w_interface::kHgBtnA, PadButton::A},
    {"B", as2w_interface::kHgBtnB, PadButton::B},
    {"X", as2w_interface::kHgBtnX, PadButton::X},
    {"Y", as2w_interface::kHgBtnY, PadButton::Y},
    {"START", as2w_interface::kHgBtnStart, PadButton::Start},
};

// F710 动作所需的最低级别，阈值与 PadCommandMapper 同一份
int padLevelRequired(const PadConfig& cfg, const char* key) {
    const std::string k = key;
    if (k == "A") return cfg.level_stand;
    if (k == "Y") return cfg.level_lie_down;
    if (k == "X") return cfg.level_estop;
    if (k == "START") return cfg.level_step;
    return cfg.level_rise;  // B
}

// 一行日志：标准输出 + events.log
void say(RunLog& log, const char* fmt, ...) __attribute__((format(printf, 2, 3)));
void say(RunLog& log, const char* fmt, ...) {
    char buf[512];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    std::printf("%s\n", buf);
    log.event(buf);
}

const char* phaseName(SkillPhase phase) {
    switch (phase) {
        case SkillPhase::Idle:
            return "Idle";
        case SkillPhase::Arming:
            return "Arming";
        case SkillPhase::Transition:
            return "Transition";
        case SkillPhase::Active:
            return "Active";
        case SkillPhase::Retiring:
            return "Retiring";
    }
    return "?";
}

// 会话结束时把安全日志的尾部打出来（限幅带 warn 只记日志、各类急停原因）
void dumpSafetyLog(const SafetyMonitor& safety, RunLog& log) {
    for (const auto& e : safety.dumpLog(8)) {
        say(log, "  safety log: level=%d %s", static_cast<int>(e.level), e.reason.c_str());
    }
}

// 观察 500 ms 已释放状态（电机 mode=0、mode_machine 稳定）。5 s 内等不到或收到停止请求返回 false
bool waitReleasedStable(as2w_interface::As2wRobotInterface& robot,
                        const as2w_interface::Mapping& map) {
    const auto t0 = Clock::now();
    Clock::time_point stable_since{};
    std::uint8_t stable_machine = 0;
    while (!g_stop.load()) {
        bool released = false;
        const auto now = Clock::now();
        {
            const auto s = robot.snapshot();
            released = s.valid;
            for (std::size_t i = 0; i < as2w_interface::kJointCount && released; ++i) {
                released = s.frame.motor_state[map[i].slot].mode == 0;
            }
            if (released && s.frame.mode_machine == stable_machine) {
                if (stable_since == Clock::time_point{}) stable_since = now;
            } else {
                stable_machine = s.frame.mode_machine;
                stable_since = released ? now : Clock::time_point{};
            }
        }
        if (released && now - stable_since >= std::chrono::milliseconds(500)) return true;
        if (now - t0 > std::chrono::seconds(5)) return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}

// 预置（吊装状态，--preposition-rate > 0）：腿不在趴姿时按 A 会被起身准入门拦下。
// 第一次按住 A：以低增益把腿从当前姿态慢速（每拍最多 rate·dt）送到磁带首帧，到位后保持；
// 松开 A 再按 A 才进入 stand_up（等同地面上的按 A）。爬行途中松开 A：以同样速度回到起始姿态，
// 再转被动阻尼。只在等待态（Idle）起作用，之后与普通 --run 完全相同。
class PrePosition {
public:
    PrePosition(float rate, float kp, float kd) : rate_(rate), kp_(kp), kd_(kd) {}

    // A 键按下边沿。返回 true = 这次边沿已被预置吃掉，不要再送状态机
    bool onPress(const as2w_interface::JointSensors& s, const std::array<float, 12>& goal) {
        if (state_ == State::Hold) {
            state_ = State::Done;  // 到位后按 A：交给状态机（起身），预置到此结束
            return false;
        }
        if (state_ != State::Idle) return true;  // 爬行 / 回退中再按 A：忽略
        goal_ = goal;
        for (int i = 0; i < 12; ++i) start_[static_cast<std::size_t>(i)] = s.q[static_cast<std::size_t>(i)];
        as2w::BringupOptions o;
        o.mode = as2w::BringupMode::Hold;
        o.kp = kp_;
        o.kd = kd_;
        motion_ = std::make_unique<as2w::BringupMotion>(o, start_);
        state_ = State::Ramp;
        return true;
    }

    // 每拍（等待态调用）。返回 true = 正在发预置目标（targets 已填）；reached = 这一拍刚到位
    bool step(bool a_held, as2w_interface::JointTargets& targets, bool& reached) {
        reached = false;
        if (state_ == State::Idle || state_ == State::Done) return false;
        if (state_ == State::Ramp) {
            if (!a_held) {
                state_ = State::Back;
            } else if (motion_->rampStep(goal_, rate_)) {
                state_ = State::Hold;
                reached = true;
            }
        } else if (state_ == State::Back) {
            if (motion_->rampStep(start_, rate_)) state_ = State::Idle;
        }
        if (state_ == State::Idle) return false;
        targets = motion_->lastTarget();
        return true;
    }

    // 正在爬行 / 保持 / 回退：等待态还在发预置目标
    bool active() const { return state_ != State::Idle && state_ != State::Done; }
    // 已到位、低增益保持中（等下一次按 A）
    bool holding() const { return state_ == State::Hold; }
    // 结束预置：以同样速度回到起始姿态（会话退出前的收尾）
    void abort() {
        if (active() && state_ != State::Back) state_ = State::Back;
    }

private:
    enum class State { Idle, Ramp, Hold, Back, Done };
    float rate_, kp_, kd_;
    std::array<float, 12> goal_{}, start_{};
    std::unique_ptr<as2w::BringupMotion> motion_;
    State state_ = State::Idle;
};

}  // namespace

void requestSessionStop() { g_stop.store(true); }

int runSession(const SessionOptions& opt) {
    using as2w_interface::As2wRobotInterface;
    using InterfaceError = As2wRobotInterface::InterfaceError;
    using WakePhase = As2wRobotInterface::WakePhase;

    const auto map = as2w_interface::makeR152MeasuredMapping();
    const auto session_t0 = Clock::now();
    // 运行数据落盘：任何文件打不开都在这里抛异常，先于任何 DDS 实体与运动。
    // 目录来源：--log-dir > $AS2W_LOG_DIR > 不落盘；LowState 抽样步长来自 --lowstate-stride
    std::string log_dir = opt.log_dir;
    if (log_dir.empty()) {
        if (const char* env = std::getenv("AS2W_LOG_DIR")) log_dir = env;
    }
    RunLog log({log_dir, opt.log_state_stride, map});
    if (log.enabled()) say(log, "AS2W: run log in %s", log.path().c_str());

    // 1) DDS 传输 + 机器人接口。直接构造 CycloneDdsTransport，不经静态初始化注册的传输工厂：
    //    本模块放进静态库再被链接时也一定生效。启用落盘时套一层记录
    as2w_interface::CycloneDdsTransport::Config transport_config;
    transport_config.nic = opt.nic;
    std::unique_ptr<as2w_interface::FrameTransport> transport =
        std::make_unique<as2w_interface::CycloneDdsTransport>(transport_config);
    if (log.enabled()) transport = std::make_unique<LoggingTransport>(std::move(transport), log);
    // 板卡状态来自 DDS 线程：互斥保护最新值，主循环每拍取一份
    std::mutex board_mutex;
    std::optional<as2w_interface::MainBoardState> board_latest;
    transport->subscribeMainBoard([&](const as2w_interface::MainBoardState& board) {
        std::lock_guard<std::mutex> lock(board_mutex);
        board_latest = board;
    });
    As2wRobotInterface robot(map, std::move(transport));
    std::string reason;
    if (!robot.handshake(std::chrono::milliseconds(5000), &reason)) {
        std::fprintf(stderr, "ERROR: no LowState within 5s (%s). Aborting; no LowCmd published.\n",
                     reason.c_str());
        return 1;
    }
    // 2) 观察 500 ms 已释放状态（电机 mode=0、mode_machine 稳定）再启动写线程（A 工程同序）
    if (!waitReleasedStable(robot, map)) {
        std::fprintf(stderr,
                     "ERROR: no stable released LowState within 5s. Aborting; no LowCmd published.\n");
        return 1;
    }
    say(log, "Released feedback stable.");

    // 模型目录：显式给定的 > $AS2W_MODEL_DIR > 仓库默认路径
    std::string models_dir = opt.models_dir;
    if (models_dir.empty()) {
        if (const char* env = std::getenv("AS2W_MODEL_DIR")) models_dir = env;
    }
    if (models_dir.empty()) models_dir = "src/inference/robots/as2w/models";
    SkillLoadOptions load = opt.load;
    load.models_dir = models_dir;

    // 3) 栈装配：推理 → 后端 → 路由 → 状态机 → 安全
    Ort::Env ort_env(ORT_LOGGING_LEVEL_WARNING, "as2w_session");
    auto runner = std::make_shared<PolicyRunner>(&ort_env);
    auto sensor_source = std::make_shared<RobotSensorSource>(&robot);
    auto policy = std::make_shared<As2wPolicyBackend>(runner, sensor_source);
    auto router_ptr = std::make_shared<RoutedBackend>(policy);
    ActionSkillManager manager(router_ptr);
    manager.setChainCap(opt.chain_cap_seconds);
    SafetyMonitor safety;
    wireSkillSafetyProfiles(manager, safety);

    const int n = loadSkillDirectory(opt.skills_dir, *router_ptr, manager, load);
    say(log, "AS2W: %d skills loaded from %s", n, opt.skills_dir.c_str());

    // 预置（吊装状态）：目标 = stand_up 的准入姿态（装载期由磁带首帧换算而来）
    std::unique_ptr<PrePosition> preposition;
    std::array<float, 12> preposition_goal{};
    if (opt.preposition_rate > 0.0f) {
        if (const SkillDef* su = manager.findSkill("stand_up")) {
            for (int i = 0; i < 12; ++i) preposition_goal[static_cast<std::size_t>(i)] = su->joint_defaults[static_cast<std::size_t>(i)];
            preposition = std::make_unique<PrePosition>(opt.preposition_rate, opt.preposition_kp, opt.preposition_kd);
            say(log, "AS2W: preposition on (rate %.2f rad/s, legs %d/%d): hold A to move the legs slowly to the "
                     "prone pose, release, then press A to stand up",
                opt.preposition_rate, static_cast<int>(opt.preposition_kp), static_cast<int>(opt.preposition_kd));
        } else {
            say(log, "AS2W: --preposition-rate given but no stand_up skill; preposition disabled");
        }
    }

    // 策略模型按技能名注册（状态机用技能名找后端，后端用技能名找模型）
    for (const auto& kv : policy->defs()) {
        const auto& def = kv.second;
        if (def.model_file.empty()) continue;
        std::vector<int> extra_in, extra_out;
        if (def.history_size > 0) {
            extra_in = {def.history_size * def.obs_size, 3};
            extra_out = {def.action_size};
        }
        runner->load(def.name, models_dir + "/" + def.model_file, def.obs_size, def.action_size,
                     extra_in, extra_out);
        // 预热：ORT 的第一次 Run 要做图初始化与内存分配，可能比看门狗的主循环停喂门限还长；
        // 放在写线程与看门狗启动之前做掉，第一个策略拍就不会因此被当成卡死而软阻尼
        std::vector<std::vector<float>> warm(static_cast<std::size_t>(1 + extra_in.size()));
        warm[0].assign(static_cast<std::size_t>(def.obs_size), 0.0f);
        for (std::size_t k = 0; k < extra_in.size(); ++k) {
            warm[k + 1].assign(static_cast<std::size_t>(extra_in[k]), 0.0f);
        }
        const auto warm_t0 = Clock::now();
        runner->inferMulti(def.name, warm);
        const auto warm_ms = std::chrono::duration<float, std::milli>(Clock::now() - warm_t0).count();
        say(log, "AS2W: model '%s' loaded (%s: %d -> %d, first inference %.1f ms)", def.name.c_str(),
            def.model_file.c_str(), def.obs_size, def.action_size, warm_ms);
    }

    // 电机 / 板卡告警位监视：每次变化记日志，连续越界给出急停原因
    ProtectionMonitor protection(opt.protection, map, [&log](const std::string& line) {
        say(log, "AS2W PROTECT %s", line.c_str());
    });

    // 4) 安全钩子：A 工程语义——姿态类保护与限幅 hard 一律急停（被动阻尼），不强制切站姿
    bool in_fallback = false;
    SafetyHooks hooks;
    hooks.on_soft_damp = [&](float kd) {
        robot.emergencyPassive(kd);
        manager.forceIdle("soft damp");
        say(log, "AS2W SAFETY: soft damp (kd=%.1f) reason=%s", kd, safety.latestVerdict().reason.c_str());
    };
    hooks.on_fallback_stand = [&]() {
        if (in_fallback) return;
        in_fallback = true;  // requestSoftDamp 会再次进入本钩子
        safety.requestSoftDamp("attitude guard");
        in_fallback = false;
    };
    hooks.on_stop = [&]() {
        robot.emergencyStop();
        manager.forceIdle("stop");
        say(log, "AS2W SAFETY: STOP (publishing halted)");
    };
    safety.setHooks(hooks);

    // 条件触发的急停：状态机在自身锁内回调，这里只置标志，主循环里再转给 SafetyMonitor
    std::atomic<bool> emergency_req{false};
    std::string emergency_reason;
    manager.on_emergency = [&](const std::string&, const std::string& r) {
        emergency_reason = r;
        emergency_req.store(true);
    };

    // 5) 启动写线程（唤醒序列：零增益 → 等 mode 回读 → kd 爬升）。
    // 看门狗启动前先喂一拍 LowState：否则它的第一拍可能跑在主循环第一次喂之前，
    // 把"尚未收到"当成断流，在唤醒阶段就误触发急停
    robot.setPassive();
    robot.setStopping(true);
    robot.start();
    safety.onLowState(robot.snapshot());
    safety.start();

    // 6) F710（可选）：pad_level > 0 才接入，后台线程自动查找与重连；析构时自动停止
    std::unique_ptr<GamepadInput> pad;
    const PadConfig pad_thresholds;
    if (opt.pad_level > 0) {
        GamepadInput::Config pad_config;
        if (!opt.pad_device.empty()) pad_config.device_path = opt.pad_device;
        auto source = makeEvdevSource(pad_config.device_name, pad_config.device_path);
        if (source) {
            pad = std::make_unique<GamepadInput>(std::move(source), pad_config);
            pad->on_connection_changed = [&log](const std::string& dev) {
                say(log, "PAD %s%s", dev.empty() ? "DISCONNECTED " : "CONNECTED ", dev.c_str());
            };
            pad->start();
        } else {
            say(log, "AS2W: no evdev on this platform; F710 disabled");
        }
    }
    say(log, "AS2W: input = factory remote%s", pad ? (" + F710 (level " + std::to_string(opt.pad_level) + ")").c_str() : " only");

    std::uint16_t prev_buttons = 0;
    Clock::time_point ready_at{}, prone_since{}, last_remote_ok{}, last_fed{};
    Clock::time_point preposition_hold_since{};  // 预置到位后开始保持的时刻（600 s 上限用）
    bool session_started = false, prone_timer = false, prone_complete = false;
    // 趴下脚本走完才算"趴下完成"（之后等 1 s 停发）；急停回 Idle 不算
    manager.on_transition = [&log, &prone_complete](const std::string& from, const std::string& to,
                                                     const std::string& why) {
        say(log, "[%s] → %s (%s)", from.c_str(), to.c_str(), why.c_str());
        if (from == "squat" && to == "Passive") prone_complete = true;
    };

    auto next = Clock::now();
    while (!g_stop.load()) {
        next += std::chrono::milliseconds(20);
        std::this_thread::sleep_until(next);
        const auto sample = robot.snapshot();
        if (!sample.valid) continue;
        const auto now = Clock::now();
        const bool ready = robot.wakePhase() == WakePhase::Ready;
        const float t_s = std::chrono::duration<float>(now - session_t0).count();

        // ---- 电机 / 板卡告警位：连续越界 → 与 X 键同一条软阻尼通路 ----
        {
            std::optional<as2w_interface::MainBoardState> board;
            {
                std::lock_guard<std::mutex> lock(board_mutex);
                board = board_latest;
            }
            std::string fault;
            if (protection.update(sample.frame, board ? &*board : nullptr, t_s, &fault)) {
                say(log, "AS2W PROTECTION: emergency (%s)", fault.c_str());
                safety.requestSoftDamp("protection: " + fault);
            }
        }

        // ---- 输入：原厂遥控（LowState 遥控字段）与 F710（可选）----
        const auto remote = as2w_interface::decodeHgRemote(sample.frame.wireless_remote);
        if (remote.valid) last_remote_ok = now;
        const std::uint16_t remote_buttons = remote.valid ? remote.buttons : 0;
        std::uint16_t pad_buttons = 0;
        bool pad_connected = false;
        float pad_lx = 0.0f, pad_rx = 0.0f, pad_ly = 0.0f;
        if (pad) {
            const PadState p = pad->snapshot();
            pad_connected = p.connected;
            if (p.connected) {
                for (const auto& k : kKeys) {
                    if (p.pressed(k.pad)) {
                        pad_buttons = static_cast<std::uint16_t>(pad_buttons | k.hg_bit);
                    }
                }
                if (opt.pad_level >= pad_thresholds.level_velocity) {
                    pad_lx = p.lx;
                    pad_rx = p.rx;
                    pad_ly = p.ly;
                }
            }
        }

        // ---- 按键：边沿送状态机；X 是急停，直送安全监视器 ----
        for (const auto& k : kKeys) {
            const bool remote_down = (remote_buttons & k.hg_bit) != 0;
            const bool pad_down = (pad_buttons & k.hg_bit) != 0;
            const bool down = remote_down || pad_down;
            const bool was = (prev_buttons & k.hg_bit) != 0;
            const char* source = remote_down ? "" : " (pad)";
            // 原厂遥控不经级别锁；只有 F710 按下的动作按级别锁放行
            const bool pad_blocked = !remote_down && opt.pad_level < padLevelRequired(pad_thresholds, k.name);
            if (down && !was) {
                if (pad_blocked) {
                    say(log, "KEY %s (pad) from %s: ignored (level %d < %d)", k.name,
                        manager.currentSkill().c_str(), opt.pad_level,
                        padLevelRequired(pad_thresholds, k.name));
                } else if (k.hg_bit == as2w_interface::kHgBtnX) {
                    if (!ready) {
                        say(log, "[Startup] X%s → EmergencyDamping; stop publisher", source);
                        robot.emergencyStop();
                        robot.shutdown();
                        return 0;
                    }
                    say(log, "[%s] → EmergencyDamping (X key%s)", manager.currentSkill().c_str(), source);
                    manager.forceIdle("X key");
                    safety.requestSoftDamp("X key");
                } else {
                    // 预置开启且仍在等待态：第一次按 A 是"开始慢速送到趴姿"，不送状态机
                    bool pre_start = false;
                    std::string r;
                    if (std::strcmp(k.name, "A") == 0 && preposition && manager.phase() == SkillPhase::Idle &&
                        preposition->onPress(robot.readSensors().joints, preposition_goal)) {
                        pre_start = true;
                        ready_at = now;  // 预置期间重新起算"120 s 内没按 A"的退出计时
                    } else {
                        r = manager.pressKey(k.name);
                    }
                    say(log, "KEY %s%s from %s: %s", k.name, source, manager.currentSkill().c_str(),
                        pre_start ? "preposition start (hold A)" : (r.empty() ? "accepted" : r.c_str()));
                }
            }
            manager.setKeyLevel(k.name, down);
        }
        prev_buttons = static_cast<std::uint16_t>(remote_buttons | pad_buttons);
        const bool a_held = (prev_buttons & as2w_interface::kHgBtnA) != 0;

        // ---- 上下文 ----
        as2w::SkillTickContext ctx;
        ctx.dt = 0.02f;
        ctx.sensors = robot.readSensors().joints;
        ctx.gravity = projectedGravity(sample.frame.imu_state.quaternion);  // core/obs_builder.hpp
        // F710 已连接且达到速度级别时摇杆取 F710，否则取原厂遥控（两路轴的符号约定一致）
        const bool pad_steering = pad_connected && opt.pad_level >= pad_thresholds.level_velocity;
        if (pad_steering) {
            ctx.sticks = {pad_lx, pad_rx, pad_ly};
        } else {
            ctx.sticks = {remote.valid ? remote.lx : 0.0f, remote.valid ? remote.rx : 0.0f,
                          remote.valid ? remote.ly : 0.0f};
        }
        ctx.remote_valid = pad_connected ||
                           (last_remote_ok != Clock::time_point{} &&
                            now - last_remote_ok <= std::chrono::milliseconds(200));
        // 看门狗只在收到新 LowState 时喂：拿旧快照反复喂会让断流检测失效
        if (sample.received != last_fed) {
            last_fed = sample.received;
            safety.onLowState(sample);
        }

        // ---- 状态机 + 安全 ----
        const auto verdict = safety.consumeVerdict();
        const as2w::ChannelOutput out = manager.tick(ctx, verdict);
        if (emergency_req.exchange(false)) safety.requestSoftDamp(emergency_reason);

        const bool idle = manager.phase() == SkillPhase::Idle;
        const std::string cur = manager.currentSkill();
        as2w_interface::JointTargets targets{};
        for (int i = 0; i < as2w_interface::kJointCount; ++i) {
            const auto j = static_cast<std::size_t>(i);
            targets[j].q = out.q_des[j];
            targets[j].dq = out.dq_des[j];
            targets[j].kp = out.kp[j];
            targets[j].kd = out.kd[j];
            targets[j].tau = out.tau_ff[j];
        }
        bool sent = false;
        const char* skill_name = idle ? "Passive" : cur.c_str();
        if (idle) {
            // 预置（吊装）：按住 A 慢速把腿送到趴姿，低增益保持；到位后等下一次按 A
            as2w_interface::JointTargets pre_targets{};
            bool reached = false;
            const bool preposing = preposition && preposition->step(a_held, pre_targets, reached);
            if (reached) {
                float err = 0.0f;
                for (int i = 0; i < as2w_interface::kLegJointCount; ++i) {
                    const auto k = static_cast<std::size_t>(i);
                    err = std::max(err, std::fabs(ctx.sensors.q[k] - preposition_goal[k]));
                }
                say(log, "PREPOSITION: reached the prone pose (measured max deviation %.3f rad). "
                         "Release A, then press A to stand up",
                    err);
            }
            if (preposing) {
                robot.setStopping(false);
                const auto sv = safety.validateAction(pre_targets, ctx.sensors);
                sent = verdict.send && sv.send;
                if (sent) robot.setTargets(pre_targets);
                targets = pre_targets;
                skill_name = "PrePosition";
            } else {
                // 等待态：被动阻尼帧；趴下完成后 1 s 停发（一场一次）
                robot.setPassive();
                robot.setStopping(true);
                if (session_started && prone_complete) {
                    if (!prone_timer) {
                        prone_timer = true;
                        prone_since = now;
                    } else if (now - prone_since >= std::chrono::seconds(1)) {
                        say(log, "MOTION SESSION: prone hold complete, stop");
                        robot.shutdown();
                        return 0;
                    }
                }
            }
        } else {
            session_started = true;
            prone_timer = false;
            robot.setStopping(cur == "squat");
            const auto sv = safety.validateAction(targets, ctx.sensors);
            sent = verdict.send && sv.send;
            if (sent) robot.setTargets(targets);
        }
        log.policy(skill_name, phaseName(manager.phase()), sent, ctx.sticks, targets);

        // ---- 会话生命周期 ----
        if (ready && ready_at == Clock::time_point{}) ready_at = now;
        // 预置到位后的保持不算"没按 A"：操作员要在到位后松开 A、核对、再按 A 起身，这段时间不受 120 s 限制；
        // 保持本身有 600 s 上限，到点以同样速度回到起始姿态
        const bool preposition_holding = preposition && preposition->holding();
        if (preposition_holding && preposition_hold_since == Clock::time_point{}) preposition_hold_since = now;
        if (preposition_holding && now - preposition_hold_since >= std::chrono::seconds(600)) {
            say(log, "PREPOSITION: held for 600 s without stand-up; moving back to the start pose");
            preposition->abort();
        }
        if (!session_started && !preposition_holding && ready_at != Clock::time_point{} &&
            now - ready_at >= std::chrono::seconds(120)) {
            if (preposition && preposition->active()) {
                preposition->abort();  // 预置还没结束：先以同样速度回到起始姿态，再停
            } else {
                say(log, "MOTION SESSION: A not pressed in 120s, stop");
                robot.shutdown();
                return 0;
            }
        }
        if (robot.error() != InterfaceError::None) {
            say(log, "MOTION SESSION: writer ended (error=%d), stop", static_cast<int>(robot.error()));
            dumpSafetyLog(safety, log);
            return 0;
        }
    }
    robot.shutdown();
    dumpSafetyLog(safety, log);
    return 0;
}

}  // namespace as2w

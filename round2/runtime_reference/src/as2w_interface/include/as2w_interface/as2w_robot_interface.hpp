// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// As2wRobotInterface：AS2-W 本体执行接口（阶段 0a）。
//
// 架构决策（融合方案 A1/A2/A7，对应 A 工程 as2w_publish.cpp 骨架）：
//  - 传输可注入（FrameTransport）：DDS 实现延后（CycloneDDS 集成见问题清单 #3），
//    测试用环回桩驱动全部逻辑；
//  - 500Hz 写线程内置（A1）：setTargets/applyAction 只写目标缓冲，组帧、
//    mode_machine 回填、CRC 在 2ms 写循环内逐帧完成——与 A 工程
//    "50Hz FSM 产出 / 500Hz 写线程重发"（:3348-3361）同构；
//  - WakeSequence 内置（A 工程 :960-995）：零力矩 FOC 请求 → mode=1 反馈
//    确认（200ms 确认/2s 超时）→ kd 爬坡 1s → Ready；
//  - 紧急通道（A2）：emergencyPassive() 原子置位，写线程无条件优先执行
//    （主循环卡死时看门狗线程仍可下达软阻尼）；SOFT_DAMP 帧 = buildPassive
//    （q 跟踪实测位置）；
//  - STOP = 停止发布（A7 定案）：不发 mode=0x00 帧（A 工程无此先例）；
//    EmergencyDamping 保持 3s 阻尼帧后自动停发（A 工程 :4928-4933 语义）；
//  - 失效看门狗：LowState 过期 >20ms 或 CRC 失效或 FOC 丢失 → 停发 + 置错
//    （A 工程写线程 STARTUP FAULT 语义）。故障后写线程退出，需重新 start()
//    （与 A 工程进程退出同构，简化处理）。

#pragma once

#include <array>
#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "as2w_interface/frame_codec.hpp"
#include "as2w_interface/hg_types.hpp"
#include "as2w_interface/mapping.hpp"
#include "as2w_interface/snapshot.hpp"

namespace as2w_interface {

// 抽象传输层：DDS 订阅/发布（具体实现延后，见问题清单 #3）
class FrameTransport {
public:
    using LowStateHandler = std::function<void(const LowState&)>;
    using MainBoardHandler = std::function<void(const MainBoardState&)>;
    virtual ~FrameTransport() = default;
    virtual void subscribeLowState(LowStateHandler handler) = 0;
    virtual void publishLowCmd(const LowCmd& cmd) = 0;
    // 订阅板卡状态 rt/lf/mainboardstate（电池、母线电流、板卡状态字）。回调在 DDS 线程执行。
    // 缺省不支持（桩传输；不关心的实现无需覆盖）
    virtual void subscribeMainBoard(MainBoardHandler handler) { (void)handler; }
};

// DDS 传输工厂（注册模式——cyclonedds_transport.cpp 在 AS2W_DDS=ON 时
// 经静态初始化注册真实现；OFF 时指针为 null 返回 nullptr）。
// 下游包通过此工厂获取 DDS 传输实例，无需 include CycloneDDS 头。
using DdsTransportFactoryFn = std::unique_ptr<FrameTransport>(*)(
    const std::string& nic, const std::string& lowstate_topic,
    const std::string& lowcmd_topic);
extern DdsTransportFactoryFn g_dds_transport_factory;

inline std::unique_ptr<FrameTransport> createDdsTransport(
    const std::string& nic, const std::string& lowstate_topic,
    const std::string& lowcmd_topic) {
    if (g_dds_transport_factory != nullptr) {
        return g_dds_transport_factory(nic, lowstate_topic, lowcmd_topic);
    }
    return nullptr;  // DDS 支持未编译
}

class As2wRobotInterface {
public:
    // 常量默认值全部取自 A 工程实测（as2w_publish.cpp:158-163 与 CLI 默认）
    struct Config {
        float passive_kd = 3.0f;
        std::chrono::milliseconds max_state_age{20};        // MaxStateAge
        std::chrono::milliseconds wake_neutral_min{500};    // StartupNeutralMinimum
        std::chrono::milliseconds wake_mode_ack{200};       // StartupModeAck
        std::chrono::milliseconds wake_mode_timeout{2000};  // StartupModeTimeout
        std::chrono::milliseconds wake_ramp{1000};          // StartupDampingRamp
        std::chrono::milliseconds send_period{2};           // 500Hz（A1，勿改 50Hz）
        std::chrono::milliseconds emergency_hold{3000};     // 紧急阻尼保持后停发
        // 停止类状态（趴下等待 / 趴下脚本 / 急停）下的 LowState 断流容忍（A 工程
        // kStaleStopToleranceTicks = 50 拍 ≈ 100 ms）；运动状态仍用 max_state_age
        std::chrono::milliseconds stopping_state_age{100};
    };

    enum class WakePhase { Neutral, Ramp, Ready, Fault };
    enum class InterfaceError { None, StaleLowState, WakeFault, NotStarted };

    As2wRobotInterface(Mapping mapping, std::unique_ptr<FrameTransport> transport,
                       Config config);
    // 便捷构造（默认配置常量 = A 工程实测档）
    As2wRobotInterface(Mapping mapping, std::unique_ptr<FrameTransport> transport);
    ~As2wRobotInterface();

    As2wRobotInterface(const As2wRobotInterface&) = delete;
    As2wRobotInterface& operator=(const As2wRobotInterface&) = delete;

    // 阻塞等待首帧 LowState 并校验整帧（CRC/有限值），超时返回 false 并给出原因
    //（Prompt 1 handshake 语义）
    bool handshake(std::chrono::milliseconds timeout, std::string* reason = nullptr);

    // 启动 500Hz 写线程（内部先跑 WakeSequence；重复调用无效果）
    void start();
    // 停写线程（退出前发 Passive 帧，与析构同路径）
    void shutdown();

    // ---- 常规目标路径（主循环 50Hz 调用；A1：仅写缓冲） ----
    void setTargets(const JointTargets& targets);
    // 空闲 / 趴下等待：写线程改发被动阻尼帧（kp 0、kd = passive_kd、q 跟实测）。
    // setTargets 会自动解除。没有技能在跑的时候必须用它，而不是发零增益目标。
    void setPassive();
    // 标记当前是否处于停止类状态（Passive / 趴下 / 急停）：断流容忍从 20 ms 放宽到 100 ms
    void setStopping(bool stopping);
    // 五元组便捷接口（对齐 roboparty RobotInterface::apply_action 语义）
    void applyAction(const std::array<float, kJointCount>& p,
                     const std::array<float, kJointCount>& v,
                     const std::array<float, kJointCount>& kp,
                     const std::array<float, kJointCount>& kd);

    // ---- 紧急路径（A2：任何线程可调，写线程无条件优先） ----
    // SOFT_DAMP：切 Passive 阻尼帧，保持 emergency_hold 后自动停发
    void emergencyPassive(float kd);
    // STOP（A7 定案）：停止发布（不发 mode=0x00 帧）
    void emergencyStop();

    // ---- 状态查询 ----
    LowStateSnapshot::Sample snapshot() const { return snapshot_.load(); }
    WakePhase wakePhase() const { return wake_phase_.load(); }
    bool ready() const {
        return wake_phase_.load() == WakePhase::Ready && !writer_fault_.load();
    }
    InterfaceError error() const { return error_.load(); }
    // read_joints 等价：快照解码（含 age）
    struct SensorReading {
        JointSensors joints;
        ImuState imu;
        float age_seconds = -1.0f;  // 未收到帧时为负
    };
    SensorReading readSensors();

private:
    void writerLoop();
    bool allFoc(const LowState& frame) const;
    void publishFrame(const LowCmd& cmd);
    void setFault(InterfaceError err);

    Mapping mapping_;
    std::unique_ptr<FrameTransport> transport_;
    Config config_;

    LowStateSnapshot snapshot_;

    // 目标缓冲（A1：主循环写、写线程读；临界区仅 16×5 float 拷贝）
    std::mutex targets_mutex_;
    JointTargets targets_{};

    // 紧急通道（A2：原子置位优先于目标缓冲）
    std::atomic<bool> emergency_passive_{false};
    std::atomic<float> emergency_kd_{0.0f};
    std::atomic<bool> emergency_stop_{false};

    // 空闲发被动帧（setPassive 置位，setTargets 清除）；停止类状态标记（断流容忍分档）
    std::atomic<bool> passive_mode_{false};
    std::atomic<bool> stopping_{false};

    std::thread writer_;
    std::atomic<bool> running_{false};
    std::atomic<bool> writer_fault_{false};
    std::atomic<InterfaceError> error_{InterfaceError::None};
    std::atomic<WakePhase> wake_phase_{WakePhase::Neutral};
};

}  // namespace as2w_interface

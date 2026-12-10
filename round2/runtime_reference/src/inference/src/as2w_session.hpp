// SPDX-License-Identifier: GPL-3.0
// Copyright (C) 2025-2026 starr6688
//
// As2wSession：AS2-W 实机运行会话的装配、喂狗与生命周期（ROS-free）。
// HIL 无头壳 deploy/hil/as2w_headless.cpp 与 OHOS 壳 deploy/ohos/src/as2w_control.cpp（--run）
// 共用这一份主循环：HIL 测试台通过无头壳跑过的场景，就是 OHOS 壳 --run 的行为。
//
// 分层（边界不动）：
//   机器人接口  As2wRobotInterface：唤醒、500 Hz 写线程、空闲发被动阻尼帧、断流联锁、紧急通道
//   输入适配    hg_remote.hpp：解码原厂遥控字段；GamepadInput：F710（可选）
//   切换逻辑    ActionSkillManager：按键语义、准入门、自动链、计时上限、杆量 → 指令
//   观测 / 推理  As2wPolicyBackend（ObsBuilder + PolicyRunner）：只被状态机驱动
//   安全        SafetyMonitor：NaN、限幅带、断流、翻倒、姿态守卫；经钩子直达执行层
//   本模块      只做装配、喂狗与会话生命周期（对齐 1127：趴下后 1 s 停发、120 s 未按 A 退出、
//               急停终态后停发）
//
// 输入合并（原厂遥控与 F710 走同一条按键通路，键义随状态变化，与 1127 相同）：
//   按键   两路按键位取并集，按下边沿送 ActionSkillManager::pressKey；
//          F710 的动作另受级别锁约束（SessionOptions::pad_level，阈值与 PadCommandMapper 同一份），
//          原厂遥控不受级别锁约束；X 在两路上都是急停
//   摇杆   F710 已连接且达到速度级别时取 F710，否则取原厂遥控（轴的符号约定两路一致）
//   联锁   remote_valid = 原厂遥控 200 ms 内有有效帧，或 F710 已连接（滑行态的遥控失联保护看它）
//
// 其余与 A 工程对齐的会话级规则（实现在本模块）：
//   遥控失联（滑行）  受控刹车：指令清零、策略照常，轮稳后回站（状态机 brake 规则）
//   会话链上限        setChainCap：从四足站定按 B 起算，兜底落地 / 下法 / 趴下
//   电机 / 板卡告警位 ProtectionMonitor：每次变化记日志，连续越界走 X 键同一条软阻尼通路
//   运行数据落盘      RunLog（--log-dir）：lowcmd / lowstate / policy 三个 CSV 与 events.log

#pragma once

#include <string>

#include "as2w_protection.hpp"
#include "core/skill_yaml_loader.hpp"

namespace as2w {

struct SessionOptions {
    std::string nic = "lo";             // NIC 名或 IPv4 地址（多地址网卡必须给地址）
    std::string skills_dir = "skills";  // 技能 yaml 目录
    std::string models_dir;             // 模型目录；空 = $AS2W_MODEL_DIR，再空 = 仓库默认路径
    SkillLoadOptions load;              // 现场可调的计时上限与切换门限（< 0 = 用 yaml 值）
    int pad_level = 0;                  // F710 动作级别锁；0 = 不接手柄，只用原厂遥控
    std::string pad_device;             // F710 的 evdev 节点；空 = 按设备名自动查找
    // 会话链上限（A 工程 kChainAbsoluteCapSeconds）：从四足站定按 B 起算，到点后由各技能兜底
    // （滑行落地、起身下法、站定趴下）；0 = 关闭
    float chain_cap_seconds = 900.0f;
    // 运行数据落盘的上级目录（见 as2w_run_log.hpp）；空 = 不落盘
    std::string log_dir;
    // lowstate.csv 每 N 帧 LowState 记一行：10 → 100 Hz（缺省）；1 = 全速率约 1 kHz、约 0.5 MB/s，
    // 只在定位振荡这类问题的时候用（--lowstate-stride）
    int log_state_stride = 10;
    // 预置（吊装状态）：> 0 开启。腿不在趴姿时按 A 会被起身准入门拦下；开启后第一次按住 A 是
    // "以低增益把腿慢速（该速率，rad/s）送到磁带首帧"，到位后松开再按 A 才真正起身。
    // 0 = 关闭（地面上的常规流程）
    float preposition_rate = 0.0f;
    float preposition_kp = 20.0f, preposition_kd = 2.0f;  // 预置期间的腿增益
    // 电机 / 板卡告警位监视（见 as2w_protection.hpp）
    ProtectionConfig protection;
};

// 请求结束当前会话（信号处理里调用）：主循环一拍内退出，并走停发流程
void requestSessionStop();

// 两个运行壳（HIL 无头壳 / OHOS 壳 --run）共用的选项解析。key 为不带 "--" 的选项名
// （nic、skills、models、stand-hold-seconds、flatstep-cap-seconds、glide-exit-wheel-dq、
// flatstep-exit-wheel-dq、flatstep-vx、flatstep-vy、flatstep-wz、chain-cap-seconds、log-dir、
// lowstate-stride、pad-level、pad-device、preposition-rate、preposition-kp、preposition-kd），
// value 为它的参数。key 不是会话选项返回 false；值非法抛 std::invalid_argument
bool applySessionOption(SessionOptions& options, const std::string& key, const std::string& value);

// 装配全栈并运行一场会话，阻塞到结束。返回进程退出码，0 = 正常结束
int runSession(const SessionOptions& options);

}  // namespace as2w

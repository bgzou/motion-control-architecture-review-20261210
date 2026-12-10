# 真机资料（从 Z:\primebot-t1 搬运）

来源：`Z:\primebot-t1\robot_rk\software\`（真机 RK 板文件系统 dump）
搬运时间：2026-11-10
原则：**只复制，不改动 Z 盘**；体积大的模型放 `..\运控模型库\真机\`，这里只放配置与接口定义。

## 目录

| 目录 | 内容 | 与报告的关系 |
|---|---|---|
| `task_engine/cfg/` | 任务引擎配置：`rule/t1/*.yaml`（**23 条任务规则**）、`motions/`、`orchestrator/`、`event/`、`hds/` | 报告第 5 章"闸门①业务准入"的一手依据 |
| `task_engine/t1_motion/` | 示教动作 CSV（切菜、打电话、打羽毛球、打鼓、投降、拳击、指挥、摇铃…） | 动作资源，配合 `res/` |
| `sm/cfg/` | 系统模式机配置：`qy3576_t1_v2d0.yaml`、`qy3576_t1_v2d1_2X.yaml`（功能组 FG、模式迁移、资源动作） | 报告 §9.5 / §10.1（L6 系统层） |
| `process_manager/cfg/` | 进程表：`t1_v2d0_soc0_config.yaml`、`t1_v2d0_soc1_config.yaml`（stage 分组、重启策略、cgroup） | 报告 §1.2 / §1.3 |
| `device_manager/cfg/` | 设备层：`t1_v2d0_config.yaml`（14 关节 CAN 映射、零偏/方向/限位/MIT 范围） | 报告 §10.1（L0 电机层） |
| `entry/` | 启动入口：`env.sh`、`system_entry.sh`、`start_process_manager.sh`、roudi 配置、`cfg/` | 报告 §1.2 |
| `interface/` | `aimdk_msgs` 接口定义全集（2042 个文件：`.msg`/`.srv`/`.idl`） | 报告第 2 章术语、第 8 章速度字段 |

## 与 `运控模型库/真机/` 的分工

| 想找什么 | 去哪 |
|---|---|
| 运控配置（action_setting / action_ruler / security_guard / rl / classic / res） | `..\运控模型库\真机\qd1_t2d0\配置\` |
| 运控权重（183 份 onnx，本机） | `..\运控模型库\真机\qd1_t2d0\模型\` |
| 其他 5 个机型的权重 | `..\运控模型库\真机\其他机型\<机型>\模型\` |
| 任务规则 / 系统模式 / 进程表 / 设备映射 / 接口定义 | **本目录** |

## 几个"看名字找不到、但很重要"的文件

| 文件 | 为什么重要 |
|---|---|
| `task_engine/cfg/rule/t1/*.yaml` | 23 条业务规则的 priority、电量门槛、姿态/牵手/告警前置条件 |
| `sm/cfg/qy3576_t1_v2d1_2X.yaml` | 功能组 FG 定义：`Motion` 组只有 `mc`，`EStop` 组去掉 `mc`/`task_engine` |
| `process_manager/cfg/t1_v2d0_soc0_config.yaml` | `mc` 在 stage1、`task_engine` 在 stage2 的编排，及各应用重启上限 |
| `device_manager/cfg/t1_v2d0_config.yaml` | 14 关节到 CAN0/CAN1 的映射与每关节限位 |
| `entry/cfg/*.sh` | `ROBOT_SKU:ROBOT_NAME:ROBOT_SOC_INDEX` 的机型选择键 |

## 注意

- 这些是**真机部署态**文件，不是源码；二进制在 `Z:\primebot-t1\robot_rk\software\<app>\bin\`（未复制，约 1.5 GB）
- `interface/` 有 2042 个文件，主要是消息定义，可直接 grep
- 改配置请改本目录副本，不要动 Z 盘原件

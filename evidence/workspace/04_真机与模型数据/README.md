# 04 真机与模型数据

> **只读证据区**。这些是从真机 RK 板 `Z:\primebot-t1\robot_rk\software\` 复制的部署态文件，用于取证与对标，不是 Collie 的可运行配置。

## 1. 真机资料（约 53 MB）

| 子目录 | 内容 | 关键文件 |
|---|---|---|
| `interface/aimdk_msgs/` | `aimdk_msgs` 接口全集（2,042 个文件，`.msg/.srv/.idl`） | `share/aimdk_msgs/srv/SetMcAction.srv`、`motion/McLocomotionVelocity.msg`、`msg/JointCommandArray.msg` |
| `task_engine/cfg/` | 任务引擎配置：23 条任务规则、动作编排、事件、HDS | `rule/t1/*.yaml`、`orchestrator/openbox_t1*.yaml`、`motions/t1/*.yaml` |
| `task_engine/t1_motion/` | 示教动作 CSV（切菜、打电话、打羽毛球、打鼓、拳击、跳舞…） | `*.csv` |
| `sm/cfg/` | 系统模式机：功能组 FG、模式迁移、资源动作 | `qy3576_t1_v2d1_2X.yaml` |
| `process_manager/cfg/` | 进程表：stage 分组、重启策略、cgroup | `t1_v2d0_soc0_config.yaml`、`t1_v2d0_soc1_config.yaml` |
| `device_manager/cfg/` | 设备层：14 关节 CAN 映射、零偏/方向/限位/MIT 范围 | `t1_v2d0_config.yaml` |
| `entry/` | 启动入口、环境变量、roudi 配置 | `env.sh`、`system_entry.sh` |

完整说明见 [真机资料/README.md](真机资料/README.md)。

## 2. 运控模型库（约 926 MB）

**一句话**：58 个动作、62 个执行组、42 个 RL 策略条目（引用 34 份不同权重）、15 个经典控制条目；换乘图 52 节点 / 197 条边。

| 子目录 | 内容 |
|---|---|
| `清单/` | `动作-执行组-runner.csv/.md`、`RL-runner-权重.csv`、`动作库-motion_list`、`模型网络统计`、`规则图-统计` |
| `真机/qd1_t2d0/配置/` | `action_setting.yaml`、`action_ruler.yaml`、`security_guard`、`rl/*.yaml`、`classic/`、`urdf/`、`res/` |
| `真机/qd1_t2d0/模型/` | 183 份 ONNX（209.7 MB） |
| `真机/其他机型/` | 另 5 个机型的配置 + 457 份 ONNX |
| `采集脚本/` | 现场导出模型清单的脚本 |

完整说明见 [运控模型库/README.md](运控模型库/README.md)。

## 3. 使用边界

- **不要修改**本目录内容；需要实验副本时，在项目外另建目录。
- ONNX 与配置只对 T1 机型有效，**不能直接用于 Collie**；可复用其组织方式、字段关系与工程约束。
- 模型库 926 MB，**不进入 GitHub**；对外交付时只给 `清单/`、代表性配置与 SHA256。
- `真机资料/interface/` 是 MC 对外语义的直接证据，但**不等于** `libmc_common_runner.so` 的 C++ ABI。
- 真机二进制（约 1.5 GB）未复制，仍在 Z 盘；本文档中的符号结论来自对 `.so` 的只读检查，不是运行验证。

## 4. 与设计文档的对应

| 设计问题 | 先看这里 |
|---|---|
| Action → 执行组 → runner → 周期 | `运控模型库/清单/动作-执行组-runner.md`、`真机/qd1_t2d0/配置/action_setting.yaml` |
| 允许的切换边 | `真机/qd1_t2d0/配置/action_ruler.yaml`、`清单/规则图-统计.md` |
| Runner 的 obs/action 配方 | `真机/qd1_t2d0/配置/rl/quad_walk.yaml`、`bi_wbc_run.yaml`、`quad_to_bi_run.yaml` |
| 对外服务/消息字段 | `真机资料/interface/aimdk_msgs/share/aimdk_msgs/` |
| 速度源优先级与超时 | `真机/qd1_t2d0/配置/mc_T1.yaml` |
| 关节名/限位/方向 | `真机资料/device_manager/cfg/t1_v2d0_config.yaml`、`运控模型库/.../urdf/` |

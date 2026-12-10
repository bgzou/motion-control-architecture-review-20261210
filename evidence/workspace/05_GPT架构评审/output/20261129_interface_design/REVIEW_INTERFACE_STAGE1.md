# 审阅意见：Collie MC ↔ 大脑 / 小脑导航 / 跟随 · Stage 1

**对象**：`00_INTERFACE_SCOPE_AND_MATRIX.md`（24,710 bytes，2026-11-28）  
**参考**：`跟随&导航系统接口文档_v1.0.md`（23,649 bytes）、V1.3、产品架构第 3/5/12 章  
**结论**：**Stage 1 可用，评分 88/100；Stage 2 前必须补三件事：真读 N 原文、加“内部算法 API 附录”、补 IF-TS-14 物理绑定表。**

---

## 1. 做得好的地方

1. **边界正确**：大脑只经 `task/request`；follow/nav 是技能执行器；MC 只执行；RC 不是 Task；E_STOP 只在 state_machine。
2. **两个指令面分得清**：动作型 `set_action/get_action`；连续型 `set_input_source + locomotion/velocity`；没有第三业务面。
3. **状态 owner 清楚**：TaskState / FollowState / NaviState / McCommonState / SystemState / SafetyStatus 各有唯一 owner。
4. **矩阵 22 行**，覆盖 task、executor、follow、nav、action、input source、velocity、common state、safety、system。
5. **四条时序**：Follow / Nav / Action / 抢占取消急停，因果链基本对。
6. **冲突表**：明确拒绝 `execute_speed_cmd` 直接底盘、10s 看门狗、Twist 直接当外部合同，方向正确。
7. **8 个 OP** 把未决项亮出来了，没有假装都定了。

---

## 2. 必须改的三件事

### 2.1 N 原文没有真正读

Stage 1 §1 自己写：

> `N`：**未取得全文和哈希**；仅依据本次明确给出的 ReID/GridMap/Twist/... 信息登记冲突；类型、签名、单位待原文复核。

这会导致：

- `Twist` 的具体字段、`execute_speed_cmd` 的“不仲裁来源”、10s 看门狗、`mecanum` 都没有逐行核对；
- Stage 2 写字段时容易凭空补；
- 你说“现在不是零字节了”，但 GPT 没读，等于没协同。

**Stage 2 前必须做的事：**

- 把 `跟随&导航系统接口文档_v1.0.md` 原文作为附件/粘贴给 GPT；
- 在输入记录里更新为“已读 23,649 bytes，501 行，含 ReID/GridMap/Twist/plan/follow/execute”；
- 逐项核对：`Twist` 字段、`execute_speed_cmd` 语义、`watchdog_timeout: 10`、`kinematics: mecanum`、`follow_local_path` 输入输出。

### 2.2 缺少“内部算法 API 附录”

你要的是“**把流程内部 API 作为附录**”。Stage 1 只有 §8.1 冲突表，没有附录。

建议 Stage 2 增加：

```text
附录 A：小脑跟随/导航内部算法 API（非外部合同）
A.1 定位与边界
A.2 数据类型：ReID / ReIDLibrary / ColorImage / DepthImage / TargetMask / MapPoint / RobotPose / PointCloud / GridMap / Twist
A.3 算法接口：lock_target_feature / match_target_feature / update_feature_library / locate_target / plan_global_path / build_occmap / plan_local_path / follow_local_path
A.4 执行适配：follow_local_path → Twist → VelocityPublisherAdapter → locomotion/velocity；不使用 execute_speed_cmd 作为 MC 外部入口
A.5 映射与冲突：Twist→LocomotionVelocity、10s 算法看门狗≠MC 租期、mecanum 参数化、缺 source/seq/stamp/frame/TTL
A.6 非目标：不定义 MC 内部 Runner/HAL/安全
```

这个附录是“内部算法包”的文档，不是外部接口矩阵的一部分。外部矩阵只保留 `set_input_source + velocity`。

### 2.3 IF-TS-14 与物理服务的绑定表缺失

Stage 1 用 `I04/I05` 表示 `task/executor/ctl` 的 follow/nav 逻辑端点，但真实产品还有：

- `follow/task_ctrl`
- `follow/set_follow_task_biped`
- `navi/set_task`
- `navi/load_map`
- `task/executor/ctl`（IF-TS-14 逻辑契约）

Stage 1 在冲突表/OP-01 里承认“双生命周期入口风险”，但没有给绑定表。Stage 2 必须补：

| 逻辑接口 | 物理服务/端点 | 方向 | 语义 | 是否保留/兼容 | 失败 |
|---|---|---|---|---|---|

并回答：IF-TS-14 是唯一逻辑契约，还是 `follow/task_ctrl`/`navi/set_task` 作为物理实现保留？两者不能都当主入口。

---

## 3. 其他需要修的点

1. **`kinematics: mecanum` 未进冲突表**。Collie 是轮足机器人，接口不应写死 mecanum；应由 `RobotDescription`/底盘配置决定。
2. **`Twist` 映射不完整**。建议明确：
   - `linear_x → forward_velocity`
   - `linear_y → lateral_velocity`
   - `angular_z → angular_velocity`
   - `linear_z/angular_x/angular_y` 不作为外部字段
   - 外部补 `source/seq/stamp/frame/TTL/level`
3. **`I14 mc/common/state` 的消费者写得偏宽**。产品表里主要是 task_engine/HMI/platform Safety；follow/nav 是否订阅要核实，不要默认。
4. **`I04/I05` 同编号 IF-TS-14 两个逻辑端点**。不是错，但要在矩阵脚注说明“逻辑绑定，不等于两个物理同名服务”。
5. **`TaskState ≥10 Hz` 是目标**，Stage 1 已标目标；Stage 2 要标证据/待签，不要说成实测。
6. **`GitHub 403` 的说明**是过程信息，可放脚注，不要占正文结论。
7. **`I22 get_current_input_source` 待定**：保留兼容名可以，但要写“查询不构成持权/授权”。
8. **`ControlLease` 1000ms vs 500/150ms**：Stage 1 已放 OP-03，方向对；Stage 2 前必须定，否则字段/超时表无法闭合。

---

## 4. 评分

| 维度 | 满分 | 得分 | 说明 |
|---|---:|---:|---|
| 角色边界 | 15 | 14 | 大脑/平台/小脑/MC 分清 |
| 两个指令面 | 15 | 15 | 动作 vs 连续速度清楚 |
| 接口矩阵 | 15 | 13 | 22 行，IF-TS-14 物理绑定缺 |
| 状态所有权 | 15 | 14 | 六个状态 owner 清楚 |
| 时序 | 10 | 9 | 四条链完整，异常分支可再展开 |
| 冲突处理 | 10 | 8 | execute/10s/Twist 对，mecanum 缺 |
| 未决项 | 10 | 8 | 8 个 OP 有，N 未读是硬伤 |
| 可进入 Stage 2 | 10 | 7 | 补 N/附录/绑定表后可进 |
| **合计** | **100** | **88** | 可修，不必重写 |

---

## 5. 下一步

**Stage 2 前只做这三件：**

1. 真读 N 原文，更新输入记录；
2. 加“附录 A：内部算法 API”；
3. 加 IF-TS-14 ↔ 物理服务绑定表。

然后 Stage 2 写：

- `01_MESSAGE_CATALOG.md`
- `02_STATE_MACHINES.md`
- `APPENDIX_A_INTERNAL_API.md`

Stage 2 不要写 MC 内部 Runner/HAL 实现；只写外部合同 + 内部算法附录。

**不能上机**：P0、50Hz WCET、HAL watchdog、双足/Q2B 资产仍未闭环；本审阅只评接口文档，不是功能安全或 HIL。

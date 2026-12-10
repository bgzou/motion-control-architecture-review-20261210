# Action Switch 配置（All Edges）

> 版本：`0.4.0-camera-move`　日期：2026-12-10
> 配套：`Action_Design.xlsx`、`build.py --emit-switch-config`、`action_switch/`
> 性质：**设计评审用的运行时投影**，不是机器人可加载配置；全部对象 `under_review`、`runtime_enabled=false`。

## 1. 本轮做了什么

按评审结论把 **全部显式边（当前 93 条）+ 1 条 REC-05 硬件合同**编译，验证“Excel 唯一源 → build.py 生成 → action_switch/ 投影”的链路；2026-12-10 新增 D6-06 WBC 运镜 Action 后为 93 + 1：

- 在 `Action_Design.xlsx` 末尾新增 4 个 Sheet：`Signals`、`Guards`、`ProfileParams`、`Scopes`；不改现有 Sheet 名/表头，不动 Actions/Routes 现有列。
- 新增 `switch_config.py`：标准库生成器，由 `build.py --emit-switch-config` 调用；默认 `build.py` 行为不变。
- 生成 `action_switch/`：37 ActionSpec、94 Transition（93 显式 + 1 硬件合同）、7 Profile、217 GuardSet、5 RecoveryRule、100 audit expansion（审计仍在设计合同侧）、11 Scope、37 OwnershipSpec。
- 生成 `Action_Switch_Review.html`：离线逐条评审页；左侧边/Action/Guard，右侧显示准入三段、Profile 参数、超时、失败/拒绝、原文、Guard AST；可标记已看/有问题、写备注、导出 JSON/CSV。
- 所有 Action/Transition/Profile/RecoveryRule 均为 `under_review` / `runtime_enabled=false`；0 条可运行。

## 2. 全量边（当前 93 显式 + 1 硬件合同）

完整列表在 `action_switch/transitions.yaml` 和 `Action_Switch_Review.html` 的“边”页。下面保留 18 条关键样板，便于先看语义；新增动作的边在表末：

| Edge | From → To | kind | Profile |
|---|---|---|---|
| E001 | QUAD_STAND → QUAD_ROLLING | normal | RAMP_CMD |
| E003 | QUAD_ROLLING → Q_MOVING_TO_STAND_PD | normal | SEQUENCE |
| E005 | Q_MOVING_TO_STAND_PD → QUAD_STAND | normal | DIRECT |
| E036 | QUAD_STAND → Q2B_TRANSITION | normal | GATED |
| E037 | Q2B_TRANSITION → BIPED_RL_BALANCE_BASE | normal | GATED |
| E041 | Q2B_TRANSITION → Q2B_ABORT_TO_QUAD_STAND | exception | RECOVERY |
| E042 | Q2B_TRANSITION → Q2B_COMPLETE_TO_BIPED_BALANCE | exception | RECOVERY |
| E056 | BIPED_RL_BALANCE_BASE → BIPED_BALANCE_CSV_OVERLAY | normal | OVERLAY |
| E060 | BIPED_BALANCE_CSV_OVERLAY → BIPED_UPPER_BODY_COMPLIANT_HOLD | exception | RECOVERY |
| E059 | BIPED_BALANCE_CSV_OVERLAY → UPPER_BODY_RETURN_HOME_PD | interrupt | OVERLAY |
| E052 | BIPED_HAND_GUIDED → BIPED_RL_BALANCE_BASE | normal | OVERLAY |
| E099 | DAMPING_SAFE → QUAD_STAND | reset | GATED |
| E103 | BIPED_RL_BALANCE_BASE → BIPED_CAMERA_MOVE | normal | OVERLAY |
| E104 | BIPED_CAMERA_MOVE → BIPED_RL_BALANCE_BASE | normal | OVERLAY |
| E105 | BIPED_CAMERA_MOVE → UPPER_BODY_RETURN_HOME_PD | normal | OVERLAY |
| E106 | BIPED_CAMERA_MOVE → UPPER_BODY_RETURN_HOME_PD | interrupt | OVERLAY |
| E107 | BIPED_CAMERA_MOVE → BIPED_UPPER_BODY_COMPLIANT_HOLD | exception | RECOVERY |
| HW_ANY_ACTIVE_TO_PASSIVE | ANY_ACTIVE_ACTION → PASSIVE_OUTPUT | exception | HARDWARE |

`HW_ANY_ACTIVE_TO_PASSIVE` 是 REC-05 的硬件旁路合同，用 `from_is_selector: true` + `source_selector: REC-05` 表达，不把 `ANY_ACTIVE_ACTION` 当普通 Action。

## 3. 文件与加载顺序

```text
action_switch/
  index.yaml            版本/计数/加载顺序/运行时门禁
  signals.yaml          24 个状态快照信号（unit/frame/freshness/pending）
  contexts.yaml         form/source_mode/return_anchor/phase/... 匹配策略
  guards.yaml           217 GuardSet；9 个有非空 AST，208 个 pending
  scopes.yaml           11 个命名 scope；成员 pending
  actions.yaml          37 ActionSpec（entry/exit/stable guard 引用）
  profiles.yaml         7 Profile 参数 schema
  transitions.yaml      94 TransitionSpec（93 显式 + 1 硬件合同；timeouts 全 pending）
  recovery_rules.yaml   5 条运行时规则 + 选择策略；100 audit 仍由设计合同展开
  ownership.yaml        37 OwnershipSpec + scopes
  status_events.yaml    状态/事件/switch_ready 合同
```

加载顺序：版本检查 → signals → contexts → guards → scopes/ownership → actions → profiles → transitions → recovery_rules → 交叉校验 → release gate。

## 3.1 怎么在 HTML 里逐条评审

1. 先运行 `py -3 build.py --emit-switch-config`，生成 `Action_Switch_Review.html`。
2. 用 Chrome / Edge 直接打开（离线、无 CDN、无网络请求）。
3. 左侧选“边”，从 E001 开始逐条看：
   - **准入三段**：源退出 / 目标准入 / 边条件；点 `打开 Guard` 看它是 AST 还是 pending。
   - **Profile**：参数值；灰色/黄色 `pending` 表示未冻结。
   - **超时**：6 个阶段分别看，全部 pending 是当前预期。
   - **拒绝 / 失败**：handoff 前/后、恢复规则、reset_policy。
   - **原文 / 来源**：对照 Excel 原 guard/context/timeout。
4. 每条边底部勾“标记已看”，有疑问勾“有问题”并写备注；记录只保存在本机 `localStorage`，不写回 Excel。
5. 右上角“导出 JSON / 导出 CSV”会下载评审记录（含 config_version、每条边的 reviewed/flagged/note）；把文件发回来即可逐条修改。
6. 也可以按“Action”“Guard”逐个看；Guard 页会显示它被哪些边/Action 引用，方便反查。
7. 快捷键：`j/k` 下一条/上一条边，`/` 搜索，`Esc` 清除搜索。

评审页的计数和内容完全来自 `action_switch/`；如果数据变了但没有重新生成，页面不会自动更新。

## 3.2 和 Action_Graph.html 怎么配合

两个页面**不建议合并**，角色不同：

- `Action_Graph.html`：全局设计图/邻接图/矩阵/路径，面向“拓扑和设计意图”，数据是 193 条候选边（含 100 条规则展开）。
- `Action_Switch_Review.html`：全部显式边的运行时投影，面向“逐条准入/准出、Guard、Profile、失败”，数据是 93 条 Transition + 1 条硬件合同。

两边用同一套 Edge ID 互相跳转：

- 在 `Action_Graph.html` 的边详情里点 **结构化准入/准出** → 打开 `Action_Switch_Review.html#edge/E003`。
- 在评审页的边详情里点 **在设计图中查看** → 打开 `Action_Graph.html#edge/E003`。
- 也支持 `#action/TEACH_DRAG` 直达 Action 详情。

这样不用把两套数据模型塞进一个页面，也不会出现“设计图里改了、运行时页没跟上”的双份维护。

## 4. 现在哪些是“真的”，哪些还是占位

**已结构化的**

- 37 个 Action 的 ID/名称/类别/优先级/形态/控制方式/控制范围/调用方/终端锁存/来源，以及 `entry/exit/stable` Guard 引用。
- 94 条边（93 显式 + 1 硬件合同）的 event/kind/initiator/source_exit/target_entry/edge_guard/profile/context、拒绝/失败策略、来源。
- 7 个 Profile 的参数 schema（32 个参数定义），参数值全部 pending。
- 5 条 RecoveryRule 的 sources 6/17/6/35/36、target、优先级/具体性/互斥/决策锁。
- 37 个 OwnershipSpec；11 个 Scope（成员待本体/RobotProfile 确认）。

**还是占位/待办**

- 217 个 GuardSet 中 **208 个 `expression: null`**；只有 9 个有 AST：E005、E036、E056、E060、E099、E103、HW，以及 `G_QUAD_STAND_ENTRY`、`G_QUAD_STAND_STABLE`。
- 所有 timeout/阈值/增益/`owns_mask` 都是 `pending`；不得按 0 或默认值执行。
- 93 条显式边 + 1 条硬件合同已全部编译；100 条 audit 展开仍在设计合同侧，不进入运行时边列表。
- 没有做 JSON Schema 的完整校验（包内 schema 仅作参考）；当前用 `switch_config.py` 的语义检查。
- 没有框架 Hook、SIL/HIL/真机证据；0 条可运行。

## 5. 复位语义（按你的决定）

- **复位由上层发起，运控只执行动作。** E099 的 `initiator` 在投影中映射为 `brain`（上层/任务层），`source_exit.mode=reset_bypass`，`authorization_ref=SafetyManager`；`source_metadata.reset_policy` 记录：
  `upper_layer_request; safety_manager_authorization; mc_executes_only`。
- `DAMPING_SAFE`：`terminal=false, latched=true`（允许授权复位）。
- `PASSIVE_OUTPUT`：`terminal=true, latched=true`，无软件普通后继；硬件旁路不等待普通准入。
- G1 权限检查需要区分“请求方/授权方/执行方”；当前配置已把三者分开，框架实现时按 `reset_policy` 处理。

## 6. 关于英文 token（你问的第 8 点）

**问题**：Excel 里现在是中文枚举（正常/中断/异常/恢复/复位、待评审/…、大脑/运控内部/…），运行时配置和代码里通常用英文枚举。要不要在配置里改成英文？

**建议**：**Excel 保持中文，生成时映射成英文 token，并保留一对一映射表**。这样：

- 评审/维护仍看中文，符合现有工作簿和文档；
- 框架/日志/代码用稳定英文，避免中文字符串比较和编码问题；
- 映射表可校验，未知值 fail-closed，不会静默改名。

本轮投影已经这样做了：

| 中文源值 | 运行 token |
|---|---|
| 正常 / 中断 / 异常 / 恢复 / 复位 | normal / interrupt / exception / recovery / reset |
| 待评审 / 已评审 / 已实现 / 已验证 / 禁用 | under_review / reviewed / implemented / verified / disabled |
| 大脑 / 运控内部 / 安全管理器 / 安全管理器/硬件保护 | brain / mc_internal / safety_manager / hardware_or_safety_manager |
| 四轮足 / 双轮足 / 跨形态 | quad / biped / transition_* |

如果你不想引入英文，也可以全部用中文；但不推荐用于代码/日志/跨团队接口。当前按“中文源 + 英文投影 + 映射表”执行，后续可改。

## 7. 如何重新生成

```text
py -3 build.py                      # 默认：现有网页/JSON/YAML/测试矩阵，不变
py -3 build.py --emit-switch-config # 额外生成 action_switch/（93 显式 + 1 硬件合同）与 Action_Switch_Review.html
```

默认构建仍是 37 Action / 93 显式边 / 100 展开边 / 193 候选边；运行时投影只增加 94 条 Transition，不改变设计合同。

## 8. 下一步（M2 起）

1. 逐条为 217 个 GuardSet 补 AST（优先 §2 的样板边 + REC-01..05），其余保持 pending。
2. 补全 enum/context 覆盖（尤其 `安全管理器/硬件保护` 与 6 个特殊形态值）。
3. 把 `Scopes` 成员接到 RobotProfile/HardwareIO；补 ownership 冲突检查。
4. 引入 JSON Schema（包内 schema 裁剪/适配）+ 负向测试。
5. 与框架团队对齐 Hook/状态/epoch；SIL/HIL 后再逐边 enable。

## 9. 证据边界

本文件与 `action_switch/` 是设计评审输入，不是物理可行性、安全验证或运行时配置。所有阈值、超时、Scope、phase、Hook 仍待冻结；`Validation_Report.md` 的 0 错误只代表结构检查通过。

# Collie Action Graph Manager · V1.4 评审原型

## 1. 快速开始（无需联网）

解压后，用 Chrome / Edge 打开 `Action_Graph.html`。推荐桌面窗口全屏。HTML 内嵌全部数据与原生 SVG/JavaScript，无 CDN、服务器或机器人连接。若企业浏览器策略禁止 file://，可在本目录运行 `python -m http.server 8000`，再访问 `http://localhost:8000/Action_Graph.html`；仅用于本地查看，按企业信息安全规范使用。

如果要逐条评审全部显式边 + 1 条硬件合同的运行时投影：先执行 `py -3 build.py --emit-switch-config`，再用 Chrome/Edge 打开 `Action_Switch_Review.html`。左侧按“边 / Action / Guard”切换，支持搜索、上一条/下一条、标记已看/有问题、写备注，并可导出 JSON/CSV；记录只保存在本机浏览器，不会写回 Excel。两个网页用 Edge ID 互跳：`Action_Graph.html` 边详情里的“结构化准入/准出”会打开评审页对应边，评审页里的“在设计图中查看”会打开设计图对应边；也支持 `#edge/E003` / `#action/TEACH_DRAG` 直达。

验收顺序：

1. 全局分组图：点击“形态变换”展开组；打开完整节点图、拖动画布、缩放、导出 SVG。
2. 搜索 `Q2B_TRANSITION`，点击动作进入邻接图，勾选“异常”。检查正常结束、ABORT、COMPLETE、DAMPING_SAFE、PASSIVE_OUTPUT 的出边；点击边查看源退出、目标准入、附加条件、Profile 与失败处理。
3. 搜索 `BIPED_BALANCE_CSV_OVERLAY`，勾选“控制依赖”；确认平衡基座依赖不是普通跳转，CSV正常退出、中断、受阻分支彼此独立。
4. 搜索 `BIPED_CAMERA_MOVE`（D6-06 运镜）：确认它只从 `BIPED_RL_BALANCE_BASE` 进入（E103），完成后直接回 BASE（E104）或经 `UPPER_BODY_RETURN_HOME_PD` 回位（E105/E106），外力阻挡进 `BIPED_UPPER_BODY_COMPLIANT_HOLD`（E107）；动作详情里的“备注”记录上游下发的上肢 12 维 PD 目标 + 底盘 2 维速度指令格式（采样周期随框架统一）。
5. 路由矩阵：源为行、目标为列，点击数字查看所有平行边。空白表示未定义或被筛选，不是已批准的禁止项。
6. 任务路径：选择 S01（滑行→双足CSV，直接从平衡基座进入）、S05（CSV受阻→回位）或 S09/S10（运镜正常往返 / 运镜受阻回位），逐条检查边。拓扑候选路径查询只按显式普通边搜索，不判断接触、控制权或物理状态。
7. 有向边表、规则页、设计检查页：按边编号定位，检查公共规则的实际展开范围和待确认事项。

恢复类 Action 的完成边类型是 `恢复`，安全模式授权后的出口是 `复位`，都不是普通任务 `正常` 边；在网页中查看这些出口时，请保持“恢复/复位”筛选开启。详见 [docs/README.md](docs/README.md)。

## 2. 如何维护并重新生成

**唯一原始数据：`Action_Design.xlsx`。** 用 Excel 修改并保存工作簿，勿修改生成的 JSON/YAML/HTML/Markdown/CSV。Python 3.9+ 标准库即可执行，无需 pip 安装。Windows 双击 `build.bat`（需系统 Python），或在终端进入本目录：

```text
python build.py
```

若系统命令是 `py` 或 `python3`，可分别使用 `py build.py` 或 `python3 build.py`。构建会重新生成网页、JSON、YAML、Mermaid 及测试清单。结构检查失败则退出非零并写入 `Validation_Report.md`；旧 HTML 不会被覆盖。修复后重新生成。不要把旧 HTML 当作失败版本的最新结果。

| Sheet | 维护内容 |
|---|---|
| Actions | 原 V1.3 的 15 列完整文本 + 分组、验证状态、调用方、锁存、来源 + 关键参数（需求清单 V0.83） |
| Routes | 一行一条有向边；唯一 ID，不复用已删除 ID；允许同一源目标有不同事件/上下文 |
| Profiles | 内部切换机制、参数和约束；不是可调用 Action |
| RecoveryRules | 公共异常规则，sources 是以英文分号分隔的明确 Action ID 列表；新增动作不会自动继承 |
| Dependencies | 组合/基座依赖，独立于可调用路由 |
| Scenarios | 显式 Edge ID 序列（英文分号分隔）；仅评审样例 |
| OpenIssues | 未冻结问题 |
| V1.3原路由 | 27 条原始组合式描述，保留追溯，不参与构建 |

另有 4 个 SwitchConfig 结构 Sheet：`Signals`（24 个状态快照信号）、`Guards`（217 个 GuardSet，208 个 `expression` 为空）、`ProfileParams`（7 个 Profile 的 32 个参数定义）、`Scopes`（11 个命名 scope，成员待确认）。默认 `build.py` 不依赖它们；只有 `--emit-switch-config` 读取并生成 `action_switch/`。

新增 Action：增加 Actions 行，指定分组与状态；增加入/出边；确定控制依赖；评审公共异常规则适用性（手工增加明确源 ID）；增加验收场景；运行构建。修改已有 ID 须同步所有引用；建议保留稳定 ID。新增分组会自动参与图布局。不要在数据单元格中使用公式或合并单元格；输入纯文本。边状态取待评审、已评审、已实现、已验证、禁用。`source_exit` 和 `target_entry` 只引用 Action 的 `.exit` / `.entry` 文本；安全抢占源条件为 N/A。调度序列进入不代表源控制器立即停止：`SEQUENCE` 保留必要输出直到安全交接。

## 3. 输出给软件团队

- `action_graph.json`：结构化评审合同（完整 Action、边、规则、依赖、场景与检查报告）。
- `action_graph.yaml`：同一份数据的 YAML 1.2 兼容表示（JSON 子集），不是实际 Runner 配置。
- `action_switch/`：全部显式边 + 1 条硬件合同的运行时投影（自动生成；所有对象 `under_review` / `runtime_enabled: false`）。需执行 `py -3 build.py --emit-switch-config`；详见 [Action_Switch_Config](docs/Action_Switch_Config.md)。
- `Action_Switch_Review.html`：全量边的离线逐条评审页（边/Action/Guard、AST/pending、搜索、标记已看/有问题、JSON/CSV 导出）；由同一份 `action_switch/` 数据生成。运镜接口见 [切换设计 §8.4](docs/Collie_Action_Switching_Design.md)。
- `switch_config.py` / `switch_review_template.html`：投影生成器与评审页模板；默认 `build.py` 不调用，只有 `--emit-switch-config` 使用。
- `Action_Graph.md`：按组生成的普通边 Mermaid 图；完整图请用 HTML。
- `docs/`：人工维护的设计说明与阅读入口，包括 [图设计](docs/Collie_Action_Graph_Design.md)、[切换与恢复设计](docs/Collie_Action_Switching_Design.md)、[运行时投影](docs/Action_Switch_Config.md) 和 [索引](docs/README.md)；不是自动生成物。
- `AGENTS.md`：项目规则、Sheet 编辑合同、设计约束，以及 5.6「新增 Action / 边端到端清单」；后续修改先读这里。
- `Route_Test_Matrix.csv`：每条显式边与展开边一行，包含三类测试要求与证据占位，Excel 可打开；自动生成模板，实际验收记录另存，不要直接编辑模板后覆盖。
- `Validation_Report.md`：结构检查结果；不代表机器人安全验证。
- `viewer_template.html` / `build.py`：可扩展源代码。

建议软件团队评审后冻结谓词接口、状态快照、控制权声明、原子交接、超时、故障升级与日志合同。大脑组合调用 Action，小脑核验每段实际控制交接；安全管理器独立授权异常接管。硬件保护不可依赖普通调度完成。

## 4. 迁移决定及限制

保留 V1.3 工作簿的 36 个 Action 原文（2026-12-10 另新增 `BIPED_CAMERA_MOVE` 运镜，当前 37 个）；显式路由为对 27 条组合描述的拆分与补全候选。公共规则展开不等于新增控制策略或批准执行。为避免依赖网络，当前采用原生 SVG/JS，而非 Cytoscape.js；缩放、筛选、邻接、矩阵、详情均可交互。全节点图在异常边全部打开时仍然密集，建议通过分组或邻接视图评审。网页目前只读，Excel 是编辑入口。没有实现实机控制、在线日志回放、物理可达性或运行时安全判断。原四足示教边、四足动作库跨形态回位边及 `UPPER_BODY_RETURN_HOME_PD` 的四足出口已删除；当前保留边均待评审；阈值、超时、关节映射及支持域仍待本体/驱动/运控确认。

重要：上肢回位（`UPPER_BODY_RETURN_HOME_PD`）仅限双轮足，牵绳（`QUAD_LEASH_FOLLOW`）仅限四轮足；四足动作库只在四足状态间交接。跨形态必须经过 `Q2B_TRANSITION` / `B2Q_TRANSITION`，并保留 `form`、`return_anchor`、`base` 等上下文，不能仅凭图上的节点连接跨形态跳转。示教（`TEACH_DRAG`）仅限双轮足上肢非承载关节，四足站立/坐下/趴下不开放示教。运镜（`BIPED_CAMERA_MOVE`）仅限双轮足：运镜解算在上游，运控只跟踪“上肢 100 Hz 关节 PD 目标 + 底盘 50 Hz 速度指令”；下半身复用平衡基座，只从 BASE 进入，不进入四足动作库，也不经过四足回位；带云台载荷的标定与平衡重辨识是进入前提。V1.3 自然语言中的可能不一致仍保留，OpenIssues 记录需要冻结的项。变身回退/向前完成、阻尼、Passive、运镜等均未做真机验证；不能直接将本合同加载为软件运行配置。

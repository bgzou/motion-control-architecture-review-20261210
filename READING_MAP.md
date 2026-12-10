# 评审阅读路线与原始证据

| 顺序 | 入口 | 阅读目标 |
|---|---|---|
| 1 | [框架 HTML 原文](evidence/报告交付/Collie运控框架规划及方案设计.html) · [可读文本](review_inputs/FRAMEWORK_HTML_TEXT.md) | §1–7，含本体接入、版本、线程、App、故障、验收与演进的静态材料 |
| 2 | [项目索引](evidence/workspace/README.md) · [原始需求](evidence/workspace/02_架构设计/Collie需求清单_D0-D19.csv) · [V0.83 对照](evidence/报告交付/Collie需求清单_D0-D19_V0.83.csv) · [UC/IR 场景](evidence/workspace/01_需求与场景/需求场景.txt) · [需求审阅](review_inputs/REQUIREMENTS_REVIEW_HTML_TEXT.md) | 冻结对象、范围、产品指标与歧义 |
| 3 | [Runner 总稿](evidence/workspace/02_架构设计/02_Runner与策略/Collie运控策略Runner架构对接总稿.md) · [逐拍数据合同](evidence/workspace/02_架构设计/02_Runner与策略/运控Runner接口与数据链路设计.md) · [4+1 架构](evidence/workspace/02_架构设计/01_总体架构/运控软件架构设计说明书.md) · [ADR-25](evidence/workspace/02_架构设计/02_Runner与策略/ADR-25_策略频率50Hz.md) | 建立拟议的产品基线和对照已有阶段的不同提法 |
| 4 | [动作图当前设计与运行导出](evidence/报告交付/Collie_Action_Graph_Manager) · [工作簿表格](worksheets) · [切换安全设计 V4](review_inputs/SWITCH_SAFETY_V4_HTML_TEXT.md) · [结构化 Package](evidence/报告交付/Collie_Action_Switch_Config_Design_Package) | 切换与准入准出、Profile、原始路由、schema、测试。核对各版本的动作、边和 guard 数量、状态、数据来源 |
| 5 | [近期策略参数](evidence/workspace/05_GPT架构评审/20261208_model_onepager/input_bundle/04_FIXED_PARAMS_AND_PROGRESS.md) · [实际资产配置](evidence/workspace/05_GPT架构评审/20261208_model_onepager/input_bundle/data) · [组合运行记录](evidence/workspace/05_GPT架构评审/20261208_model_onepager/input_bundle/docs) | 策略时基、16 轴映射、shape/历史、各资产验证级别 |
| 6 | [关节限位](evidence/workspace/02_架构设计/01_总体架构/AS2W关节限位基准表.md) · [设备启动实证](evidence/AS2-W_CPRO/问题定位/映射与低层接口/报告/LowCmd启动事故复核与离线审查.md) · [HG SDK 类型](evidence/AS2-W_CPRO/部署参考/unitree_sdk2/include/unitree/idl/hg) · [参考 inference 实现](evidence/workspace/03_参考库/roboto_origin-main/modules/roboparty_deploy/src/inference) | 核对物理、固件、ID 布局、代码可复用性和绝对时间 |
| 7 | [T1 安全与变身](evidence/workspace/02_架构设计/03_安全与切换) · [T1 真机/模型证据](evidence/workspace/04_真机与模型数据) · [T1 共享库专题](evidence/workspace/07_SO逆向分析) | 仅作对标实证。核对周期、线程、命令、守卫、变身和安全 |
| 8 | [域间接口](evidence/workspace/01_需求与场景/运控领域对外接口与场景交互说明.md) · [MC 所有权](evidence/workspace/05_GPT架构评审/output/20261129_interface_design/MC_INTERFACE_OWNERSHIP_MATRIX.md) · [系统/任务/感知/安全设计](evidence/workspace/03_参考库/qiliang_T1Pro报告库/docs/design/quadruped-feature-spec) | 区分产品范围、方案候选以及对端全部责任 |
| 9 | [旧版架构与评审迭代](evidence/workspace/05_GPT架构评审/output) · [本地预审 59 条](evidence/workspace/05_GPT架构评审/Collie运控架构与框架设计-详细审阅意见.md) | 最后一轮对照，注明确认、反驳、修正、保留和新增 |

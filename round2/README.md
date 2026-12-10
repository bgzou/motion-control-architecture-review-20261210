# 第二轮 · 动作图接入、控制权与安全支路

本包面向核心运控和软件负责人的专项评审，沿用第一轮原框架快照。新增现行 Action Graph、局部的软件参考实现、网页版第一轮报告和复核任务书。

- [专项任务书](TASK_BOOK.md) 与 [第一轮 E/F 相关问题和第 10 节](review/ROUND1_SWITCH_SAFETY_EXTRACT.md)
- [第一轮网页版完整报告](review/ROUND1_WEB_REVIEW.html) 与 [第一轮原框架可读文本](../review_inputs/FRAMEWORK_HTML_TEXT.md)
- [最新版切换设计](graph/docs/Collie_Action_Switching_Design.md) · [配置合同](graph/docs/Action_Switch_Config.md) · [37 个 Action 和 94 条 Transition 的源导出](graph/action_switch/) · [关键边、Guard 和归属子集](review_inputs/FOCUS_EDGES_AND_GUARDS.json)
- [动作图工作簿逐页 CSV](workbook_csv/INDEX.json) · [导出器](graph/switch_config.py) · [结构与浏览器验证](graph/Test_Result.md)
- 本地参考实现的 [切换状态机](runtime_reference/src/inference/src/action_skill_manager.cpp)、[安全监测](runtime_reference/src/inference/src/safety/as2w_safety_monitor.cpp)、[运行会话接线](runtime_reference/src/inference/src/as2w_session.cpp) 和 [单一设备写线程](runtime_reference/src/as2w_interface/src/as2w_robot_interface.cpp)
- [本轮证据清单和 SHA-256](MANIFEST.csv) · [版本基线](SOURCE_VERSIONS.json) · [历史快照](https://github.com/bgzou/motion-control-architecture-review-20261210/tree/a00c45c75aa41dfd08f7b46352018ae09f1e7d71)

工作簿通过 12 页 CSV 保留有值的行、列顺序和 Excel 行号，源工作簿 SHA-256 记录在清单中。源文件快照按各自提交号记录。Action Switch 运行投影全部未启用，参考代码仅用于静态核对，不表示当前真机在使用这个二进制，也不包含可运行部署包。已对运行环境类标识做脱敏。原始工作簿二进制、固件、模型权重、全量日志和与本轮无关的资源不在增量包内。

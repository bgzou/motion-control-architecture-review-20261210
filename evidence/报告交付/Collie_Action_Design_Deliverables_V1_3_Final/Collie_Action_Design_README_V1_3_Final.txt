# Collie Action V1.3 Final

- `Collie_Action_Inventory_and_Routing_V1_3_Final.xlsx`：36 个 Action；含 Action 总表、调用与路由、内部切换机制、变身回退矩阵、异常判据和待确认事项。
- `Collie_Action_Graph_V1_3_Final.md`：Mermaid Action Graph。
- `Collie_Action_Switching_Design_V1_3_Final.md`：完整设计说明。
- `Collie_Action_Design_V1_3_Final.html`：完整 HTML 阅读版（Mermaid 使用 CDN 渲染）。

关键设计：
1. 所有可调用过渡动作和异常接管均列入 Action 总表；删除重复的“非独立Action归类”和“过渡动作模板”。
2. Rolling/Stepping 统一使用 Q_MOVING_TO_STAND_PD。
3. Q2B/B2Q 按 phase 选择源侧 ABORT 或目标侧 COMPLETE。
4. BIPED_HAND_GUIDED 是默认交互 Bundle，BIPED_RL_BALANCE_BASE 是持续运行的下肢平衡底座。
5. CSV 外力阻挡使用 BIPED_UPPER_BODY_COMPLIANT_HOLD；外力解除后统一使用 UPPER_BODY_RETURN_HOME_PD。
6. 全身 RL 的初态准备、正常退出、异常退出分别使用独立 Action。

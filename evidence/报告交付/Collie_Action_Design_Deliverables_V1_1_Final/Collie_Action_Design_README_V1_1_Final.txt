# Collie Action 设计交付包 V1.1 Final

- `Collie_Action_Inventory_and_Routing_V1_1_Final.xlsx`：Action 总表、路由边表、过渡动作模板、非独立 Action 归类、切换方式、异常与特殊模式、待确认事项。
- `Collie_Action_Graph_V1_1_Final.md`：Markdown + Mermaid 完整动作图，可用 Markdown Preview Enhanced 预览和编辑。
- `Collie_Action_Switching_Design_V1_1_Final.md`：切换方式、准入准出、四足姿态分支、双足两种动作组织方式及用户中断规则。

修订重点：
1. 四轮足滑行与踏步分为两个独立 Action，均要求多地形适应。
2. 双轮足动作分为 RL 平衡基座 + 上半身 CSV Overlay，以及全身 RL。
3. 四轮足站立/坐下/趴下之间按方向定义 PD 过渡 Action。
4. Action 准入准出只写动作相关的物理状态；传感器有效性和系统级条件由上层管理。
5. 用户中断与异常安全分支分开；推荐切换方式列不放需求编号。

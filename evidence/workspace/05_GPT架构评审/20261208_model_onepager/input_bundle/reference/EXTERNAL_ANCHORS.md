# 外部锚点（DreamWaQ / CTS / RoboGauge / SSR）

> 强度：**D 外部资料**。可以引用其结论与做法，**不能**当成 Collie 的成绩或已实现能力。
> 检索时间：2026-12-08。链接可能变动，引用时保留 arXiv 编号。

---

## S13-a DreamWaQ（隐式地形想象的盲走基线）

- 论文：**Learning Robust Quadrupedal Locomotion With Implicit Terrain Imagination**，ICRA 2023，arXiv:**2301.10602**
- 核心：**CENet（Context Estimation Network）** 仅用本体历史估计两件事——**隐式地形上下文** 与 **机体速度**；配特权 critic 的**单阶段 PPO**；部署不需要深度/激光。
- 一句话：把"地形想象"放进本体编码器，让盲走策略靠历史推断"哪里能站、哪里能走"。
- 谱系：DreamWaQ → DreamWaQ++（点云）→ PIE（深度显式 + 隐式），是低成本平台感知运控的三条线。
- 对我们的用法：L2 地形通过的**第一步基线**；同时给出"盲走上界"，用来判断楼梯是否真的必须上视觉。

## S13-b CTS（Concurrent Teacher–Student）

- 论文：**Concurrent Teacher-Student Reinforcement Learning for Legged Locomotion**，IEEE RA-L 2024，arXiv:**2405.10830**（南科大 SDIM / 浙大 ZJUI / 逐际动力）
- 核心：特权教师与仅本体感知的学生**在同一个 PPO 循环里并行 rollout、联合更新**，而不是"先训教师再蒸馏"。
- 对我们的用法：MoE 学生的训练骨架；也适合"仿真特权 → 部署本体"的通用范式。

## S13-c RoboGauge（latent MoE + 可迁移性评分）

- 论文：**Toward Reliable Sim-to-Real Predictability for MoE-based Robust Quadrupedal Locomotion**，RSS 2026，arXiv:**2602.00678**（西安交通大学）
- 两个结论：
  1. **MoE 放在表示编码器（latent），不放在动作头**；配**统一 actor** 更稳。action 侧 MoE（AC-MoE/MCP）容易发散。
  2. **RoboGauge**：Isaac Gym → MuJoCo 的跨引擎 sim-to-sim 评估，用 8 维本体指标分层压测，把"选哪个 checkpoint 上真机"变成可量化决策。
- 对我们的用法：MoE 的结构选型依据 + 自建评分卡的模板；尤其适合"真机贵、试错危险"的人形/轮足。

## S13-d SSR（想象落脚点 + 对称性 + 分地形 AMP）

- 论文：**SSR: Scaling Surefooted and Symmetric Humanoid Traversal Toward the Open World**，arXiv:**2605.30770**（浙江大学；AgiBot X2；项目页 `https://ssr-humanoid.github.io/`）
- 核心：**单阶段端到端** 第一视角深度 + 本体感觉 PPO，三个关键设计——
  1. **想象落脚点引导**：学习预测摆动相的**将接触点**并评估其支撑，指导预接触摆动到稳定区域；
  2. **等变潜空间对称增广**：左右对称/等变约束；
  3. **分地形多判别器 AMP**：风格与自然度按地形分别判别。
- 结果：楼梯/沟壑/高台/草地坡零样本，**1.3 km 户外长程**；基线 HPL（多阶段视觉 parkour）、PIM（单阶段高度图）。
- 对我们的用法：落点辅助头 + 支撑分数安全门的直接参照；**注意它是纯足式人形**，我们是轮足，滚动相不需要落点——这既是简化，也是差异化的来源。

---

## 引用格式建议

- 正文：`想象落脚点引导（SSR, arXiv:2605.30770）`
- 角标：`外部锚点 S13-d`
- **不要**写"我们已实现 SSR 式落点预测"，只能写"拟采用/待验证"。

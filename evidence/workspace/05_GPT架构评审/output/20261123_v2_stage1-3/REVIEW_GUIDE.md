# 怎么自己审阅 V2 Stage 1–3

> 目标：不是逐字校对，而是判断**架构能不能讲清、边界有没有错、接口方向对不对、风险有没有被藏**。  
> 你不需要读全部 30 万字；按下面路线，**90 分钟能形成第一轮意见，半天能形成可执行结论**。

---

## 0. 先定审阅目标

你审的是四件事：

1. **全貌**：能不能用一张图讲清“谁请求、谁编排、谁计算、谁发令、谁保护”。
2. **所有权**：每个概念有没有唯一归属；`mc_gateway`/PolicyManager、Manifest 子合同、Worker/RT 有没有混。
3. **接口方向**：每个模块的 N.5 是“我消费谁”，N.6 是“我产出给谁”，不能反。
4. **风险**：P0、50 Hz 未实测、HAL/双足/Q2B 未签收，有没有被写成“已解决”。

**不用审**：具体字段拼写、代码实现、完整 03 接口表逐行、文风。这些是后面阶段的事。

---

## 1. 三遍法（推荐）

### Pass 0：15 分钟，先看“地图”

读：

1. `README.md`（归档说明）
2. `REVIEW_V2_STAGE1-3.md` §1–§3（已知问题）
3. `00_OUTLINE_AND_MAP_v2.md` 的：
   - §2 目录
   - §3 章节→模块→主图节点表
   - §4.2 静态图、§4.2a Worker↔RT、§4.2b mc_gateway 内部
   - §7 产品 crosswalk 目录

**判断**：目录是否像一本书，而不是旧 Part 拼接；`PolicyManager/ActionGraph/Registry/ActionBundle` 是否有位置；`RC` 是否被定义。

### Pass 1：60–90 分钟，读“全貌 + 两个样板”

读：

1. `01_OVERVIEW.md` 全文（用 `edits/01_OVERVIEW.fixed.md`，不要用 zip 原始版）；
2. `02_MODULES/07_registry_manifest_loader.md` 全文；
3. `02_MODULES/11_rt_snapshot.md` 全文。

**判断**：

- 13 步能不能顺着读下来；
- Manifest 子树是否“包含 ObsSpec/ActionSpec”，不是平级；
- Worker 50Hz 和 RT 200Hz 有没有箭头、有没有“RT 不等 Worker”；
- `mc_gateway` 和 PolicyManager 是否分开；
- `I08` 和 `I13` 是否分开；P0 是否可见；
- 这两章是否“像同一个作者写的”。

### Pass 2：60–90 分钟，抽查“最容易错”的章节

读：

1. `03_INTERFACES.md` 的 18.1、18.2、18.5、18.6、19.1；
2. `04_gateway.md` 的 4.2/4.5/4.6；
3. `05_policy_manager.md` 的 5.4/5.5/5.6；
4. `08_worker_runner.md` 的 8.5/8.6；
5. `13_switch_coordinator_epoch.md` 的 13.5/13.6。

**判断**：

- 每个 ID 在模块章里是“输入”还是“输出”；
- 和 `03_INTERFACES.md` 19.1 的生产者→消费者是否一致；
- 有没有把 `Nav/RC` 的速度写成经过 PolicyManager；
- 有没有把 `I08` 当执行许可、把 `I13` 当无条件 READY；
- `04` 的 E02/E06/I22/I07、`05` 的 I08、`08` 的 I07、`13` 的 I12 是否已经修。

### Pass 3：2–3 小时，只抽查其余模块

`06/09/10/12/14/15/16/17` 不需要逐字读。每章只看：

- `N.1` 一句话职责；
- `N.2` 你在这里；
- `N.3` 做什么/不做什么；
- `N.8` 关键不变量/失败；
- `N.10` 常见误解。

如果这五节能看懂，这一章就基本可用；看不懂再回到 N.4/N.5/N.6。

---

## 2. 90 分钟最短路线

| 时间 | 做什么 | 产出 |
|---:|---|---|
| 0–10 min | 读 `README` + `REVIEW_V2_STAGE1-3` §1–§3 | 知道已知问题 |
| 10–25 min | 读 `00_OUTLINE_AND_MAP_v2` §2/§3/§4.2 | 判断目录/概念图 |
| 25–55 min | 读 `01_OVERVIEW`（fixed） | 判断全貌/13 步 |
| 55–75 min | 读 `07`、`11` 的 N.1/N.2/N.5/N.6/N.8 | 判断样板质量 |
| 75–90 min | 抽查 `04/05/08/13` 的 N.5/N.6 | 判断接口方向 |
| 最后 5 min | 填 `REVIEW_SHEET_V2_STAGE1-3.csv` 的“你的结论/意见” | 可执行意见 |

---

## 3. 八个必答问题

读完后，不看文档，试着回答；答不出就是结构问题：

1. 一次“站起来”从 task_engine 到 HAL 经过哪些模块？哪一步只是受理、哪一步才是设备接受？
2. `mc_gateway` 和 `PolicyManager` 是什么关系？`Nav/RC` 的速度为什么不是“进 PolicyManager”？
3. `RunnerManifest` 包含哪些子合同？`ObsSpec/ActionSpec` 是它的子合同还是兄弟？
4. Worker 50Hz 和 RT 200Hz 怎么共存？ZOH 和插值的区别是什么？
5. 四把钥匙是哪四个？`InputSourceLease` 和 `ControlLease` 为什么不是同一把？
6. 为什么只有 `mc_rt` 能写 HAL？HAL 的 ACK/watchdog 各证明什么？
7. `can_exit=READY` 的 P0 到底是什么？25ms 为什么不是修复？
8. 全局 E_STOP 的权威在谁？MC SafetyKernel 能做/不能做什么？

---

## 4. 红旗清单（看到就打问号）

- 把 `ObsSpec/ActionSpec` 画成 `RunnerManifest` 的平级节点。
- 把 `mc_gateway` 当 PolicyManager，或把 `Nav/RC` 速度写成经过 PolicyManager。
- 把 `I08 RunnerReady` 当执行许可，或把 `I13 READY` 当无条件切换。
- 把 `InputSourceLease` 1000ms 与 `ControlLease` 500/150ms 合并。
- 把本地 `mc_safety` 的 ESTOP 写成全局 `SystemState.E_STOP`。
- 模块章 N.5/N.6 有“既不是生产者也不是消费者”的 ID，或方向反了。
- 出现 `Part 1（D0–D2）`、`D3.5`、`[V1.2-解释]`。
- 把 50Hz 写成实测，把 SIL/合同测试写成 HIL。
- 把 Q2B/Balance/Recovery 写成已开放。

---

## 5. 你的意见怎么写

不要写“感觉不对”，按这个格式给我，最有用：

```text
文件/节：
类型：A 架构决策 / B 接口方向 / C 结构文字 / D 问题
原文/位置：
为什么：
建议：
是否阻断 Stage 4：是/否
```

示例：

```text
文件/节：04_gateway.md 4.5.1 / 4.6.1
类型：B 接口方向
原文：E02/E06 在 ProductApiAdapter 上游；I22 在其下游
为什么：E02/E06 是产品输出，I22 是 RT→Gateway 输入
建议：E02/E06 移到第17章下游；I22 作为 ProductStatePublisher 上游
是否阻断 Stage 4：是
```

如果不想写长文，只写 **Top 5** 就够：

1. 最影响理解的问题；
2. 最影响接口实现的问题；
3. 最影响安全边界的问题；
4. 最影响后续 Stage 4 的问题；
5. 你认为“可以接受”的最大妥协。

---

## 6. 评分卡（可选）

每项 1–5 分，3 分以下就是要改：

| 维度 | 1 分 | 5 分 | 你的分 |
|---|---|---|---:|
| 全貌可复述 | 看完仍不知道谁调用谁 | 能 5 分钟讲给同事 |  |
| 概念所有权 | Manifest/Service/运行时混 | 每个概念唯一归属 |  |
| 模块边界 | 章与章重复/割裂 | 每章有“你在这里”+不负责 |  |
| 接口方向 | N.5/N.6 混 | 与 03 19.1 一致 |  |
| Worker/RT | 两个频率讲不清 | 50/200/ZOH 一条线 |  |
| 四把钥匙 | Lease 混在一起 | 四个检查点清楚 |  |
| 风险诚实 | 把 P0 写成已修 | P0/未实测/不能上机可见 |  |
| 可读性 | 像 merge 稿 | 像一本书 |  |

---

## 7. 你不需要做的事

- 不需要逐字读 `03_INTERFACES.md` 的 30 个 I 接口；
- 不需要校对字段名；
- 不需要判断代码能不能编译；
- 不需要替 GPT 重写正文；
- 不需要把所有问题都找出来。**你只需要判断“方向对不对、边界有没有错、能不能继续”**。

---

## 8. 你审完后给我什么

最理想：填好的 `REVIEW_SHEET_V2_STAGE1-3.csv`。  
其次：按 §5 格式写 Top 5。  
最差也可以：直接说“Stage 3 先修接口方向，Stage 4 暂缓”或“可以继续 Stage 4”。

我会把你的意见分成：

- **必须改**（阻断 Stage 4）；
- **应当改**（Stage 4 前/后）；
- **可以不改**（文字/偏好）；
- **需要你拍板**（架构取舍）。

然后转成给 GPT 的 Stage 3.1 / Stage 4 指令。

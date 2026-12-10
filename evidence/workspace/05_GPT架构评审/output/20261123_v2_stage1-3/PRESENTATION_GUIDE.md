# V2 Stage 1–3 怎么讲：5 个故事、12 页、30/60/90 分钟

> **先记住一句话**：这 18 个文件是“素材库”，不是“讲稿”。  
> 你讲的时候不要按文件讲，按**一条主线 + 五个故事 + 一张接口表 + 一条风险线**讲。

---

## 1. 一句话主线

> **一个关节出口、四条流、三时钟、四把钥匙；先把“谁拥有什么”讲清，再讲“谁在运行时调用谁”。**

- 一个出口：只有 `mc_rt` 能写正常 HAL。
- 四条流：Action、Velocity、Feedback、Safety。
- 三时钟：50 Hz 策略/Worker、200 Hz RT、1 kHz 设备目标。
- 四把钥匙：Session、ControlLease、SafetyLease、HAL writer；速度通道额外有 InputSourceLease。

---

## 2. 先定“讲给谁”

| 听众 | 讲什么 | 不讲什么 |
|---|---|---|
| 软件同事 | 模块边界、接口方向、失败路径、P0 | 产品任务细节、字段拼写 |
| 架构评审 | 概念图、所有权、接口矩阵、风险 | 代码实现、训练细节 |
| 非软件决策者 | 五个盒子、一个故事、三个风险 | D0–D16、字段、Schema |
| 新同事 | 01_OVERVIEW + 07/11 两个样板章 | 全 14 章、03 全表 |

**通用原则**：先讲“为什么需要这个模块”，再讲“它不做什么”，最后才讲字段。

---

## 3. 30 分钟版：只讲 8 页

适合第一次评审、领导汇报。

| 页 | 标题 | 一句话 | 来源 |
|---:|---|---|---|
| 1 | 一个关节出口 | 任务/导航/安全都不能绕过 RT 直接写电机 | `01_OVERVIEW` 3.1/3.2 |
| 2 | 一次“站起来” | Task→Gateway→PolicyManager→Loader→Worker→RT→HAL，13 步 | `01_OVERVIEW` 1.3 |
| 3 | 静态概念 | Behavior/Action/Bundle/Manifest/Runner 是五种东西 | `01_OVERVIEW` 第2章；`07` 7.2/7.4 |
| 4 | Manifest 子树 | Manifest 拥有 ObsSpec/ActionSpec；RobotDescription/Release 是外部引用 | `07` 7.4 |
| 5 | Gateway 不是 PolicyManager | `mc_gateway` 是进程；`Nav/RC` 速度走 Adapter 到 RT | `01_OVERVIEW` 3.3；`04` 4.1/4.2 |
| 6 | 50/200/1k 怎么共存 | 50Hz 出目标，200Hz 检查/保持，1kHz 执行；ZOH 不是插值 | `01_OVERVIEW` 3.4；`11` 11.4.3 |
| 7 | 四把钥匙 | 身份/资源/安全/设备写权；InputSourceLease 是速度通道前置 | `01_OVERVIEW` 3.5；`12` 12.4 |
| 8 | 风险与 P0 | 切换的 P0 未修；HAL/双足/Q2B/WCET 未签收，不能上机 | `01_OVERVIEW` 3.6；`13`/`15`/`16` |

**收尾句**：  
> “架构方向已经能拆任务；但 P0 和硬件证据没闭环，所以现在不能上机。”

---

## 4. 60 分钟版：12 页

在 30 分钟版基础上加：

| 页 | 标题 | 一句话 | 来源 |
|---:|---|---|---|
| 2 | 静态图怎么读 | 定义面/运行面两栏，不是执行顺序 | `00_OUTLINE_AND_MAP_v2` §4.2 |
| 5 | Gateway 内部 | Product/Input/Velocity/SystemGate/Safety Adapter 的分流 | `00_OUTLINE_AND_MAP_v2` §4.2b；`04` |
| 7 | 双租约 | 产品 1000ms 输入源 ≠ 内部 500/150ms 资源租约 | `03` 18.4；`12` 12.4 |
| 9 | 切换/Epoch | 准备≠提交；旧 epoch 永久失效；P0 是语义竞态 | `13` 13.4 |
| 10 | 安全/E_STOP | 全局 E_STOP 权威在 state_machine；MC 只做本地保护 | `15` 15.4；`16` 16.4 |
| 11 | 接口矩阵 | E01–E14 / I01–I30 一张总表；McAction/McCommonState 映射 | `03` 18.1/18.5/18.6/19.1 |
| 12 | 模块地图 | 14 章不是 14 个进程；章=职责单元 | `00_OUTLINE_AND_MAP_v2` §3 |

**60 分钟的关键动作**：讲到第 11 页时，现场打开 `03_INTERFACES.md` 的 18.1/19.1，只指一行，证明“接口只有一个事实源”。

---

## 5. 90 分钟版：加“三个失败故事”

在 60 分钟版后加：

### 故事 A：Worker 挂了

- RT 不等 Worker；
- 候选过期/超过 25 ms 走保护；
- Worker 挂死不能拖住 5 ms 控制。
- 来源：`11` 11.4.2/11.8；`08` 8.4.3。

### 故事 B：切换时旧 Runner 还“READY”

- `can_exit` 在 step 前发布 READY；
- 随后挂死/NaN/phase 变化，RT 可能误提交；
- 25 ms 扩大窗口，不是修复。
- 来源：`13` 13.4.3/13.8；`01_OVERVIEW` 3.6。

### 故事 C：HAL 拒收/断链

- RT 只发一次正常命令；
- HAL 可独立拒收/看门狗；
- 不代表功能安全已签收。
- 来源：`16` 16.4/16.8；`15` 15.4。

---

## 6. 12 页幻灯片结构（可直接做 Deck）

```text
01 封面：一个关节出口
02 一页总图：五层/四流/三时钟/一条铁律
03 一次“站起来”：13 步
04 五种东西：Behavior/Action/Bundle/Manifest/Runner
05 Manifest 子树：包含 vs 引用 vs 实例化
06 Gateway 不是 PolicyManager：Adapter 分流
07 Worker↔RT：50/200/ZOH
08 四把钥匙 + 双租约
09 切换/Epoch：准备≠提交，P0
10 安全/E_STOP/HAL：谁保护谁
11 接口矩阵：E01–E14 / I01–I30，McAction/McCommonState
12 风险与下一步：P0/WCET/HIL/不能上机
```

每一页只放**一个结论 + 一张图/一张表 + 一句风险**。不要把 14 个模块都塞进 12 页；模块细节留在“附录/问答”。

---

## 7. 现场怎么讲：每页三句话

| 页 | 第一句（问题） | 第二句（机制） | 第三句（边界） |
|---|---|---|---|
| 01 | 为什么不能每个模块直接写电机？ | 一个关节必须有一个有截止/所有权/保护判据的出口 | 其他模块只能提候选/许可 |
| 02 | 这套系统有几个主体？ | Gateway/Worker/RT/Safety + HAL；四条流三时钟 | 不是五个进程一一对应五个层 |
| 03 | 一次站起来怎么走？ | Task→Gateway→PM→Loader→Worker→RT→HAL；受理≠完成 | 资产/P0/硬件未闭环 |
| 04 | Action、Bundle、Manifest、Runner 什么区别？ | 定义/组合/合同/实例四种东西 | 不要用一个词代替四个 |
| 05 | Manifest 里有什么？ | 拥有 Spec/Asset/Golden；引用本体/Release；实例化 Runner | ObsSpec 不是兄弟 |
| 06 | Gateway 和 PM 什么关系？ | Gateway 是进程，PM 是其中编排模块；Nav/RC 走 Adapter | 不是所有请求都进 PM |
| 07 | 50Hz 和 200Hz 怎么共存？ | 50Hz 出目标；200Hz 检查/保持；ZOH | 不是 200Hz 推理，也不是默认插值 |
| 08 | 为什么四把钥匙？ | 身份/资源/安全/设备写权分别失效 | 不能合成一个 boolean |
| 09 | 切换为什么难？ | 准备≠提交；Epoch 原子换；旧候选失效 | P0 未修 |
| 10 | 故障谁兜底？ | 本地 Safety/ HAL watchdog/硬件急停分层 | 全局 E_STOP 只在 state_machine |
| 11 | 接口在哪里？ | E 外部、I 内部；字段一次定义 | 模块章只引用 ID |
| 12 | 现在能做什么？ | 可拆编码任务 | 不能上机 |

---

## 8. 不要讲什么

- 不要按 `04` 到 `17` 一章一章讲；听众会丢失主线。
- 不要把 `03_INTERFACES` 的 30 个 I 接口逐条念。
- 不要花时间解释字段名/单位；会上一页图即可。
- 不要讲 `Part 1（D0–D2）` 或版本合并过程。
- 不要用“已经设计保护”代替“P0 已修”。
- 不要说“50Hz 已实测”或“36/36 通过可以上机”。

---

## 9. 听众提问怎么答

| 问题 | 一句话答 | 指到哪 |
|---|---|---|
| 五个责任区是五个进程吗？ | 不是；责任区管语义，进程管隔离 | `01_OVERVIEW` 3.1 |
| Worker 为什么不直接写 HAL？ | 一个关节只能有一个有截止/所有权的出口 | `11` 11.3 |
| Manifest 和 ONNX 什么关系？ | Manifest 是合同，ONNX 只是 Asset | `07` 7.4 |
| Nav/RC 为什么不能直接进 PM？ | 连续速度走 VelocityAdapter→RT；离散动作才进 PM | `01_OVERVIEW` 3.3 |
| 50Hz 是不是插值成 200Hz？ | 不是；50Hz 出目标，200Hz ZOH 保持 | `11` 11.4.3 |
| InputSourceLease 和 ControlLease 什么区别？ | 产品速度源 vs 内部运动资源；1000ms vs 500/150ms | `03` 18.4；`12` 12.4 |
| 为什么不能双写 HAL？ | 无法确定最后写者/责任；HAL 只认一个 writer | `16` 16.4 |
| 现在能上机吗？ | 不能；P0/硬件/资产未闭环 | `01_OVERVIEW` 3.6 |

---

## 10. 一页讲义（可打印）

```text
一个出口：mc_rt → HAL（唯一 normal writer）
四条流：Action / Velocity / Feedback / Safety
三时钟：50Hz 策略/Worker；200Hz RT；1kHz 设备
四把钥匙：Session / ControlLease / SafetyLease / HAL writer
双租约：InputSourceLease 1000ms（产品速度源）
        ControlLease 500/150ms（内部资源）
一个合同：RunnerManifest 拥有 RunnerSpec/ObsSpec/ActionSpec/Asset/Golden/Ownership/Lifecycle
一个映射：McAction 数值 → action_id → Manifest → Graph 节点
一个 P0：can_exit READY 在 step 前发布；25ms 不是修复
一个结论：可拆编码任务，不能上机
```

---

## 11. 文件与讲的对应关系

| 要讲的 | 用哪个文件 |
|---|---|
| 全貌/13 步 | `01_OVERVIEW.fixed.md` |
| 概念图/章表 | `00_OUTLINE_AND_MAP_v2.md` §2/§3/§4 |
| Manifest/Registry/Loader | `07_registry_manifest_loader.md` |
| RT/Snapshot/ZOH | `11_rt_snapshot.md` |
| Gateway/PM/Nav/RC | `04_gateway.md`、`05_policy_manager.md`、`01_OVERVIEW` 3.3 |
| 速度/双租约 | `12_velocity_arbiter.md`、`03` 18.4 |
| 切换/Epoch/P0 | `13_switch_coordinator_epoch.md` |
| 安全/E_STOP/HAL | `15_safety_kernel_lease.md`、`16_hal_device_hal.md` |
| 接口/McAction/McCommonState | `03_INTERFACES.md` 18.1/18.5/18.6/19.1 |
| 模块地图 | `00_OUTLINE_AND_MAP_v2.md` §3 |

---

## 12. 最后一句

**你讲的是“一个系统怎么保证一个关节只被一个可信出口写”，不是“18 份文档的摘要”。**  
把这句话讲清，剩下的模块都是它的展开。

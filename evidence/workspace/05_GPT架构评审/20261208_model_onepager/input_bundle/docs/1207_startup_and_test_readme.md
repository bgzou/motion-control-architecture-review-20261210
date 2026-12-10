# 本模型（四合一 V66GLIDELAND_FLATSTEP：落地 19a.10 + 直切 FixedStand 200/4，rev E 增益）的启动脚本工程

> **这是什么**：`部署参考\1203_落地19a10_直切FixedStand\` 这套交付**专用**的启动工程。双击即用，不依赖 `部署测试\` 下的任何文件。
> **它启动的是**：CPRO 上的四合一部署 `v66glideland_flatstep_factory`（一个二进制四个策略，A / start / B / Y）。
> **本次口径（2026-12-03 rev E，操作员明确）**：以 **1128 四合一归档**为基线**重编**——策略2 与其余状态机逐项不变，共 5 处变更：
> 1. **策略3 落地权重** `19a.7-25600 → 19a.10-31800`（`models/land/actor.onnx 8a063e3f…`）。
> 2. **落地出口**：`PolicyLand → FixedStand(腿 200/4)` 直接切，0.4 s 状态内斜坡；**不再进 LandHold / ReturnStand**。
> 3. **策略1 起身轮端 kd = 0/0.5**（2026-11-25 factory 实测值）。
> 4. **策略3 落地关节 = 40/1**（交付值），wheels 0/1。
> 5. **策略4 踏步：关节 55/2（交付值）+ 轮 kp/kd 0/1.0（交付 0/2）**。
> **新 ARM64 二进制**：`e864694836d9cb079f0457321726d7a73b231071d70c4df715e208634aa3ac2e`（2026-12-03 21:3x 在 CPRO 上由补丁源码重编，CTest 8/8 + audit RC=0）。
> **现场验收**：`20261203-213703`（rc=0）已跑通并被操作员判定“可以”（踏步轮 0/1.0 = 解决异响）；完整证据见 `部署测试/08_策略归档/1203_踏步行走_起身行走_落地_四合一状态控制_归档_解决异响/`。

---

## 1. 启动前 30 秒检查

1. `deploy.txt` **第一行**必须是 `v66glideland_flatstep_factory`（只读这一行）。
2. CPRO 已上电；USB 线插好（USB 入口），或笔记本与 CPRO 在同一路由器（WiFi 入口）。
3. `hdc` 在 `.\hdc\hdc.exe`（本目录自带）。
4. 遥控器在手上，**X 键/物理急停可用**。
5. **狗必须先上电并趴下**（Passive）。DryRun 会检查 `low packets`；`low packets=0` 说明 CPRO 与狗之间 `eth0` 没通或狗没上电。

连不上时（本脚本**不会**自动 kill/start hdc，按现场规则手动来）：

```bat
.\hdc\hdc.exe kill -r
.\hdc\hdc.exe start -r
.\hdc\hdc.exe list targets -v      :: 要看到 0123456789ABCDEF  USB  Connected
```

## 2. 两个入口（2026-11-30 规则：只有这两个）

```bat
双击 启动_USB.cmd            :: USB，只读 DryRun（约 20–40 s）——不发 LowCmd、不动狗
启动_USB.cmd -go             :: USB，运动会话（900 s 监测；启动后 120 s 内必须按 A）

双击 启动_WiFi.cmd           :: WiFi 8710，只读 DryRun
启动_WiFi.cmd -go            :: WiFi 8710，运动会话
启动_WiFi.cmd -ip <IP>       :: 指定 CPRO WiFi 地址（一般不用）
启动_WiFi.cmd -scanonly      :: 只找地址，不连接
```

> 网络工具 `固定CPRO_IP.cmd` 保留，但**不算启动入口**。

> **DryRun 必须看到**：`FIELD_RC=0` + `HIP FRAME: map hip sign=1` + `FACTORY-STAND AUDIT PASS`（`wheels 0/0.5`）+ `THREE-STAGE AUDIT PASS`（`legs 40/1`、`FixedStand 200/4`）+ `FOUR-STAGE AUDIT PASS`（`legs 55/2, wheels 0/1`）+ step1 `models/land/deploy.yaml b64f4626…`、`models/flatstep/deploy.yaml 24b43fa2…`、binary `e8646948…`。
> 若停在 `low packets=0`（`FIELD_RC=5`）＝狗没上电或 CPRO `eth0` 没起来，不是脚本坏。

## 3. 本模型的按键链

```
趴(A) → 四足站定 200/4
        ├ start → 策略4 踏步（180 s 上限，腿 55/2、轮 0/1；再按 start 回四足站定）
        └ B     → 策略1 双足起身(≤10 s，轮 0/0.5) → 自动 2 s → 策略2 双足滑行(无上限)
                                   └ Y（零速门 + 后仰门）→ 策略3 落地(≤10 s，腿 40/1)
                                                          → FixedStand 200/4（0.4 s 斜坡，无 LandHold/ReturnStand）
                                                          → 站定后 start=踏步 / B=起身 / Y=趴下
任意状态 Y = 趴下(FixSquat)；X / 物理急停 = 被动阻尼
```

> 本目录已**精简**：只保留启动、推送、日志回传所需文件（旧版状态图、通用户外流程文档、旧版户外执行要点、IP 缓存均已移除）。本版落地直接进 FixedStand 200/4（0.4 s 斜坡），不再有 LandHold/ReturnStand。

**门限（本二进制）**：踏步出口 `|轮 dq| ≤ 0.50` × 0.30 s；踏步中按 B 也是 0.50；滑行按 Y `|轮 dq| ≤ 2.00` × 0.30 s + 杆回中；滑行中**长按 Y ≥1 s 强制落地**（姿态门仍生效）。落地中 Y/A 忽略，只有 X 能停。

## 4. 四个策略的增益（本版）

| 策略 | 腿 kp/kd | 轮 kp/kd | 相对交付 |
|---|---|---|---|
| 1 双足起身 | 40/1 | **0/0.5** | D1（交付 0/1） |
| 2 双足滑行 | 25/0.8 | 0/0.5 | 同交付 |
| 3 落地 | 40/1 | 0/1 | 同交付 |
| 4 平地踏步 | **55/2** | **0/1.0** | D2（交付 55/2 + 0/2，只改轮） |

**合同偏差**：D1 起身轮 0/0.5（2026-11-25 factory 实测值）；D2 踏步轮 0/1（操作员 2026-12-03 指定；腿保持交付 55/2）；D3 落地 `landed` 用 IMU 姿态代理（既有）。**落地 40/1 / 轮 0/1 与踏步腿 55/2 都是交付值**。

**离线门（rev E）**：x86 与 CPRO ARM64 均 **CTest 8/8**、`--offline-audit` **RC=0**（`land … legs 40/1, wheels 0/1`、`flatstep … legs 55/2, wheels 0/1`、`DIRECT … wheels 0/0.5`、`FixedStand 200/4`）；19a.10 parity **PASS**；**DryRun 实测 `FIELD_RC=0`**。

## 5. 首场必须盯的五件事

1. **落地后 0.4 s 斜坡**：`publisher.log` 出现 `[PolicyLand] → FixedStand (…0.4 s in-state ramp…)` 后约 0.4 s 打印 `LAND→STAND RAMP complete`；出现 `LandHold`/`ReturnStand` = 拿错二进制。
2. **LAND 段 kp/kd 40/1、RISE 段后轮 kd 0.5、FLATSTEP 段腿 55/2 + 轮 kd 1.0**（`debug_policy.csv` 的 `applied_targets`）。
3. **踏步轮 kd 1.0（新）**：轮阻尼比交付 2.0 弱，踏步时轮子跟随/滑移可能更明显 → 先小速度、看轮 dq 与位移，异常立即 X。
4. `landed=1` 约 t≈1.0 s；进 FixedStand 约 t≈3.0 s（`kLandMinSeconds`）。
5. 斜坡期间 PD 峰值约 22 N·m；出现 `FIELD_SAFETY_HARD`/`EmergencyDamping` 立即记录并按 §6 回滚。

## 6. 回滚（30 秒，不重编）

```
/root/as2w_deploy/archive_20261203_2135_pre_revE/   (rev D：踏步 40/1、二进制 c2bd1ddf…)
/root/as2w_deploy/archive_20261203_2105_pre_revD/   (rev C)
/root/as2w_deploy/archive_20261203_2005_pre_revC/   (rev B)
/root/as2w_deploy/archive_20261203_1945_pre_gain_override/ (rev A 的上一版)
/root/as2w_deploy/archive_20261203_1515_pre1203land/ (1201c)
```

回滚 rev D：

```bash
cd /root/as2w_deploy
cp archive_20261203_2135_pre_revE/bin/as2w_v66glideland_flatstep_factory_publish \
   build-v66glideland-flatstep-factory/deploy/robots/as2w/v66glideland_flatstep/
cp archive_20261203_2135_pre_revE/models_flatstep/* models/flatstep/
cp archive_20261203_2135_pre_revE/models_land/* models/land/
cp archive_20261203_2135_pre_revE/tools/* tools/
```

## 7. 已知边界

1. 只重编发布端 + 落地权重/增益 + 踏步轮 kd；策略2 未动；**踏步轮 2→1 未做独立回归/仿真**，首场按“新参数”看护。
2. 落地 `landed` 仍是 IMU 姿态代理（交付是四轮 Fz）。
3. 落地目标越限（右后膝最大 3.97°）、无关节位置夹紧——与 1128 相同。
4. **0.4 s 斜坡是部署层新增动作**；D1/D2 是操作员指定的增益，已按 2026-12-01 规则记录并重跑 parity/audit。
5. step1 的 21 项 SHA 里 `as2w_publish.cpp` 会打印 CPRO 现行树的值（12-03 源码漂移），**不等于**本二进制的构建源码（`675ec0a4…`）。二进制身份只认 `e8646948…`。

# T1 Pro 共享库与官方资料

整理日期 2026-12-08。

- robot_snapshot/ 是从本机 T1 Pro 真机部署快照复制的共享库及 T1 MC 配置。保留原目录层级，RK 有 3383 个库文件，Orin 有 2279 个库文件。计数按路径，包含版本化文件名。同一 lib 目录同时含架构依赖、共用库和其他机型构建。不是完整固件或可独立部署的运行环境。不包含实机日志、录包或用户数据。
- official/manuals/ 是原始用户手册和快速指南 PDF。
- official/urdf/ 是官网 T1 URDF v1.0.0 原始 ZIP 及其解包文件。官网标为 T1 V3.0，包内 URDF 名为 QD1_T1-V2。
- official/downloads/ 包含下列成功下载且检验过格式的官方原包。未下载项仍保留原始入口。
- project_reference/ 是本项目适配的 MuJoCo 资产、SDK 调研索引和本地笔记，不是官方原包。其中 t1_v2/scene.xml 是当前项目适配场景。

## 官方入口

- [启元开发者下载页](https://dev.primebot.com/download)
- [启元文档中心](https://qyro.atomgit.com/)
- [官方 T1 SDK 仓库](https://github.com/QyroTech/qyro-t1-sdk)
- [官方 T1 URDF 仓库](https://github.com/QyroTech/qyro-t1-urdf)
- [官方手册入口](https://dev.primebot.com/contest/1)

## 官方软件原包

- [t1-sdk-v1.1.10.0.zip](https://csdn-tos.primebot.com/qiyuan/2026/11/17/6d4b15f6f28c4a26a97ac6677e0ceff5.zip) — 已包含
- [sim_mujoco_x86_v1.1.0.tar.gz](https://csdn-tos.primebot.com/qiyuan/2026/11/19/437414afe0e74a699c1bc4b003c46548.gz) — 已包含
- [sim_mujoco_arm_v1.1.0.tar.gz](https://csdn-tos.primebot.com/qiyuan/2026/11/19/84f8ff7f68434aaca6cd76e4955786e1.gz) — 已包含
- [PrimeConsole-Linux-1.0.4.deb](https://skillhub-tos.primebot.com/uploads/20261120/eb42718302be4435ac6649f5de9d8672/PrimeConsole-Linux-1.0.4.deb) — 已包含

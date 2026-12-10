---
markdown:
  image_dir: /images
---

# Collie Action Graph

实线表示普通动作路由，虚线表示叠加动作、示教或回位关系，粗线表示安全优先接管。连线标签保留原图的切换方式与条件。

```mermaid {filename="action_graph.png"}
flowchart LR
  subgraph INPUTS["上游任务与命令源（不是 MC Action）"]
    VOICE["语音 / APP / 遥控"]
    NAV["导航 / 跟随 / 运镜"]
    PER["地形识别 / 避障 / 下视防跌落"]
    SAF["安全监控 / 软急停 / 离地 / 跌倒"]
    VM["Action Router / 速度源仲裁"]
    VOICE --> VM
    NAV --> VM
  end

  subgraph QUAD["四轮足形态"]
    QS["QUAD_STAND<br/>四轮足站立"]
    QSI["QUAD_SIT<br/>四轮足坐下"]
    QLD["QUAD_LIE_DOWN<br/>四轮足趴下"]
    QLOC["QUAD_LOCOMOTION<br/>standard / terrain / loaded / quiet / high_speed"]
    QSTAIR["QUAD_STAIR_CLIMB<br/>连续楼梯技能"]
    QLEASH["QUAD_LEASH_FOLLOW<br/>牵绳随行 Bundle"]
    QS <--> |"POSE_TRAJECTORY"| QSI
    QS <--> |"POSE_TRAJECTORY"| QLD
    QS --> |"RAMPED_HANDOFF"| QLOC
    QLOC --> |"GATED_HANDOFF"| QS
    QLOC --> |"GATED + RAMPED"| QSTAIR
    QSTAIR --> |"稳定踏步/平地后 GATED"| QLOC
    QLOC <--> |"张力输入/速度权重渐变"| QLEASH
  end

  subgraph MORPH["跨形态过渡（独立策略，不插值）"]
    Q2B["Q2B_TRANSITION<br/>专用过渡策略"]
    B2Q["B2Q_TRANSITION<br/>专用过渡策略"]
  end

  subgraph BIPED["双轮足形态"]
    BLOC["BIPED_LOCOMOTION<br/>零速=平衡保持；非零=移动"]
    BHAND["BIPED_HAND_GUIDED<br/>牵手随行 Bundle"]
    BLOC <--> |"GATED + RAMPED"| BHAND
  end

  subgraph ONESHOT["一次性动作与示教"]
    MOT["MOTION_PLAYBACK<br/>挥手/握手/比心/撒娇"]
    VIS["VISUAL_MIMIC<br/>视觉模仿（P2）"]
    TEACH["TEACH_DRAG<br/>零力矩示教（P2）"]
  end

  subgraph OVERLAYS["安全/配件 Overlay"]
    UCOMP["BIPED_UPPER_COMPLIANCE<br/>上肢柔顺保护"]
    FCOMP["BIPED_FRONTLIMB_COMPLIANCE<br/>防滑罩前肢柔顺"]
  end

  SAFE["SAFETY_OVERRIDE<br/>受控停车 / 高阻尼保持"]
  VM --> QLOC
  VM --> BLOC
  PER --> QLOC

  QLOC --> |"停稳 + DEDICATED_TRANSITION"| Q2B
  QS --> |"准入通过 + DEDICATED_TRANSITION"| Q2B
  Q2B --> |"落位稳定 + RAMP"| BLOC
  BLOC --> |"零速平衡 + DEDICATED_TRANSITION"| B2Q
  B2Q --> |"落位稳定 + RAMP"| QS

  QS -.-> |"静止动作 Overlay"| MOT
  BLOC -.-> |"零速上肢动作 Overlay"| MOT
  MOT -.-> |"结束/允许打断后回位"| QS
  MOT -.-> |"结束/允许打断后回位"| BLOC
  BLOC -.-> |"上肢视觉跟踪"| VIS
  VIS -.-> |"停止并回位"| BLOC
  QS -.-> |"静止且非充电"| TEACH
  BLOC -.-> |"零速且稳定"| TEACH
  TEACH -.-> |"恢复增益/回位"| QS
  TEACH -.-> |"恢复增益/回位"| BLOC
  BLOC -.-> |"静止近人交互"| UCOMP
  BLOC -.-> |"附件识别+锁轮确认"| FCOMP

  SAF ==>|"最高优先级旁路"| SAFE
  PER -->|"悬崖/危险事件"| SAFE
  ANY["任意运行 Action"] -->|"故障/急停/失稳"| SAFE

  QSI -.-> |"先回站姿，再请求"| QS
  QLD -.-> |"先回站姿，再请求"| QS

  SAFE --> |"人工确认+自检+当前形态可稳定"| QS
  SAFE --> |"人工确认+自检+双轮仍可稳定"| BLOC
```

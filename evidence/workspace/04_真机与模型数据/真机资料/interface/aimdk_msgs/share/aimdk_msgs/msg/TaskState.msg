# -----------------------------------------------------------------------------------
# 长任务状态
# -----------------------------------------------------------------------------------

# 正在执行的长任务类型
int32 task_type

int32 TASK_UNKNOWN           = 0
int32 TASK_FOLLOW            = 1  # 跟随
int32 TASK_GRRO              = 2  # 陀螺仪
int32 TASK_RECORD_CUS_MOTION = 3  # 动作示教-录制
int32 TASK_PLAY_CUS_MOTION   = 4  # 动作示教-播放
int32 TASK_ARRANGE           = 5  # 编排任务
int32 TASK_BUILD_MAP         = 6  # 建图
int32 TASK_LOCALIZATION      = 7  # 定位
int32 TASK_RESERVED_SEAT     = 8  # 寻找专座
int32 TASK_ONE_SHOT          = 9  # 环绕运镜
int32 TASK_HITCHCOCK         = 10 # 希区柯克运镜
int32 TASK_GRAPH_FLOW        = 11 # 图编程
int32 TASK_LING_CRAFT        = 12 # 灵创
int32 TASK_NAVIGATION        = 13 # 导航
int32 TASK_START_UP          = 14 # 开机
int32 TASK_SHUTDOWN          = 15 # 关机
int32 TASK_MOVE              = 16 # 移动
int32 TASK_GROUP_PHOTO       = 17 # 合照

int32 task_stage

int32 STAGE_UNKNOWN  = 0
int32 STAGE_STARTING = 1
int32 STAGE_RUNNING  = 2
int32 STAGE_STOPING  = 3

TokenCommon token
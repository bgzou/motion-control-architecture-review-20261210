# -----------------------------------------------------------------------------------
# 发布Insta360长任务状态
# 发布到 /insta360/task_state
# -----------------------------------------------------------------------------------

# task_mode 枚举
## 空任务模式
int32 TASK_MODE_NONE                                = 0
## 合照模式
int32 TASK_MODE_GROUP_PHOTO                         = 1

# 当前任务模式
int32 task_mode

# task_state 枚举
## 空闲状态，无任务正在执行
int32 TASK_STATE_IDLE                               = 0
## 任务完成
int32 TASK_STATE_FINISHED                           = 1
## 任务失败
int32 TASK_STATE_FAILED                             = 2

# task_state 枚举
## 合照任务正在初始化
int32 TASK_STATE_GROUP_PHOTO_INITIALIZING           = 100
## 正在搜索人像
int32 TASK_STATE_GROUP_PHOTO_SEARCHING              = 101
## 正在调整摄像头焦距等
int32 TASK_STATE_GROUP_PHOTO_ADJUSTING              = 102
## 正在移动机器人
int32 TASK_STATE_GROUP_PHOTO_MOVING                 = 103
## 合照正在拍摄
int32 TASK_STATE_GROUP_PHOTO_SHOOTING               = 104

# 当前任务状态
int32 task_state

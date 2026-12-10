# =============================================================================
# IntelligentMotionTaskState.msg
# 智能运动任务状态反馈消息
# =============================================================================

# 算法层分配的任务ID
uint64 task_id

# 动作类型
uint8 action_type

# 任务执行状态
bool task_running         # 是否正在执行
bool task_finished        # 动作是否全部完成
bool task_failed          # 是否异常终止

# 智能环绕运镜系列动作枚举
# 1：短距离后退2.5m，适配前期机位拉开
uint8 ACTION_ORBIT_BACKWARD_MOVE = 1
# 2：2m半径完整圆周环绕运镜
uint8 ACTION_ORBIT_CIRCLE = 2
# 3：长距离直线后退6m，远距离机位拉开
uint8 ACTION_ORBIT_BACKWARD_LINEAR = 3


# 任务控制指令枚举
uint8 TASK_CTRL_START = 0    # 启动/继续执行目标动作
uint8 TASK_CTRL_STOP = 1     # 立即停止当前运动任务（急停减速停机）

# 动作类型，指定要执行的环绕运镜动作
uint8 action_type
# 任务启停控制指令
uint8 task_ctrl
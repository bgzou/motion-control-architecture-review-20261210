
# 响应：立即响应，不等待动作执行

CommonResponse header

# 返回结果
bool success       # true=任务已存入算法队列开始执行
uint64 task_id     # 返回分配的任务ID，用于后续反馈状态
                   # 例如高32位：系统启动时间戳(秒) | 低32位：进程内自增计数器

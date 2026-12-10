# 是否处于录制状态
bool is_recording

# 录制结束原因
uint8 stop_reason

# 未知原因
uint8 STOP_REASON_UNKNOW = 0

# 用户正常触发停止
uint8 STOP_REASON_NORMAL = 1

# 超过最长录制时间
uint8 STOP_REASON_TIMEOUT = 2

# 系统空间不足
uint8 STOP_REASON_NOSPACE = 3

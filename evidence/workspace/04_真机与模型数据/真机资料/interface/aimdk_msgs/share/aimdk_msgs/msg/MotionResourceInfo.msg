
# -----------------------------------------------------------------------------------
# 用户自定义动作的信息
# -----------------------------------------------------------------------------------

uint32 resource_type

uint32 RESOURCE_TYPE_UNKNOWN    = 0
uint32 RESOURCE_TYPE_LINGCHUANG = 1
uint32 RESOURCE_TYPE_TEACH      = 2

# 资源创建时的时间戳
int64 timestamp

# 资源标识
string resource_key

# 资源路径
string resource_path

# 持续时间
int32 duration

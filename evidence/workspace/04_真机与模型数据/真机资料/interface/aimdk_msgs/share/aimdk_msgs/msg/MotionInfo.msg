# -----------------------------------------------------------------------------------
# 一个动作的信息
# -----------------------------------------------------------------------------------

# 动作名称
string motion_name

# 动作 id，App 点击执行时传给 InteractWithId.interaction_id
uint32 motion_id

# App 多语言资源 id，由 App 定义，task_engine 只透传
uint32 motion_name_code

# App 业务入口/动作库类型，0=ALL，1=APP
uint32 motion_type

# 动作列表分类，Q: ANIMATION/MIMIC，T: BIPEDAL/QUADRUPEDAL
uint32[] motion_list_type

# App 点击执行时传给 InteractWithId.type
uint32 action_type

# 可执行的运动模式；空数组表示不限制
# 值复用 SetMode：0=室内，1=室外，2=超能/极限
uint8[] motion_modes

# 动作执行过程中是否允许被其他动作打断
bool interruptible

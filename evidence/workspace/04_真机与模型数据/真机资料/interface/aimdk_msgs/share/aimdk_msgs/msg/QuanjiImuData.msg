# Topic: /quanji/imu

uint32 timestamp_ms     # 时间戳 (ms)
uint8 flag              # 量程标志 [1:0]=加速度量程 [6:4]=陀螺仪量程
int16 acc_x             # 加速度 X 轴 (原始值，需乘系数)
int16 acc_y             # 加速度 Y 轴 (原始值)
int16 acc_z             # 加速度 Z 轴 (原始值)
int16 gyro_x            # 陀螺仪 X 轴 (原始值，需乘系数)
int16 gyro_y            # 陀螺仪 Y 轴 (原始值)
int16 gyro_z            # 陀螺仪 Z 轴 (原始值)

# 姿态四元数（归一化浮点数；无四元数报文时为默认 1,0,0,0）
float32 qw
float32 qx
float32 qy
float32 qz

# 加速度计量程换算 (flag bit[1:0]):
#   0x00: ±2g  (f=0.061),  0x01: ±16g (f=0.488)
#   0x02: ±4g  (f=0.122),  0x03: ±8g  (f=0.244)
#   实际值(mg) = acc_raw * f
#
# 陀螺仪量程换算 (flag bit[6:4]):
#   0x00: ±125°/s  (f=4.375),  0x01: ±250°/s  (f=8.75)
#   0x02: ±500°/s  (f=17.5),  0x03: ±1000°/s (f=35)
#   0x04: ±2000°/s (f=70)
#   实际值(°/s) = gyro_raw * f / 1000

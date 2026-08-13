# 雷达感知工程说明

## 数据流

`lidar_perception_cpp` 不直接访问 N10 串口，而是订阅厂商驱动发布的标准 `/scan`
（`sensor_msgs/LaserScan`）。这样设备驱动、几何感知和控制层彼此解耦，符合 ROS 2 按包拆分、
用话题组合节点的开发方式。

```text
N10 USB-A -> lslidar_driver -> /scan
                              |-> platform_object_detector -> /lidar/objects
                              `-> recovery_wall_detector   -> /lidar/platform_state
                                                          -> /lidar/recovery/*
```

## 公共几何层

- `scan_utils`：按 `range_min/range_max` 和应用量程过滤非有限/越界射线，将极坐标转换成
  `base_link` 平面点；聚类阈值随距离和角分辨率自适应，并支持少量缺失射线与 360 度首尾合并。
- `geometry_utils`：用 PCA/TLS 拟合直线，计算质心、最近距离、方位角、切向宽度、径向深度、
  主/次轴与线性度；墙体候选使用递归分裂再拟合。

## 台上目标节点

`platform_object_detector` 只在确认机器人位于平台上时发布目标。每个连续点簇先提取几何特征，
再排除过小点簇以及长度/线性度符合墙体的点簇。输出 `LidarClusterArray` 中的字段为：

| 字段 | 含义 | 单位 |
| --- | --- | --- |
| `id` | 本帧按扫描处理顺序生成的临时编号，不是跨帧跟踪 ID | - |
| `x`, `y` | 点簇质心在 `base_link` 中的位置 | m |
| `distance` | 质心到机器人原点的距离 | m |
| `angle` | 质心方位角，左侧为正 | rad |
| `width` | 视线切向投影宽度 | m |
| `point_count` | 有效激光点数量 | - |

Header 时间戳继承输入 `/scan`；节点应用 `lidar_x_offset`、`lidar_y_offset`、
`lidar_yaw_offset` 后将 `frame_id` 标为 `base_link`。这里输出的是非墙体几何目标，不包含目标类别。

## 台下回场节点

`recovery_wall_detector` 对连续扫描段进行 Split-and-Merge/TLS 拟合，再按最短长度、RMS 残差、
线性度和方向容差筛出外墙。节点依据当前最近墙法向建立前方，并结合左右/前后墙距离和验证
3.8 m 正方形场地；平台按 2.4 m 正方形居中计算，单侧边带为 `(3.8 - 2.4) / 2 = 0.7 m`。

主要输出：

- `/lidar/platform_state`：带 3 帧滞回确认的平台内/外状态；未知时不发布。
- `/lidar/recovery/wall_valid`：当前外墙组合是否满足几何约束。
- `/lidar/recovery/wall_distances`：`x/y/z` 分别为前/左/右墙距离，单位 m。
- `/lidar/recovery/wall_angle_error`：车体相对目标墙法向的角误差，单位 rad，左偏为正。
- `/lidar/recovery/rotation_safe`：机器人旋转包络不会碰外墙或平台时为真。
- `/lidar/recovery/backup_position_valid`：处于台下、角度对齐且左右余量足够时为真。

这些布尔量只是几何安全条件，不能替代底盘贴地传感器、急停和电机侧限幅。

## 启动与标定

```bash
source /opt/ros/kilted/setup.bash
source ~/ComputerSensor/install/setup.bash
ros2 launch lidar_perception_cpp lidar_perception.launch.py
```

参数集中在 `src/lidar_perception_cpp/config/lidar.yaml`。当前雷达安装偏移为占位值 0；连接真实控制前
必须实测雷达光学中心相对机器人几何中心的 x/y/yaw，并复核机器人外廓尺寸和比赛场地公差。

## 本轮验证边界

2026-08-14 的 Release 构建与 ROS 图注册成功。车载雷达随车辆不在现场，当前连接的是同型号同
规格替代雷达。它可以验证真实 USB 数据链、消息、QoS、坐标系和算法运行，但雷达不在最终车体
安装位姿，周围也不是比赛场地，因此不等于装车标定或回场安全验收。车辆回来后必须用车载雷达
采集实物数据，复核安装偏移、聚类阈值、墙体残差、平台滞回阈值及最坏情况下的停止距离。

替代雷达台架实测 `/scan` 平均 9.99 Hz，目标节点成功发布带 `base_link` Header 的点簇；普通室内
环境不满足 3.8 m 比赛场地组合，故 `wall_valid=false`、`rotation_safe=false`、
`backup_position_valid=false`。这是预期的保守输出，不应据此调整阈值。运行时新增感知容器约
1.0% CPU，雷达驱动约 2.4%；与视觉和 STM32 串口桥同时运行正常。目标点簇台架检查使用隔离
`/review` 话题并临时设置 `require_platform_state=false`；正式配置仍为 true，未知/台下状态不会
向控制链提供台上目标。

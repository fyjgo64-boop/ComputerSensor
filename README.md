# ComputerSensor

Raspberry Pi 5 传感器工作区：ROS 2 Kilted、OpenCV 4.10.0、AprilTag
TAG36H11、STM32 Linux POSIX 串口和镭神 N10 USB 雷达。所有项目节点均为 C++17，使用
`ament_cmake`、`package.xml`、`rosdep`、`colcon`、参数文件和 ROS 2 launch。

## 已实现

- `usb_camera_cpp`：通过 OpenCV 4.10/V4L2 采集 USB 摄像头，发布标准 `Image` 与
  标定后的 `CameraInfo`。
- `apriltag_detector_cpp`：订阅 `sensor_msgs/Image` 与 `CameraInfo`，使用 OpenCV
  `ArucoDetector` 和 `DICT_APRILTAG_36h11`，筛选 ID 0/1/2，发布角点、ID、相机光学坐标系下的
  位姿、重投影误差、Tag 中心、画面中心及二者像素偏差；标注图同步显示这些中心结果。
- `linux_serial_bridge_cpp`：Linux `termios` + `poll` 双向串口桥，只连接 STM32，默认使用
  Pi 5 RP1 UART0 `/dev/ttyAMA0`（GPIO14 TX、GPIO15 RX）。
- `Lslidar_ROS2_driver`：通过 `lslidar_n10.repos` 固定厂商 `N10_V1.0` 的完整提交，在 Pi
  上导入后做可重复的 Kilted/C++17 构建兼容调整；N10 走 USB-A，宿主使用稳定
  `/dev/serial/by-id` 路径，容器内统一映射为 `/dev/lslidar_n10`。
- `lidar_monitor_cpp`：订阅标准 `sensor_msgs/LaserScan`，检查数据新鲜度、有效射线数和最近距离。
- `lidar_perception_cpp`：将 `/scan` 转换到机器人平面坐标；台上使用自适应跳变聚类和 PCA
  排除长直墙，发布非墙体几何目标；台下使用 Split-and-Merge/TLS 拟合外墙，结合 3.8 m 场地、
  2.4 m 平台和机器人包络，发布平台状态、墙距、对墙角误差、旋转安全和倒车登台位置有效性。
- `perception_decision_cpp`：将 Tag36h11 ID 0/1/2 与雷达几何聚类按方位关联，同时出现多个可推
  箱子时严格按雷达实测距离选择最近者；以 50 Hz 发布安全失效的 `TargetInfo`，正式接入串口编码器。
- `computer_sensor_interfaces`：项目消息接口。
- `computer_sensor_bringup`：统一 XML launch 和 YAML 参数。

N10 与 STM32 是两个完全独立的设备：N10 的官方驱动直接独占 USB 串口，STM32 串口桥直接独占
`/dev/ttyAMA0`，两者禁止配置为同一个设备。厂商源码是 GPLv3，保持为独立 Git checkout，
不复制进本仓库历史。

## Pi 5 串口特别说明

Pi 5 的外设由 RP1 I/O 控制器管理。Pi 5 的主串口是专用调试排针 UART10，通常由
`/dev/serial0 -> /dev/ttyAMA10` 指向；它不是 40 针排针 GPIO14/15。GPIO14/15 应加载
Pi 5 专用 overlay `uart0-pi5`，并使用 `/dev/ttyAMA0`。

专用 UART10 的 Linux console 可以与 RP1 UART0 并存，脚本不会误删它。但 EEPROM
`BOOT_UART=1` 会在 Linux 前向 GPIO14/15 发启动调试字节；若外设把任意字节当命令，必须先评估并
按 Raspberry Pi 官方 EEPROM 流程关闭该选项。

接线只能使用 3.3 V TTL：Pi pin 8/GPIO14 TX 接外设 RX，pin 10/GPIO15 RX 接外设 TX，
并连接 GND。不得把 5 V UART 直接接入。

在树莓派主机执行：

```bash
cd ~/ComputerSensor
./scripts/preflight.sh
./scripts/configure_pi5_gpio_uart.sh
sudo reboot
cd ~/ComputerSensor
./scripts/verify_pi5_gpio_uart.sh
```

N10 接入 USB-A 后识别稳定路径；若设备没有 `by-id` 才安装自定义别名：

```bash
./scripts/inspect_lslidar_usb.sh
# 本机实测为 ttyACM0，自带 by-id，因此无需自定义 udev 规则。
ls -l /dev/serial/by-id/
```

## Raspberry Pi OS 64 位安装（官方推荐的容器路线）

ROS 官方针对 Raspberry Pi OS 的 Kilted 指南推荐使用 64 位系统并运行官方 Ubuntu
容器；不要把 Ubuntu Noble 的 ROS deb 仓库直接混入 Raspberry Pi OS/Debian。

```bash
cd ~/ComputerSensor
./scripts/install_docker_debian.sh
# 若刚把用户加入 docker 组，先注销并重新登录；也可暂时在下列命令前加 sudo。
docker compose build
./scripts/run_docker.sh
```

容器使用官方 `ros:kilted-ros-base-noble` arm64 基础镜像，并从 OpenCV 官方仓库固定
`4.10.0` 标签构建最小模块集。容器临时启用 `privileged` 以访问相机和 UART；部署稳定后应
进一步收紧容器权限。`compose.yaml` 已明确映射 STM32 与 N10 两个字符设备；启动脚本会把
宿主机串口和相机设备的组 ID 补进容器，工作区文件仍由当前用户拥有。

## 开发与运行

容器或原生 Ubuntu 24.04/Kilted 环境内：

```bash
source /opt/ros/kilted/setup.bash
./scripts/import_lslidar_n10.sh
./scripts/build_workspace.sh
source install/setup.bash
ros2 launch computer_sensor_bringup sensors.launch.xml
```

按硬件修改 `src/computer_sensor_bringup/config/sensors.yaml`，尤其是实际 tag 外边长
`tag_size`（米）、相机话题、相机标定、串口波特率。节点必须收到有效 `CameraInfo` 才发布可信
位姿；未标定时仍发布 ID 和像素角点。

本项目 Tag36h11 0/1/2 的实体黑边外边长为 `120 mm`，因此 `tag_size=0.12` 米；这不是
120×120 像素。图像坐标定义为右方 `+x`、下方 `+y`，标注中的
`d=(tag_center-image_center)`，单位为像素。

视觉链路采用 V4L2 单帧缓冲、ROS 2 Best Effort/KeepLast(1) 和 15 Hz 检测上限，处理不过来时
直接丢弃旧图而不累计延迟；视觉进程固定在 CPU0/1，为 N10、串口和系统界面预留 CPU2/3。

常用验证：

```bash
ros2 topic list
ros2 topic echo /apriltag/detections
ros2 topic hz /apriltag/detections
ros2 topic hz /scan
ros2 topic echo /serial/rx
```

PiOS 主机不直接安装 ROS 2 Kilted。新开树莓派终端后，`ros2` 是
`scripts/ros2_in_container.sh` 的 shell 函数代理，会进入正在运行的
`computer-sensor-fusion`；若完整栈未运行，则使用临时 Kilted CLI 容器。因此不要在主机
`.bashrc` 中 source 不完整的 `~/ros2_kilted/install/setup.bash`。可直接检查：

```bash
type ros2
ros2 topic info /scan --verbose
ros2 topic hz /scan
```

在树莓派本地桌面同时启动 RViz2 和 OpenCV 4.10 原生 C++ 摄像头窗口：

```bash
cd ~/ComputerSensor
DISPLAY=:0 XAUTHORITY="$HOME/.Xauthority" ./scripts/start_desktop_visualization.sh
```

两个窗口分别运行在 `computer-sensor-rviz` 与 `computer-sensor-opencv-viewer` 容器中；
OpenCV 窗口按 `q` 退出。该查看器独占 `/dev/video0`，不要与 `usb_camera_cpp` 同时打开同一设备。

只启动摄像头、Tag36h11 0/1/2 检测和标注画面：

```bash
cd ~/ComputerSensor
DISPLAY=:0 XAUTHORITY="$HOME/.Xauthority" ./scripts/start_apriltag_view.sh
```

若画面同时出现多个可推动的 0/1/2 Tag，`/apriltag/detections.selected_id` 明确给出首推目标，
且 `detections[0]` 固定为该目标。相机完成标定时按 PnP 三维距离由近到远排序；未标定时只能利用
相同 120 mm Tag 的图像面积作近似，面积大的优先，此时 `selection_uses_pose=false`。标注窗口用
`PUSH FIRST` 标出首选箱子。

只启动 N10 雷达节点和已配置 `/scan` 的 RViz2：

```bash
cd ~/ComputerSensor
DISPLAY=:0 XAUTHORITY="$HOME/.Xauthority" ./scripts/start_lidar_rviz.sh
```

若 `computer-sensor-fusion` 已运行，该命令只启动 RViz2，复用现有 `/scan`，不会争用 N10；
否则才使用专用 `lidar.launch.xml` 启动一套 N10 驱动。RViz 固定坐标系为 `laser_link`，使用
Best Effort QoS 显示 `/scan`，并映射 Pi 5 DRM 设备以使用图形加速。

N10 已发布 `/scan` 后启动新增雷达感知：

```bash
source /opt/ros/kilted/setup.bash
source ~/ComputerSensor/install/setup.bash
ros2 launch lidar_perception_cpp lidar_perception.launch.py
```

关键输出为 `/lidar/objects`、`/lidar/platform_state` 和 `/lidar/recovery/*`。`LidarCluster` 的
`x/y/distance/width` 单位为米，`angle` 单位为弧度；数组 Header 继承输入 `/scan` 的时间戳，
坐标系为应用静态安装偏移后的 `base_link`。`lidar_x/y/yaw_offset` 目前仍为 0，正式控制前必须按安装位置测量并写入
`src/lidar_perception_cpp/config/lidar.yaml`。

启动 GPIO14/15 RP1 UART0 到 STM32G474 USART3 的 ROS 2 通信：

```bash
cd ~/ComputerSensor
./scripts/start_stm32_link.sh
docker exec computer-sensor-stm32-link bash -lc \
  'source /opt/ros/kilted/setup.bash; source .cache/stm32_link_install/setup.bash; \
   ros2 topic echo /perception/target_info --once; ros2 topic hz /serial/tx'
```

默认由正式融合节点按 50 Hz 发布 `TargetInfo`，编码器生成唯一的 12 字节 `TARGET_INFO` 并交给
Linux 串口桥；无匹配或任一传感器超时会发送 `TARGET_NONE`，不沿用旧目标。仅台架测试时使用
`USE_TARGET_SIMULATOR=1 ./scripts/start_stm32_link.sh`。详见
[`docs/PERCEPTION_DECISION.md`](docs/PERCEPTION_DECISION.md) 和
[`docs/TARGET_INFO_PROTOCOL.md`](docs/TARGET_INFO_PROTOCOL.md)。

装车正式运行（相机、N10、雷达感知、融合决策、串口一次启动）：

```bash
cd ~/ComputerSensor
./scripts/start_sensor_fusion.sh
docker logs -f computer-sensor-fusion
```

脚本会先唯一识别 N10，并拒绝 STM32 与 N10 指向同一字符设备；正式模式不会启动目标模拟器。

树莓派桌面同时启动全部正式节点、AprilTag 标注画面和雷达 RViz2：

```bash
cd ~/ComputerSensor
./scripts/start_all_desktop.sh
```

该命令仍只有一个相机采集节点和一个 N10 驱动；两个窗口只是同一正式感知图中的显示端。

厂商 `N10_V1.0` 分支只声明在 Ubuntu 20.04/ROS 2 Foxy 测试过；本项目对 Kilted 的兼容性
必须以 Pi 上实际 `colcon build` 和 `/scan` 数据验收为准，不把源码审查等同于实机验证。

## Git 流程

```bash
git switch -c codex/feature-name
git status --short
git diff --check
./scripts/build_workspace.sh
git add <明确的文件>
git commit -m "feat: describe the change"
```

`build/`、`install/`、`log/` 不进入 Git。新增/删除/修改都必须同步更新
`CHANGELOG.md` 与 `docs/DIRECTORY_TREE.md`。

## 文档

- [官方依据](docs/OFFICIAL_SOURCES.md)
- [实机操作与验收](docs/DEPLOYMENT.md)
- [目录清单](docs/DIRECTORY_TREE.md)
- [逐项变更](CHANGELOG.md)

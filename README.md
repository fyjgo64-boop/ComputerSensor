# ComputerSensor

Raspberry Pi 5 传感器工作区：ROS 2 Kilted、OpenCV 4.10.0、AprilTag
TAG36H11、Linux POSIX 串口和雷达 `LaserScan` 接口。所有运行节点均为 C++17，使用
`ament_cmake`、`package.xml`、`rosdep`、`colcon`、参数文件和 ROS 2 launch。

## 已实现

- `apriltag_detector_cpp`：订阅 `sensor_msgs/Image` 与 `CameraInfo`，使用 OpenCV
  `ArucoDetector` 和 `DICT_APRILTAG_36h11`，发布角点、ID、相机光学坐标系下的位姿和重投影误差。
- `linux_serial_bridge_cpp`：Linux `termios` + `poll` 双向串口桥，默认连接 Pi 5
  RP1 UART0 `/dev/ttyAMA0`（GPIO14 TX、GPIO15 RX）。
- `lidar_monitor_cpp`：订阅标准 `sensor_msgs/LaserScan`，检查数据新鲜度、有效射线数和最近距离。
- `computer_sensor_interfaces`：项目消息接口。
- `computer_sensor_bringup`：统一 XML launch 和 YAML 参数。

雷达的厂商协议/驱动不能在型号未知时臆造。真实驱动应发布 `/scan`；本工程已准备标准接口和
串口原始字节通道。提供雷达的品牌、型号、波特率和协议文档后，再增加独立 C++ 驱动包。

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
在 `compose.yaml` 改成精确的 `devices:` 映射。启动脚本会把宿主机串口和相机设备的组 ID
补进容器，工作区文件仍由当前用户拥有。

## 开发与运行

容器或原生 Ubuntu 24.04/Kilted 环境内：

```bash
source /opt/ros/kilted/setup.bash
./scripts/build_workspace.sh
source install/setup.bash
ros2 launch computer_sensor_bringup sensors.launch.xml
```

按硬件修改 `src/computer_sensor_bringup/config/sensors.yaml`，尤其是实际 tag 外边长
`tag_size`（米）、相机话题、相机标定、串口波特率。节点必须收到有效 `CameraInfo` 才发布可信
位姿；未标定时仍发布 ID 和像素角点。

常用验证：

```bash
ros2 topic list
ros2 topic echo /apriltag/detections
ros2 topic hz /apriltag/detections
ros2 topic hz /scan
ros2 topic echo /serial/rx
```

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

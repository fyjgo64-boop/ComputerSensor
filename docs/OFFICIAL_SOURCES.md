# 官方依据与设计决策

核验日期：2026-08-12。仅以下游官方文档和官方源码为事实依据。

## ROS 2 Kilted

- [Kilted 安装总览](https://docs.ros.org/en/ros2_documentation/kilted/Installation.html)：Kilted
  二进制支持 Ubuntu 24.04 amd64/aarch64；不支持的平台需要源码或容器方案。
- [REP-2000 Kilted 目标平台](https://www.ros.org/reps/rep-2000.html)：Ubuntu Noble arm64
  是 Tier 1；Debian Bookworm arm64 是 Tier 3 源码平台；Kilted 最低 C++17。
- [ROS 2 on Raspberry Pi](https://docs.ros.org/en/ros2_documentation/kilted/How-To-Guides/Installing-on-Raspberry-Pi.html)：
  最简单的 Tier 1 路线是 Pi 上安装 64 位 Ubuntu；对于 64 位 Raspberry Pi OS，官方给出的
  路线是官方 ROS 2 Docker 容器。
- [ROS 2 构建系统](https://docs.ros.org/en/kilted/Concepts/Advanced/About-Build-System.html)：
  ROS 2 C++ 包采用 CMake/ament，包含 `package.xml`，多包工作区由 `colcon` 构建。
- [rosdep](https://docs.ros.org/en/kilted/Tutorials/Intermediate/Rosdep.html)：标准工作区依赖解析命令是
  `rosdep install --from-paths src --ignore-src`。
- [SensorDataQoS](https://docs.ros.org/en/kilted/p/rclcpp/generated/classrclcpp_1_1SensorDataQoS.html)：
  传感器 QoS 为 keep-last 5、best-effort、volatile。
- [Image](https://docs.ros.org/en/kilted/p/sensor_msgs/msg/Image.html)：图像 frame 是相机光学坐标系，
  x 向右、y 向下、z 指向图像平面内。
- [LaserScan](https://docs.ros.org/en/kilted/p/sensor_msgs/msg/LaserScan.html)：平面激光扫描标准字段和
  坐标约定。

## OpenCV 4.10.0 / AprilTag

- [OpenCV 4.10.0 官方变更记录](https://github.com/opencv/opencv/wiki/OpenCV-Change-Logs-v2.2%E2%80%90v4.10)：
  4.10.0 于 2024-06 发布。
- [4.10.0 ArucoDetector 官方头文件](https://raw.githubusercontent.com/opencv/opencv/4.10.0/modules/objdetect/include/opencv2/objdetect/aruco_detector.hpp)：
  `ArucoDetector::detectMarkers` 返回顺时针四角和 ID；`CORNER_REFINE_APRILTAG` 使用
  AprilTag 2 角点方法。
- [4.10.0 字典官方头文件](https://raw.githubusercontent.com/opencv/opencv/4.10.0/modules/objdetect/include/opencv2/objdetect/aruco_dictionary.hpp)：
  `DICT_APRILTAG_36h11` 是 6x6、最小汉明距离 11、587 个码的预定义字典。

工程在 CMake 中使用 `find_package(OpenCV 4.10.0 EXACT ...)`，避免“安装了 OpenCV 4.x”却
实际链接其他小版本。

## Raspberry Pi 5 / RP1 UART

- [Raspberry Pi UART 官方配置](https://www.raspberrypi.com/documentation/configuration/computers/raspberry-pi.html#configure-uarts)：
  Pi 5 有 UART0-UART4 五个 PL011 且默认关闭；Pi 5 主 UART 是专用调试排针 UART10；
  `/dev/serial0` 通常指向 `/dev/ttyAMA10`。全部 UART 是 3.3 V。
- [官方 overlay README](https://raw.githubusercontent.com/raspberrypi/firmware/master/boot/overlays/README)：
  `uart0-pi5` 明确用于 Pi 5，在 GPIO14-15 启用 UART0。
- [RP1 官方数据表](https://datasheets.raspberrypi.com/rp1/rp1-peripherals.pdf)：GPIO14/15 的
  ALT4 分别是 `UART0_TX`/`UART0_RX`；RP1 提供五个 UART。
- [RP1 官方介绍](https://www.raspberrypi.com/documentation/computers/io-controllers.html)：RP1 是
  Raspberry Pi 自研 I/O 控制器，管理 GPIO、USB、以太网等外设。

因此本工程用 `dtoverlay=uart0-pi5` + `/dev/ttyAMA0`，而非 Pi 5 的 `/dev/serial0`。

## Linux 串口

串口实现直接使用 Linux/POSIX C 库接口：`open(2)`、`termios(3)`、`poll(2)`、`read(2)`、
`write(2)`。资源由 C++ RAII 封装，节点退出时关闭文件描述符。仅支持 Linux 标准波特率；不支持的
任意波特率会在启动时明确报错，不静默降级。

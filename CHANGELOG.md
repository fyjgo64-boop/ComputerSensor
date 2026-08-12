# Changelog

所有从 2026-08-12 开始的新变动均记录在此。格式参考 Keep a Changelog，版本遵循语义化版本。

## [Unreleased]

### Added

- 新建独立 `ComputerSensor` Git 仓库与标准 ROS 2 `src/build/install/log` 工作区约定。
- 新增 `computer_sensor_interfaces`，定义 AprilTag 单体和数组消息。
- 新增纯 C++17 `apriltag_detector_cpp`：OpenCV 4.10.0、TAG36H11、AprilTag 角点优化、
  IPPE square 位姿估计、重投影误差和标注图像。
- 新增纯 C++17 `linux_serial_bridge_cpp`：Linux `termios`、非阻塞文件描述符、`poll`、
  双向原始字节 ROS 2 话题和可配置串口格式。
- 新增纯 C++17 `lidar_monitor_cpp`，处理标准 `sensor_msgs/LaserScan`。
- 新增 `computer_sensor_bringup` 的 XML launch 和集中 YAML 参数。
- 新增 Raspberry Pi OS 64 位 + 官方 ROS 2 Kilted Docker 构建路线。
- 新增 OpenCV 4.10.0 官方标签源码的固定版本 Docker 构建。
- 新增 Pi 5 RP1 GPIO14/15 `uart0-pi5` 配置、备份和验证脚本，默认设备 `/dev/ttyAMA0`。
- 新增官方来源、部署验收、目录树与项目使用文档。
- 新增 Apache-2.0 许可证和可审计运行环境版本快照脚本。
- 容器以宿主用户写入工作区，并映射串口/相机设备组权限，避免 root 所属构建产物。

### Safety

- 明确禁止将 5 V UART 直连 Pi 5 3.3 V GPIO。
- 阻止在非 arm64、非 Pi 5 或未知 OS 上盲目应用安装/串口配置。
- 不修改父仓库已有 STM32 文件、视频和未提交更改。

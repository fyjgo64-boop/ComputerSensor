# 目录清单

```text
ComputerSensor/
├── .git/                              # 独立 Git 元数据
├── .gitattributes                     # Linux 脚本/源码 LF 约束
├── .gitignore                         # 忽略 colcon 产物
├── CHANGELOG.md                       # 从 2026-08-12 起逐项变更
├── Dockerfile                         # Kilted + OpenCV 4.10.0 arm64 环境
├── LICENSE                            # Apache-2.0
├── README.md                          # 项目入口
├── compose.yaml                       # Pi OS 容器运行配置
├── docs/
│   ├── DEPLOYMENT.md                  # Pi 5 实机步骤与验收
│   ├── DIRECTORY_TREE.md              # 本文件
│   └── OFFICIAL_SOURCES.md            # 官方事实依据
├── scripts/
│   ├── build_workspace.sh             # rosdep/colcon build/test
│   ├── capture_versions.sh            # 运行环境版本快照
│   ├── configure_pi5_gpio_uart.sh      # GPIO14/15 RP1 UART0 配置
│   ├── install_docker_debian.sh        # Docker 官方 apt 安装
│   ├── preflight.sh                    # OS/架构/设备只读探测
│   ├── run_docker.sh                   # 构建并启动传感器栈
│   └── verify_pi5_gpio_uart.sh         # 重启后 UART 验收
└── src/
    ├── apriltag_detector_cpp/
    │   ├── CMakeLists.txt
    │   ├── package.xml
    │   └── src/apriltag_detector_node.cpp
    ├── computer_sensor_bringup/
    │   ├── CMakeLists.txt
    │   ├── package.xml
    │   ├── config/sensors.yaml
    │   └── launch/sensors.launch.xml
    ├── computer_sensor_interfaces/
    │   ├── CMakeLists.txt
    │   ├── package.xml
    │   └── msg/
    │       ├── AprilTagDetection.msg
    │       └── AprilTagDetectionArray.msg
    ├── lidar_monitor_cpp/
    │   ├── CMakeLists.txt
    │   ├── package.xml
    │   └── src/lidar_monitor_node.cpp
    └── linux_serial_bridge_cpp/
        ├── CMakeLists.txt
        ├── package.xml
        └── src/linux_serial_bridge_node.cpp
```

首次 `colcon build` 会在根目录生成 `build/`、`install/`、`log/`，这些目录不受 Git 管理。

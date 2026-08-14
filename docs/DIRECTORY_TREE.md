# 目录清单

```text
ComputerSensor/
├── .git/                              # 独立 Git 元数据
├── .gitattributes                     # Linux 脚本/源码 LF 约束
├── .gitignore                         # 忽略 colcon 产物
├── CHANGELOG.md                       # 从 2026-08-12 起逐项变更
├── Dockerfile                         # Kilted + OpenCV 4.10.0 arm64 环境
├── LICENSE                            # Apache-2.0
├── lslidar_n10.repos                  # 固定官方 N10 驱动提交
├── README.md                          # 项目入口
├── compose.yaml                       # Pi OS 容器运行配置
├── config/
│   └── lslidar_n10.rviz               # /scan、laser_link 与俯视视图配置
├── docs/
│   ├── DEPLOYMENT.md                  # Pi 5 实机步骤与验收
│   ├── DEPLOYMENT_LOG.md              # 树莓派真实执行记录
│   ├── DIRECTORY_TREE.md              # 本文件
│   ├── PERCEPTION_DECISION.md          # Tag + 雷达融合决策、标定与启动
│   ├── STARTUP_STM32_LINK.md           # STM32 正式/模拟链路启动
│   ├── TARGET_INFO_PROTOCOL.md         # 12 字节串口帧与失效语义
│   └── OFFICIAL_SOURCES.md            # 官方事实依据
├── scripts/
│   ├── build_workspace.sh             # rosdep/colcon build/test
│   ├── capture_versions.sh            # 运行环境版本快照
│   ├── configure_pi5_gpio_uart.sh      # GPIO14/15 RP1 UART0 配置
│   ├── disable_stale_humble_shell.sh    # 清理失效的主机 Humble 自动加载
│   ├── install_docker_debian.sh        # Docker 官方 apt 安装
│   ├── import_lslidar_n10.sh            # 导入固定版本厂商驱动
│   ├── inspect_lslidar_usb.sh            # 读取 N10 USB 串口身份
│   ├── install_lslidar_udev_rule.sh      # 安装 /dev/lslidar_n10 别名
│   ├── patch_lslidar_kilted.sh           # Kilted/C++17 兼容调整
│   ├── preflight.sh                    # OS/架构/设备只读探测
│   ├── pull_kilted_with_temporary_proxy.sh # 仅本次拉取使用 Docker 代理
│   ├── run_docker.sh                   # 构建并启动传感器栈
│   ├── ros2_in_container.sh             # PiOS 终端到 Kilted 容器的 ros2 CLI 代理
│   ├── set_excluded_tag.sh               # 即时排除 0/1/2 中一个目标，无常驻进程
│   ├── start_lidar_rviz.sh             # 启动 N10 驱动与 /scan RViz2 画面
│   ├── start_stm32_link.sh             # 启动正式融合、编码与 ttyAMA0 串口桥
│   ├── start_sensor_fusion.sh           # 正式相机+N10+融合+STM32 一键启动
│   ├── start_desktop_visualization.sh  # 启动 RViz2 与 OpenCV 原生窗口
│   ├── start_apriltag_view.sh          # 启动 Tag36h11 0/1/2 中心偏差标注画面
│   ├── start_all_desktop.sh            # 全部正式节点 + AprilTag + RViz2
│   └── verify_pi5_gpio_uart.sh         # 重启后 UART 验收
├── tools/
│   └── opencv_native_viewer.cpp        # VideoCapture + imshow 独立 C++ 工具
└── src/
    ├── apriltag_detector_cpp/
    │   ├── CMakeLists.txt
    │   ├── package.xml
    │   ├── include/apriltag_detector_cpp/target_selection.hpp
    │   ├── src/apriltag_detector_node.cpp
    │   └── test/test_target_selection.cpp
    ├── computer_sensor_bringup/
    │   ├── CMakeLists.txt
    │   ├── package.xml
    │   ├── config/lslidar_n10.yaml
    │   ├── config/sensors.yaml
    │   ├── launch/lidar.launch.xml
    │   ├── launch/lidar_runtime.launch.xml
    │   ├── launch/stm32_link.launch.xml
    │   └── launch/sensors.launch.xml
    ├── computer_sensor_interfaces/
    │   ├── CMakeLists.txt
    │   ├── package.xml
    │   └── msg/
    │       ├── AprilTagDetection.msg
    │       ├── AprilTagDetectionArray.msg
    │       └── TargetInfo.msg
    ├── lidar_monitor_cpp/
    │   ├── CMakeLists.txt
    │   ├── package.xml
    │   └── src/lidar_monitor_node.cpp
    ├── lidar_perception_cpp/             # 台上目标聚类与台下外墙/重登几何
    │   ├── CMakeLists.txt
    │   ├── package.xml
    │   ├── config/lidar.yaml
    │   ├── launch/lidar_perception.launch.py
    │   ├── include/lidar_perception/*.hpp
    │   └── src/*.cpp
    ├── linux_serial_bridge_cpp/
    │   ├── CMakeLists.txt
    │   ├── package.xml
    │   └── src/linux_serial_bridge_node.cpp
    ├── perception_decision_cpp/         # Tag 箱 + 雷达对手、跨类别近目标及动态排除
    │   ├── CMakeLists.txt
    │   ├── package.xml
    │   ├── include/perception_decision_cpp/fusion_core.hpp
    │   ├── src/fusion_core.cpp
    │   ├── src/perception_decision_node.cpp
    │   └── test/test_fusion_core.cpp
    ├── stm32_link_cpp/                  # TARGET_INFO 模拟、编码与测试
    │   ├── CMakeLists.txt
    │   ├── package.xml
    │   ├── include/stm32_link_cpp/target_info_protocol.hpp
    │   ├── src/stm32_target_encoder_node.cpp
    │   ├── src/target_info_protocol.cpp
    │   ├── src/target_info_simulator_node.cpp
    │   └── test/test_target_info_protocol.cpp
    └── usb_camera_cpp/
        ├── CMakeLists.txt
        ├── package.xml
        └── src/usb_camera_node.cpp
```

雷达感知的数据流、消息语义和安全边界见 `docs/LIDAR_PERCEPTION.md`。

`src/lslidar_ros2_driver/` 由 `vcs import` 在树莓派构建时生成，是固定 SHA 的独立 GPLv3 Git
checkout，不进入本仓库。其可重复修改由 `scripts/patch_lslidar_kilted.sh` 记录。

首次 `colcon build` 会在根目录生成 `build/`、`install/`、`log/`，这些目录不受 Git 管理。

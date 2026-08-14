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

## 国内构建镜像

- [中科大 Ubuntu Ports 镜像说明](https://mirrors.ustc.edu.cn/help/ubuntu-ports.html)：明确覆盖
  arm64，并给出 Ubuntu 24.04 DEB822 `ubuntu.sources` 的替换方式。
- [中科大 ROS 2 镜像说明](https://mirrors.ustc.edu.cn/help/ros2.html)：镜像 ROS 2 Ubuntu 软件源，
  继续使用 ROS 官方 archive key 验签。

镜像只改变包下载入口，不改变 Ubuntu/ROS 软件包签名信任根。PiOS 宿主使用 Debian 13，不能把
Ubuntu Noble 源写入宿主；两项镜像替换仅发生在 Kilted Noble 容器镜像构建层中。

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

- [OpenCV 4.10 DetectorParameters 官方文档](https://docs.opencv.org/4.10.0/d1/dcd/structcv_1_1aruco_1_1DetectorParameters.html)：
  说明角点 refinement 方法、迭代次数和 AprilTag 四边形降采样等性能/精度参数。
- [OpenCV 4.10 `solvePnP` 官方文档](https://docs.opencv.org/4.10.0/d9/d0c/group__calib3d.html)：
  PnP 从三维目标点、二维图像点、相机内参和畸变系数估计目标相对相机的旋转与平移；本工程用
  120 mm Tag 的平移向量范数比较多个可推目标的距离。没有相机标定时不声称获得米制距离。
- [ROS 2 rclcpp QoS 官方 API](https://docs.ros.org/en/ros2_packages/kilted/api/rclcpp/generated/classrclcpp_1_1QoS.html)：
  `keep_last(depth)` 明确定义只保留最近指定数量的消息；本工程图像链使用 depth 1，避免慢消费者
  继续处理历史相机帧。

## 桌面可视化

- [ROS 2 Kilted RViz2 官方文档](https://docs.ros.org/en/kilted/p/rviz2/)：RViz2 是 ROS 2 的
  三维可视化程序，本工程使用 Kilted 软件包中的 `rviz2` 可执行文件。
- [OpenCV 4.10 VideoCapture 官方文档](https://docs.opencv.org/4.10.0/d8/dfe/classcv_1_1VideoCapture.html)：
  原生查看器用 `cv::VideoCapture` 和 `CAP_V4L2` 打开 Linux `/dev/video0`。
- [OpenCV 4.10 HighGUI 官方文档](https://docs.opencv.org/4.10.0/d7/dfc/group__highgui.html)：
  窗口由 `namedWindow`、`imshow` 和 `waitKey` 驱动；`waitKey` 同时负责 GUI 事件处理。

这两个 GUI 都运行在树莓派本地 XWayland `DISPLAY=:0`，容器仅映射显示套接字、Xauthority 和
所需设备，不在开发 PC 上安装或启动 ROS/OpenCV。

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

STM32 对端依据：

- [STM32G474CE 官方数据表](https://www.st.com/resource/en/datasheet/stm32g474ce.pdf)：PB10/PB11
  的 AF7 分别为 USART3_TX 与 USART3_RX。
- [STM32G4 HAL/LL 官方手册 UM2570](https://www.st.com/resource/en/user_manual/dm00610707.pdf)：
  UART 驱动提供 polling、interrupt 和 DMA 模式；本工程保留既有 RX DMA + IDLE 接收。
- ROS 2 Kilted 的 [`std_msgs`](https://docs.ros.org/en/kilted/p/std_msgs/) 官方文档明确提示原始
  MultiArray 不适合作为长期语义接口，因此原始字节仅用于桥接内部话题，对外发布项目专用
  `TargetInfo`。CRC-8/SMBUS 参数是本项目协议定义，并非硬件厂商协议；精确参数和固定测试向量
  记录在 `TARGET_INFO_PROTOCOL.md`。

## 镭神 N10

- [Lslidar 官方 ROS 2 驱动仓库](https://github.com/Lslidar/Lslidar_ROS2_driver)：N10 使用独立
  `N10_V1.0` 分支。
- [N10_V1.0 官方提交](https://github.com/Lslidar/Lslidar_ROS2_driver/commit/bef9d813d108c4dde2523b9d20f76e4936016ee0)：
  本项目固定完整 SHA `bef9d813d108c4dde2523b9d20f76e4936016ee0`，不跟随分支漂移。
- [厂商 N10 参数文件](https://raw.githubusercontent.com/Lslidar/Lslidar_ROS2_driver/N10_V1.0/lslidar_driver/params/lsx10.yaml)：
  串口入口参数名是 `serial_port_`，默认 `/dev/ttyUSB0`；设备选择是 `lidar_name`。
- 厂商 README 声明该分支测试环境是 Ubuntu 20.04 + ROS 2 Foxy，源码对 N10 固定使用
  230400 baud、58 字节包、16 个点，并发布标准 `sensor_msgs/LaserScan`。Kilted 并非厂商
  已声明支持的平台，因此本项目保留可审计兼容脚本，并要求在 Pi 5 上构建和实测。

USB VID/PID 和序列号由实际 USB 转串口芯片决定，官方仓库没有给出可安全硬编码的值。因此
udev 规则必须先从树莓派实际设备的 `udevadm info` 获取，不能凭型号猜测。

Kilted 的 [rclcpp executor API](https://docs.ros.org/en/kilted/p/rclcpp/generated/classrclcpp_1_1Executor.html)
用于替换厂商 Foxy 代码中的旧式自由函数 `rclcpp::spin_some(node)`；改动由固定输入版本和 Git
diff 共同约束。

新增感知工程继续遵守 ROS 2 的标准消息与 QoS 约定：

- [ROS 2 Kilted `sensor_msgs/LaserScan` 官方定义](https://docs.ros.org/en/ros2_packages/kilted/api/sensor_msgs/msg/LaserScan.html)：
  Header 时间是第一束光的采样时刻，角度单位为弧度、距离单位为米，零角沿 x 轴，正角逆时针；
  超出 `range_min/range_max` 的数值必须丢弃。感知代码同时执行消息量程和应用量程检查。
- [ROS 2 Kilted `rclcpp::SensorDataQoS` 官方 API](https://docs.ros.org/en/ros2_packages/kilted/api/rclcpp/generated/classrclcpp_1_1SensorDataQoS.html)：
  传感器 QoS 默认 Best Effort、Volatile、KeepLast(5)。本工程保留标准兼容性但显式收紧为
  KeepLast(1)，保证雷达计算繁忙时舍弃旧帧，而不是积累控制延迟。
- [ROS REP-103 坐标约定](https://www.ros.org/reps/rep-0103.html)：机器人本体坐标采用 x 前、y 左、
  z 上，正偏航为逆时针；相机 `_optical` 坐标采用 z 前、x 右、y 下。融合节点据此把相机 Tag
  方位换算为左正右负的 `base_link` 方位。
- [ROS 2 Kilted QoS 指南](https://docs.ros.org/en/kilted/Concepts/Intermediate/About-Quality-of-Service-Settings.html)：
  Keep Last/history depth 控制中间件队列，Reliable 要求消息送达。本工程对 50 Hz 控制语义链使用
  Reliable + KeepLast(1)，既保持交付语义又不积压旧目标。
- [ROS 2 Kilted 构建系统](https://docs.ros.org/en/kilted/Concepts/Advanced/About-Build-System.html)：
  ROS 2 以含 `package.xml` 的包作为软件单元，C++ 通常使用 CMake/ament，colcon 根据包清单和依赖
  构建工作区。本工程新增决策功能保持独立 `ament_cmake` 包、显式依赖、安装目标和 gtest/lint。

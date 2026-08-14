# Changelog

所有从 2026-08-12 开始的新变动均记录在此。格式参考 Keep a Changelog，版本遵循语义化版本。

## [Unreleased]

### Added

- 完成 Pi 5 GPIO14 → STM32G474 PB11 的真实串口与决策联调：右转对准、对准后推进、禁撞 Tag
  避让三组输入均由 STM32 在 3 秒内解析 150 帧，协议错误计数为 0；验收后恢复正式固件和
  摄像头/N10/融合/串口/RViz 全栈。
- 新增 N10 雷达单独识别对手机器人的语义决策：上游剔除墙体/杂波后，未与任何 TAG 关联的有效
  聚类输出 `TARGET_OPPONENT`；TAG 箱输出 `TARGET_SCORE`，两类候选统一按雷达距离选择最近者。
- 复用现有 `/lidar/platform_state` 门控：只有确认车辆在台面上才产生物体聚类；上台后所有通过
  墙面/杂波过滤的有效聚类都进入目标全集，未上台或状态未知时保持安全空目标。
- 为适应雷达安装高度只扫到 300×300 mm 机器人局部轮廓，不设置完整宽度硬门限，保留量程、
  至少 3 点、时间同步、超时和连续稳定帧保护；明确二维雷达无法验证不超过 4 kg 的重量条件。
- 排除的 TAG 仍参与雷达占用关联，确保它既不成为得分目标，也不会被重新误分类为对手；新增
  雷达对手选择、局部轮廓、杂波拒绝、跨类别近目标优先和排除 TAG 防重分类单元测试。
- 将 `FLAG_TARGET_STABLE` 收紧为“目标已转到正前方且完成禁撞 TAG 复核”：偏角超过 8° 时只发送
  转向所需目标/方位/距离，门限内连续 3 对新消息才置 stable；转向后识别出禁撞 TAG 会立即撤销。
- 新增融合节点动态参数 `excluded_tag_id` 与一次性菜单 `set_excluded_tag.sh`；可在正式栈运行时
  立即排除 TAG 0/1/2 中任意一个，或恢复全部目标。参数变更会清空旧匹配，脚本完成后退出，
  不增加常驻节点、轮询或 GUI 资源占用；单次设置只调用一次参数服务，避免重复发现等待。
- 重写 `README.md`，集中给出树莓派 5 一键启动、分项启动、停止、验证、TAG 现场控制、首次构建、
  硬件映射、数据流和项目结构。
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
- 明确 N10 通过 Pi 5 USB-A 接入，GPIO14/15 的 `/dev/ttyAMA0` 仅用于 STM32。
- 新增 `lslidar_n10.repos`，固定厂商 `N10_V1.0` 完整提交 SHA，不使用浮动分支。
- 新增厂商驱动导入及 ROS 2 Kilted/C++17 可重复兼容脚本，第三方源码保持独立 Git checkout。
- 兼容脚本将厂商节点切换为 Kilted executor `spin_some()`，移除会强制 `abort()` 的 SIGINT
  覆盖，并把串口包缓存改为栈上 `std::array` RAII 所有权，消除错误释放与重复释放路径。
- 新增 N10 USB 串口识别与 udev 稳定别名 `/dev/lslidar_n10` 安装脚本。
- 新增 N10 专用参数文件、统一 bringup 驱动节点以及 `/scan` 监控。
- 容器补充 N10 驱动所需 PCL、pcap、Boost、diagnostic_updater、pcl_conversions 和 vcstool。
- Docker 显式映射 STM32 `/dev/ttyAMA0` 与 N10 `/dev/lslidar_n10`，保证宿主 udev 别名在
  容器中仍是相同路径。
- 所有部署 Shell 脚本在 Git 中记录可执行权限，克隆到树莓派后可直接运行。
- 新增树莓派真实部署日志、失效 Humble shell 配置的备份清理脚本，以及无 Compose 插件时的
  原生 Docker 等价运行路径。
- 修正 Debian 13 新版 `pinctrl` 的单 GPIO 参数用法，分别检查 GPIO14 与 GPIO15。
- 修正预检中可选字符设备不存在时在 `set -e` 下错误返回失败的问题。
- N10 设备发现扩展为同时支持 `ttyACM`/`ttyUSB`，优先使用实机序列号对应的
  `/dev/serial/by-id`，再映射为容器内固定 `/dev/lslidar_n10`。
- Docker 构建内的 Ubuntu Ports 与 ROS 2 软件源按中科大镜像站说明切换到 arm64 Noble/ROS 2
  镜像，并关闭无用的 `deb-src` 索引下载；宿主 PiOS 的 Debian 源不混改。
- 新增仅写入 `/run/systemd/system` 的 Docker 临时代理拉取脚本，完成或失败均自动移除配置并
  重启 Docker，不把 `127.0.0.1:7897` 固化为系统代理。
- Docker/Compose 构建支持通过 `BUILD_PROXY` 临时传入 HTTP(S) 代理，OpenCV 4.10.0 构建增加
  `videoio` 模块，为 USB-A 摄像头 C++ 采集预留完整能力。
- `build_workspace.sh` 仅在加载 ROS 2 官方生成的 `setup.bash` 时暂时关闭 Bash nounset，随后
  立即恢复，兼容其对可选 `AMENT_TRACE_SETUP_FILES` 变量的探测。
- 官方 Kilted 镜像已自带系统级 rosdep sources；工作区构建以普通用户执行 Kilted 专用
  `rosdep update` 生成用户缓存，再解析依赖，遵循 ROS 2 推荐流程。
- N10 Kilted 补丁把厂商 `input.cc` 对旧全局信号 `flag` 的循环与 `abort()` 路径替换为
  `rclcpp::ok()`，修复链接错误并让 ROS 2 上下文负责正常退出。
- 自有三个 C++ 节点补充 Apache-2.0 版权头并按 ament uncrustify/cpplint 修正格式；厂商消息
  包的 `rosidl_generate_interfaces` 改用标准 `${PROJECT_NAME}`，纳入固定版本补丁。
- 新增纯 C++17 `usb_camera_cpp`，通过 OpenCV 4.10 V4L2/MJPEG 打开 `/dev/video0`，发布
  `/camera/image_raw` 与标定后的 `/camera/camera_info`；统一 launch 默认组成完整视觉链。
- 默认参数不写入无类型 YAML 空数组；未标定时发布图像和 AprilTag ID/角点但不伪造内参或
  位姿，完成真实标定后才配置 9 元相机矩阵并发布 `CameraInfo`。
- 树莓派实机完成 8 包 colcon/ament 全量测试、五节点统一启动、USB 相机图像、N10 扫描和
  Linux GPIO UART 设备打开验收，真实结果写入部署日志。
- 镜像增加官方 Kilted RViz2、GTK3 和 OpenCV 4.10 HighGUI；新增原生 C++
  `VideoCapture + imshow` 查看器及树莓派桌面双窗口启动脚本。
- 修正原生查看器直接链接源码安装于 `/opt/opencv-4.10` 的共享库，不依赖系统中不存在的
  `opencv4.pc`；树莓派实机确认 RViz2 与 `/dev/video0` HighGUI 窗口同时持续运行。
- 新增 N10 专用 ROS 2 launch、RViz2 `/scan` 配置和一键启动脚本；实机确认约 10 Hz 扫描，
  RViz2 成功显示 `laser_link` 坐标系下的实时环境轮廓。
- 新增纯 C++17 `stm32_link_cpp`、语义化 `Stm32LinkStatus` 消息、专用 launch 和启动脚本；复用
  Linux `termios/poll` 串口桥，在 `/dev/ttyAMA0` 上实现 CRC 心跳和双向链路诊断。
- 接线调整后完成 STM32 USART3 实机双向验收：连续 PING/PONG 无丢失、无 CRC/格式错误或超时，
  ROS 2 链路状态为 connected。
- 将临时 PING/PONG 链路替换为唯一的 12 字节单向 `TARGET_INFO` 比赛帧；新增 CRC-8/SMBUS、
  小端方向/距离编码、8 位序号、目标枚举和有效位定义。
- 新增语义化 `TargetInfo.msg`、50 Hz C++ 模拟发布器和独立 C++ 串口协议编码器；以后真实
  摄像头/雷达融合节点可直接接管 `/perception/target_info`，无需改串口层。
- 新增协议固定向量单元测试和 `TARGET_INFO_PROTOCOL.md`；树莓派 Kilted 全部相关测试通过，
  CMSIS-DAP 实机读取确认 STM32 正确解析目标、方位、距离、置信度且 CRC/格式错误为 0。
- 新增 `STARTUP_STM32_LINK.md`；再次进行跨板实测，STM32 在 3 秒内收到 150 个由 Pi 5
  GPIO14 发出的合法帧，树莓派发送频率 50.002 Hz。
- AprilTag 物理边长修正为 120 mm（`tag_size=0.12` m）；检测结果只接纳 TAG36H11 ID 0/1/2。
- 标注图增加画面中心、Tag 四角平均中心、中心连线以及 `tag_center-image_center` 像素偏差；
  `AprilTagDetection` 消息同步发布三项像素坐标，新增树莓派本地 C++ HighGUI 一键启动脚本
  `start_apriltag_view.sh`。
- 修正视觉延迟：V4L2 与 ROS 图像队列均限制为 1，只处理最新帧；Tag 检测上限 15 Hz，角点
  refinement 改为较轻的亚像素模式，无订阅者时不再复制标注图消息，并将视觉限定在 CPU0/1，
  为 N10 雷达与串口预留 CPU2/3。
- 新增 `lidar_perception_cpp`：自适应跳变聚类/PCA 提取台上非墙体目标，Split-and-Merge/TLS
  提取台下外墙，并依据场地、平台和机器人几何发布平台状态、墙距、转向/倒车安全条件。
- 新增 `LidarCluster`/`LidarClusterArray` 接口；数组沿用 `/scan` 时间戳，坐标明确归属应用安装
  偏移后的 `base_link`，所有长度为米、角度为弧度。补全可审计的 `lidar.yaml`，扫描 QoS 收紧为
  KeepLast(1)，防止感知落后于 N10 实时帧。
- AprilTag 多目标选择改为“先推近的”：新增 `selected_id` 和选择依据标志，标定后按 PnP 三维
  距离排序，未标定时按同尺寸 Tag 图像面积保守近似，并在画面标出 `PUSH FIRST`。
- 新增纯 C++17 `perception_decision_cpp`：按 REP-103 坐标将 Tag36h11 ID 0/1/2 与 N10 几何聚类
  进行角度关联，多目标严格选择雷达实测距离最近者，并发布 `TARGET_SCORE` 给现有串口编码器。
- 融合决策加入 Tag/雷达独立超时、消息时间差、距离、聚类点数、角度门限及连续稳定帧检查；
  无匹配时固定 50 Hz 发布 `TARGET_NONE`，禁止陈旧目标继续驱动车辆。
- 串口语义、编码和写队列改为 Reliable + KeepLast(1)，正式启动默认关闭模拟器；只有显式设置
  `USE_TARGET_SIMULATOR=1` 才进入台架模拟模式。
- 将用户新增的 `lidar_runtime.launch.xml` 纳入 bringup，统一启动 N10、健康监视、外墙恢复和台上
  几何目标节点；统一 `sensors.launch.xml` 同步加入雷达感知和融合开关。
- 修复雷达聚类 `point_count` 向 `uint16` 转换前未饱和的问题，并更新 Kilted 现代 CMake 目标链接。
- 谨慎清理 Pi 5 上可重建的旧 colcon build/log、无引用缓存、Firefox 缓存、停止容器、悬空构建
  层和未使用 Jazzy/hello-world 镜像；源码、Git、ROS 2 install、当前 Kilted/OpenCV 镜像均保留。
- 修复 PiOS 终端加载已失效 symlink-install 后大量 `not found`、`ros2` 无响应的问题：主机不再
  source 不完整的源码安装，新增容器 Kilted CLI 代理，终端可直接使用 `ros2 topic ...`。
- 修复完整融合栈运行时 RViz 脚本重复启动第二个 N10 驱动的问题；现在自动复用已有 `/scan`，
  只启动 RViz，并映射 Pi 5 DRM 设备。实测 RViz 订阅匹配、窗口和实时扫描均恢复。
- 新增 `start_all_desktop.sh`：一次启动全部正式 C++ 节点、AprilTag 标注窗口和雷达 RViz2；完整
  融合容器按需映射 X11/DRM，保持单一相机与单一 N10 所有权，避免显示程序争用硬件。
- 禁撞 TAG 融合结果改为显式 `TARGET_AVOID`：最近物体若与现场排除的 Tag 关联，STM32 会朝相反
  方向转开，而不是收到 `TARGET_NONE` 后恢复盲目前进；新增最近禁撞目标和类别语义单元测试。

### Safety

- 明确禁止将 5 V UART 直连 Pi 5 3.3 V GPIO。
- 阻止在非 arm64、非 Pi 5 或未知 OS 上盲目应用安装/串口配置。
- 不修改父仓库已有 STM32 文件、视频和未提交更改。
- 启动前拒绝 STM32 与 N10 解析为同一设备；多 USB 串口时拒绝猜测 N10 身份。

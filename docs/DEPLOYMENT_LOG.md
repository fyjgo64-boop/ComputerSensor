# 树莓派实机部署日志

所有时间均为树莓派本地时间。此文件记录真实执行结果，不把计划写成已完成事项。

## 2026-08-12 初始只读审计

- 主机：`raspberrypi`，用户 `fighter`，Raspberry Pi 5 Model B Rev 1.1。
- 系统：Debian GNU/Linux 13 (trixie)，arm64，内核 `6.18.39+rpt-rpi-2712`。
- 资源：7.9 GiB 内存；根分区 29 GiB，审计时剩余约 12 GiB。
- Docker：Debian `docker.io 26.1.5` 已运行；用户属于 `docker` 组；Compose 插件未安装。
- ROS：主机存在不完整的 `/opt/ros/humble`，`~/.bashrc` 第 114 行无条件 source 它；Kilted
  尚未安装。决定不向 Debian 13 混装 Ubuntu Noble ROS deb，使用官方 Kilted Noble 容器。
- GPIO 串口：只有 `/dev/ttyAMA10`，`/dev/serial0 -> ttyAMA10`；GPIO14/15 的 UART0 尚未启用。
- USB 摄像头：`0c45:6368 Microdia USB 2.0 Camera`，出现 `/dev/video0` 与 `/dev/video1`。
- N10：审计时 `lsusb` 无雷达/USB 转串口，且无 `/dev/ttyUSB*`；尚不能建立真实 udev 规则。
- SSH：服务端 ED25519 指纹已核对为
  `SHA256:x0hB664cynICCzLYXQKGQvnAr6zCb/q0lEbi6lDoL3M`；使用本任务专用公钥认证。

## 2026-08-12 主机配置与重启验收

- 已备份并注释 `~/.bashrc` 中失效的 Humble 自动加载；未删除 `/opt/ros/humble`。
- 已备份启动文件并加入 `dtoverlay=uart0-pi5`。重启后 GPIO14=`TXD0`、GPIO15=`RXD0`，
  `/dev/ttyAMA0` 存在且属于 `dialout`；调试控制台仍在独立 `/dev/ttyAMA10`。
- EEPROM 报告 `BOOT_UART=1`，可能在 Linux 启动前向 GPIO14/15 输出调试内容；未擅自修改。
- N10 实测 USB 身份：VID:PID `1a86:55d4`，序列号 `5A6C071036`，内核 `cdc_acm`，
  `/dev/ttyACM0`；稳定路径为
  `/dev/serial/by-id/usb-1a86_USB_Single_Serial_5A6C071036-if00`。

## 2026-08-12 网络与软件源验收

- 树莓派本机 `127.0.0.1:7897` 由 `verge-mihomo` 监听；用作 HTTP CONNECT 代理访问
  `registry-1.docker.io` 时完成 TLS 验证并收到 Registry 标准 401 挑战，证明链路有效。
- 审计确认 PiOS 主机仍使用 Debian/Raspberry Pi 官方源，并非中科大源；为避免发行版混用，
  没有修改主机 APT 源。
- 容器内 Ubuntu Noble arm64 改用中科大 `ubuntu-ports` 镜像，ROS 2 改用中科大 `ros2`
  镜像；两个镜像的 Noble `InRelease` 均在树莓派实测返回 HTTP 200。
- 经 `127.0.0.1:7897` 下载相同索引测速：官方 Ubuntu Ports 约 0.16 MB/s、官方 ROS 2
  约 0.86 MB/s；中科大对应镜像约 0.87 MB/s 与 4.55 MB/s，因此构建选用中科大镜像。
- 从 ROS 2 Noble 索引实测解析到 `ros-kilted-ros-base` 候选版本
  `0.12.0-2noble.20260604.145738`。

## 2026-08-12 Kilted/OpenCV 容器构建

- 从 Docker Hub 拉取官方 arm64 `ros:kilted-ros-base-noble` 成功，镜像仓库 digest 为
  `sha256:4ca53d5b084bdbe92a7a7d7186f56db6a716a6c7c33ad401ddb0ec82d6e9e479`。
- 临时 Docker daemon 代理在拉取结束后已删除，`systemctl show docker -p Environment` 为空。
- `computer-sensor:kilted-opencv-4.10` 构建成功，镜像 ID
  `sha256:ff48cd3859dfb87333f324763575e713ed95962cbd6aabeb5a7dc8688b398467`；容器实测
  `ROS_DISTRO=kilted`、OpenCV 配置版本 `4.10.0`、`libopencv_videoio.so` 存在。
- 首次工作区构建在加载 ROS `setup.bash` 时因脚本过早启用 nounset 退出；未进入源码构建。
  已把 nounset 限定为加载环境后再启用，继续验收。
- 第二次构建已从厂商仓库检出固定提交 `bef9d813d108c4dde2523b9d20f76e4936016ee0` 并成功
  应用审计补丁，随后发现普通用户缺少 rosdep 缓存；官方镜像已有系统级 sources，因此只在
  标准工作区构建流程中加入用户态 `rosdep update`，不重复执行 `rosdep init`。
- 第三次构建中 rosdep 报告依赖齐全，4 个自有/接口 C++ 包完成；N10 在最终链接时暴露厂商
  `input.cc` 仍引用已移除全局 `flag`。修复为 `rclcpp::ok()` 循环并移除强制 `abort()` 后继续
  增量构建。
- 第四次增量构建全部 7 个包完成；`colcon test` 的剩余失败均为 ament lint：三个自有 C++
  文件的版权头/格式，以及厂商消息包一处 CMake 风格。未跳过测试，按 lint 输出逐项修复。
- 最终 7 包工作区构建与测试通过：`41 tests, 0 errors, 0 failures, 3 skipped`。
- 首次统一 launch 运行验收成功：AprilTag 节点报告 OpenCV 4.10.0/TAG36H11；串口桥打开
  `/dev/ttyAMA0` 115200 8N1；N10 打开 `/dev/lslidar_n10` 230400，并约 10 Hz 发布 `/scan`，
  每帧约 448–450 rays、约 397 个有效测距点。
- 实机 `/dev/video0` 是 Sonix USB 2.0 Camera，支持 MJPEG 640x480 约 120 fps 和 YUYV
  640x480 30 fps；据此补充本项目 C++ V4L2 相机发布节点，待再次构建运行验收。
- 相机节点首次统一启动在读取 YAML 无类型空数组时按 ROS 2 参数规则拒绝启动；已移除空数组，
  保持未标定状态，不用猜测值伪造真实相机内参。
- 增加相机包后最终工作区结果：8 个包完成；`53 tests, 0 errors, 0 failures, 4 skipped`。
- 完整五节点 launch 实测：`usb_camera` 通过 OpenCV 4.10.0 打开 `/dev/video0` 640x480；
  `/camera/image_raw` 在同时检测/标注负载下约 18–19 Hz；`apriltag_detector` 持续发布
  `/apriltag/detections`，现场画面无 TAG36H11，收到的真实结果为 `detections: []`。
- ROS graph 实测节点为 `/usb_camera`、`/apriltag_detector`、`/linux_serial_bridge`、
  `/lslidar_driver_node`、`/lidar_monitor`；预期图像、检测、串口和 `/scan` 话题均存在。
- 临时验收容器已正常停止并删除；无项目容器在后台残留。根分区最终剩余约 8.6 GiB。

## 2026-08-12 RViz2 与 OpenCV 原生窗口验收

- 在同一 arm64 镜像中加入官方 Kilted `rviz2`、GTK3 和 OpenCV 4.10 `highgui` 后重新构建成功；
  镜像 ID 为 `sha256:6a4a6cc28afbaa43b59298af234cfd5a24c4537e407ea8b43bf4938c89d52d55`。
- 通过树莓派登录用户的 XWayland `DISPLAY=:0` 和 Xauthority 启动两个非特权容器；未在 Windows
  开发机安装 ROS、RViz 或 OpenCV。
- `computer-sensor-rviz` 持续运行，日志报告 OpenGL 4.5、`RViz is ready`；未启动传感器栈，
  因而默认 Fixed Frame 暂无 TF 数据属于预期状态。
- `computer-sensor-opencv-viewer` 持续运行，进程为原生 C++ 编译出的
  `/tmp/opencv_native_viewer /dev/video0`；桌面截图确认实时摄像头画面正常显示。
- 启动约一分钟后两个容器状态均为 `Up`；当时根分区剩余约 6.3 GiB。窗口按用户要求保留运行。

## 2026-08-12 N10 RViz2 实时显示验收

- 新增只包含 `lslidar_driver_node` 与 `lidar_monitor` 的 `lidar.launch.xml`，启动时没有占用
  `/dev/video0` 或 `/dev/ttyAMA0`；原 OpenCV 摄像头窗口继续运行。
- N10 驱动实机打开 `/dev/lslidar_n10` 230400 baud，发布 `/scan`；8 秒采样平均频率稳定在
  约 9.99–10.02 Hz。
- 监控节点连续收到 `frame=laser_link`、每帧 448–449 rays、约 394–406 个有效测距点；消息年龄
  约 0.03–0.05 秒。
- RViz2 使用 `laser_link` 固定坐标系和 Best Effort `/scan` LaserScan 显示；树莓派桌面截图确认
  实时环境轮廓已显示。`computer-sensor-lidar` 与 `computer-sensor-rviz` 保持运行。

## 2026-08-13 STM32 USART3 通信部署

- 树莓派网络切换后地址由 `192.168.124.28` 变为 `10.121.155.17`，通过主机名和 SSH 主机
  ED25519 密钥重新确认仍为 `raspberrypi/fighter`，未向未知设备同步。
- 保留树莓派上另一任务未提交的 `LidarCluster*` 和 `lidar_target_detector_cpp` 文件；本次接口
  CMake 合并其条目，未覆盖或删除这些改动。
- 新增接口与 `stm32_link_cpp` 在 arm64 ROS 2 Kilted 容器完成隔离 overlay 构建；相关 ament
  结果为 `12 tests, 0 errors, 0 failures, 1 skipped`。
- 实机复核 `/dev/ttyAMA0`、GPIO14=`TXD0`、GPIO15=`RXD0`；ROS 节点 `/stm32_link` 与
  `/linux_serial_bridge` 均运行，`/serial/tx` 为 2.00 Hz，`/stm32/link_status` 为 5.00 Hz。
- STM32 已通过 CMSIS-DAP 烧录对应 PONG 固件，但当前状态仍为 `connected=false`、
  `pong_count=0`。软件路径已运行，硬件回传尚未验收通过；需断电核查交叉接线与共地后继续。
- 接线调整后再次复测，无需修改代码或重新烧录：重启容器约 0.5 秒后链路建立；清零统计连续
  收到 `12/12` 个 PING/PONG，CRC 错误、格式错误和超时均为 0，往返延迟约 3.15 ms。
  `/stm32/link_status.connected=true`，Pi 5 GPIO14/15 与 STM32 USART3 双向通信最终验收通过。

## 2026-08-13 `TARGET_INFO` 模拟与实机验收

- 用单向 12 字节 `TARGET_INFO` 取代临时 PING/PONG；树莓派仅发送，STM32 仅接收。
- ROS 2 拆分为 `target_info_simulator`、`stm32_target_encoder`、`linux_serial_bridge` 三个 C++
  节点；当前模拟对手位于 `-32°`、`780 mm`，置信度 94，全部有效且稳定。
- arm64 Kilted 隔离构建成功；协议固定向量与全部 lint 结果为
  `31 tests, 0 errors, 0 failures, 5 skipped`。
- `/serial/tx` 实测平均 `49.995 Hz`；抽样帧为
  `A5 5A 10 B5 01 E0 FF 0C 03 5E 0F B3`（序号与 CRC 随帧变化）。
- STM32 使用 MDK 5.40 / ARMCC 5.06u7 隔离构建为 `0 Error(s), 0 Warning(s)`；CMSIS-DAP
  下载结果 `Erase Done / Programming Done / Verify OK`。
- CMSIS-DAP 在首个合法帧后读取 `s_pi_target_state`：四个有效/稳定布尔量均为 1，target=1，
  bearing=`0xFFE0` (-32)，distance=`0x030C` (780)，confidence=`0x5E` (94)，
  `valid_frame_count=1`，CRC、格式及序号间隙计数均为 0。实线接收验收通过。

## 2026-08-13 Tag36h11 视觉画面

- 通过 SSH 仅在树莓派 5 上构建和启动，开发 PC 未安装 ROS/OpenCV；USB UVC 相机确认为
  `/dev/video0`，MJPEG 640×480，节点请求 30 fps。
- OpenCV 4.10.0 `DICT_APRILTAG_36h11` 只接纳 ID 0/1/2；实体黑边外边长按用户更正确认为
  120 mm，即 `tag_size=0.12` m，不将其误作 120×120 像素。
- `AprilTagDetection` 发布四角平均中心、画面中心与 `tag_center-image_center` 像素偏差；本地
  HighGUI 标注窗口同步绘制中心十字、中心点、连线与数值，按 `q` 可退出。
- `computer-sensor-apriltag-view` 实机持续运行；ROS 参数读回为 `0.12` 和 `[0,1,2]`，原始图
  实测约 22 Hz、标注图约 8 Hz。验收时画面内没有目标 Tag，检测数组为空，属于正常结果。

## 2026-08-13 视觉低延迟与雷达并发验收

- 优化前实测 AprilTag 进程约占 106% CPU，视觉容器约 120% CPU；相机约 22 Hz 而检测仅约
  8 Hz，ROS 2 默认 SensorDataQoS 深度 5 会保留旧图，构成可观察的历史画面排队。
- V4L2 缓冲和 ROS 2 图像发布/订阅历史均收紧为 1；检测入口限 15 Hz，处理不过来时舍弃旧帧；
  角点 refinement 从高负载 AprilTag 模式改为 `CORNER_REFINE_SUBPIX`，迭代上限 12。
- 摄像头设为 MJPEG 640×480@20 Hz；视觉进程限定 CPU0/1，为 N10、串口和桌面预留 CPU2/3。
  无人订阅标注图话题时不再复制约 0.9 MiB/帧的 BGR 消息，但本地窗口仍正常更新。
- 优化后视觉容器约 17.8% CPU，其中 detector 约 9.8%、camera 约 7.2%；40 帧检测消息年龄
  平均 8.5 ms、P95 19.3 ms、最大 78.4 ms，不再随运行时间累计。
- 同时启动真实 N10 `/dev/lslidar_n10`，约 10 Hz、448–449 rays，雷达容器约 2.8% CPU；
  STM32 串口容器约 6.3% CPU。Pi 5 温度 54.3°C，`get_throttled=0x0`，无欠压或降频。

## 2026-08-14 新增雷达感知工程审查

- 用户新增 `lidar_perception_cpp`、`LidarCluster.msg`、`LidarClusterArray.msg`；保留算法主体，
  修正目标数组未携带输入扫描 Header、空参数文件不可审计，以及扫描队列深度 5 可能积压的问题。
- Release 隔离构建 `computer_sensor_interfaces` 与 `lidar_perception_cpp` 成功；两个 C++ 可执行程序
  均完成链接。随后按 Kilted 提示改用现代 CMake target 链接并复建成功，弃用提示已消除。
- 启动检查确认节点 `/platform_object_detector`、`/recovery_wall_detector` 及 `/lidar/objects`、
  `/lidar/platform_state`、`/lidar/recovery/*` 话题完成注册。
- 检查时发现用户已在树莓派桌面终端运行一套感知节点；审查容器产生了第二套同名节点，因此
  未把重复实例下的输出当作算法实测。审查容器会移除，只保留用户原进程。
- 当晚 N10 的 `/dev/ttyACM0` 已从系统消失，原驱动重复报告 `serial open fail`，故本轮只能确认
  编译和 ROS 图注册，不能声称真实点云聚类/墙体判断已完成场地验收。应重新插好 N10 后再测。
- 随后因车辆不在现场，用户临时接入同型号同规格 N10 做台架检查。USB 身份仍为 `1a86:55d4`，
  临时设备序列号为 `5B8E675086`，`/dev/ttyACM0` 与新 by-id 路径恢复；实际车载雷达仍是
  `5A6C071036`。启动脚本改为在仅有一个匹配设备时唯一选择，兼容两台雷达而不把台架序列号
  固化成车载配置。以下真机复测属于同规格替代雷达台架验证，不替代装车标定与场地验收。
- 替代雷达实测 `/scan` 平均 9.99 Hz（窗口 30 帧，周期约 0.098--0.106 s），目标节点成功输出
  `base_link` 坐标的 `LidarClusterArray`；为绕过台架上没有平台状态这一前置条件，审查实例仅在
  隔离的 `/review` 话题上临时设置 `require_platform_state=false`，正式 YAML 仍保持 true。
  普通室内场景下仅识别到前墙约 1.70 m，左右墙缺失，
  因此 `wall_valid=false`、`rotation_safe=false`、`backup_position_valid=false`，符合保守策略。
- 同时运行时 CPU 快照：新增感知约 1.04%，N10 驱动约 2.35%，AprilTag 视觉约 23.61%，
  STM32 串口桥约 4.29%。这是单次台架快照，不是最坏负载上界。

## 2026-08-14 AprilTag 多箱目标选择

- `AprilTagDetectionArray` 新增 `selected_id` 和 `selection_uses_pose`，并规定 `detections[0]` 是
  当前首推目标。有效 ID 仍限定为 0/1/2。
- 检测结果发布队列收紧为 Reliable KeepLast(1)，防止下游控制在多目标变化时消费旧选择。
- 有相机标定时按 120 mm Tag 的 PnP 平移向量范数从近到远排序；未标定时按相同物理尺寸 Tag
  的图像四边形面积从大到小临时排序，并显式将 `selection_uses_pose` 置为 false。
- 新增纯 C++ 排序单元测试，覆盖米制距离、未标定面积回退、有效位姿优先和确定性 ID 平局处理。
- 树莓派 5 Release 构建成功；3 个目标排序 gtest 全部通过。ament lint 首轮仅发现新测试文件的
  精简 SPDX 头不被版权检查器识别，已改为完整 Apache-2.0 头后复测。

## 2026-08-14 TF 卡清理与正式感知决策

### 谨慎清理

- 清理前根分区 29 GiB 中已用约 25 GiB，仅余 2.8 GiB（91%）。先逐项统计并核对引用，未直接
  执行无边界的全盘清理。
- 删除可重建的 `~/ros2_kilted/build`（约 4.1 GiB）和 `log`（约 201 MiB），保留其 `src` 与
  273 MiB `install`；删除本仓库无引用的旧隔离 build/install/log 缓存及 Firefox 缓存。
- 删除全部停止容器、无标签悬空镜像、未使用的 `ros:jazzy-ros-base` 与 `hello-world`，并清理
  Docker builder cache；保留正在使用的 `computer-sensor:kilted-opencv-4.10` 和官方 Kilted
  基础镜像。缓存和镜像可重建，但删除本身不可撤销。
- 未删除源码、Git 元数据、标准 ROS 2 `install`、当前容器镜像或系统软件包；也没有为了几十
  MiB 继续冒险清理系统关键目录。完成新功能编译后再次删除临时构建缓存。
- 最终根分区已用约 17 GiB、可用约 12 GiB（60%），仓库 `.cache` 为 4 KiB，且无测试容器残留。

### 工程审查与修复

- 保留并纳入用户新增的 `lidar_runtime.launch.xml`；原统一 launch 未启动雷达感知/融合、关闭
  相机时仍会启动 Tag 检测、串口默认总是模拟目标等问题已修复。
- 新增 `perception_decision_cpp`，用 REP-103 左正方位将 Tag36h11 ID 0/1/2 与 `/lidar/objects`
  进行角度关联；多个可推目标以雷达实测距离最近者为准，输出 `TARGET_SCORE`。
- Tag/雷达超时、时间戳偏差、角度、量程、点数和稳定帧均有明确门限；失败时以 50 Hz 发布
  `TARGET_NONE`。语义、串口编码和写入队列均为 Reliable + KeepLast(1)，不积压旧控制信息。
- 新增 `start_sensor_fusion.sh`，一次启动相机、N10、雷达感知、融合、12 字节编码和 GPIO14
  串口；先唯一识别 N10，并拒绝它与 STM32 指向同一字符设备。模拟器只允许显式测试开关启用。
- 发现旧标准 `install` 内含宿主路径 `/home/fighter/...`，在容器 `/workspace/...` 下不能可靠加载；
  已在最终容器挂载路径重新构建完整 11 包依赖闭包，并将所有启动脚本统一改用标准 `install`。

### 树莓派真实验证

- Release 完整构建：11 packages finished。相关 6 包最终结果为
  `73 tests, 0 errors, 0 failures, 10 skipped`；融合核心的 5 个 gtest 覆盖最近目标、门限拒绝、
  ±π 边界、噪声/量程和确定性平局。
- ROS 运行级合成输入验证：未标定像素偏差对应左 6°，雷达聚类为 0.65 m；实际融合输出
  `target=2, bearing=6, distance=650, confidence=100, flags=15, simulated=false`。编码器输出
  `A5 5A 10 B6 02 06 00 8A 02 64 0F DB`；停止输入 1 秒后变为
  `target=0, distance=65535, flags=0`，证明不会继续发送陈旧目标。
- 实物一键链路成功打开 `/dev/video0`、替代 N10 `/dev/ttyACM0` 和 STM32 `/dev/ttyAMA0`；九个
  C++ 节点全部启动。N10 实测约 9.99–10.01 Hz，`/perception/target_info` 约 50.00 Hz。
- 现场没有目标 Tag，实际相机消息为 `selected_id=-1, detections=[]`；雷达因平台状态未知保守发布
  `clusters=[]`，因此正式串口实际发送安全 `TARGET_NONE`，未人为注入有效目标驱动车辆。
- 全链路容器 CPU 单次快照约 39.41%，Pi 温度 49.9°C，`get_throttled=0x0`。验证完成后容器已
  停止删除；清除临时缓存后再次从标准 `install` 启动正式 STM32 链路成功。

## 2026-08-14 ROS 2 终端与 RViz 修复

- 故障复现：`~/.bashrc` 自动 source `~/ros2_kilted/install/setup.bash`；该目录来自
  `--symlink-install`，其约 4.1 GiB `build` 被清理后留下大量指向 build 的失效 hook。新终端连续
  输出 `not found`，主机也没有完整 `/opt/ros/kilted`，所以直接执行 `ros2` 不可靠。
- 已备份原文件为 `~/.bashrc.before-ros2-container-20260814`，删除失效 source，改为调用仓库内
  `ros2_in_container.sh`；交互终端实测 `type ros2` 为函数，`ros2 topic list` 正常返回 `/scan`。
- 雷达发布端一直正常：N10 `/scan` 实测约 9.99 Hz、`frame_id=laser_link`。问题不在雷达数据。
- 旧 `start_lidar_rviz.sh` 会在 `computer-sensor-fusion` 已占用 N10 时再次创建驱动。脚本现先检测
  完整栈，存在时只启动 RViz，并映射 `/dev/dri/card*` 与 `renderD128`。
- 修复后 `computer-sensor-rviz` 持续运行，OpenGL 3.1；X11 窗口为 1200×900。ROS 图确认
  `/scan` 有 1 个发布者、4 个订阅者，其中 `/rviz` 为 Best Effort/KeepLast(5)，与发布者匹配；
  单帧 Header 正常到达，未出现 RViz Message Filter 或固定坐标系错误。

## 2026-08-14 全部程序与双窗口启动

- 新增 `start_all_desktop.sh`，由唯一一套 `computer-sensor-fusion` 同时运行相机、AprilTag、N10、
  雷达监控/感知、融合决策、串口编码与 Linux 串口桥；AprilTag 使用同一检测节点的 HighGUI
  标注窗口，RViz 只订阅现有 `/scan`，没有第二套相机或 N10 驱动。
- 实机窗口确认：AprilTag 画面标题为 `TAG36H11 IDs 0/1/2 - 120 mm`、尺寸 640×480；RViz
  尺寸 1200×900、Fixed Frame=`laser_link`，两容器持续运行。
- ROS 图实测：N10 `/scan` 约 9.99 Hz，相机约 16.49 Hz，Tag 检测约 8.89 Hz，融合决策约
  49.99 Hz；RViz 与 `/scan` QoS 匹配。全栈容器 CPU 快照约 71.9%，RViz 约 10.2%，温度
  57.1°C，`get_throttled=0x0`。

## 2026-08-14 现场 TAG 动态排除控件

- `perception_decision_cpp` 新增动态参数 `excluded_tag_id`：`-1` 允许全部目标，`0/1/2` 排除
  对应 TAG。参数回调只接受这四个值，并在改变时清空旧匹配，避免旧目标继续送往 STM32。
- 新增一次性菜单 `scripts/set_excluded_tag.sh`；通过正在运行的融合容器调用 ROS 2 参数服务，
  完成后立即退出，不增加常驻进程、订阅者、线程或 GUI。
- 按用户许可删除仓库中旧的可再生 `build/install/log`，在统一容器路径
  `/workspaces/ComputerSensor` 下干净构建；11 个包全部成功，最终汇总
  `126 tests, 0 errors, 0 failures, 15 skipped`。
- 树莓派实机启动完整正式栈后依次验证 `-1 -> 0 -> 1 -> 2 -> -1` 均设置成功；非法值 `9`
  被节点以 `excluded_tag_id must be -1, 0, 1, or 2` 明确拒绝，最终值保持 `-1`。
- 同一正式栈中 `linux_serial_bridge_node` 的文件描述符真实指向 `/dev/ttyAMA0`，运行日志确认
  `115200 baud (8none1)`；编码器以约 49.99--50.03 Hz 发布 12 字节 `/serial/tx`。现场无有效
  TAG/雷达匹配时实测语义为 `TARGET_NONE`，示例帧为
  `A5 5A 10 A9 00 00 00 FF FF 00 00 4F`，没有注入会驱动车辆的模拟目标。此次 STM32 未连接，
  因此只确认 Pi 端 UART 与帧发送正确，不把它记录成 STM32 接收验证。

## 2026-08-14 雷达单独识别对手机器人

- 按实物安装约束取消 300 mm 完整宽度硬门限：现有 `platform_object_detector` 已启用
  `require_platform_state`，只有确认车辆在台面上才输出聚类；上台后 N10 即使只看到局部轮廓，
  所有通过墙面、最小尺寸、量程和点数过滤的有效聚类都进入目标全集。其中没有与任何可见
  TAG 0/1/2 关联的聚类作为 `TARGET_OPPONENT`。二维雷达不能验证目标重量，不把“不超过 4 kg”
  写成可观测条件。
- 被现场排除的 TAG 仍参加“这是箱子”的雷达关联；它不会成为 `TARGET_SCORE`，对应聚类也不会
  被重新归为对手。允许的 TAG 箱和无 TAG 对手统一按雷达距离选择最近者，等距时优先语义明确的
  TAG 箱。
- 树莓派容器内 Release 增量构建成功；融合核心 11 个 gtest 全部通过，包级汇总为
  `36 tests, 0 errors, 0 failures, 4 skipped`，并通过 cpplint、uncrustify、CMake 和 XML 检查。
- ROS 2 隔离域分三段注入同一 60 mm 宽、3 点、0.60 m 局部轮廓：偏 11° 时输出
  `target=1, bearing=11, flags=7`，只有转向信息；转到 5° 并连续确认后输出
  `target=1, bearing=5, flags=15`，取得可推 stable；随后把同一聚类与已排除 TAG 2 关联，立即变成
  `target=0, distance=65535, flags=0`。证明“先转正、再排除禁撞 TAG、最后才允许推”的语义生效。
- 正式全栈已重新启动：相机、Tag36h11、N10、雷达聚类、融合、12 字节编码、GPIO14/15 串口和
  RViz 均在运行。现场实际 `/lidar/objects` 为空，因此安全输出 `TARGET_NONE`；实测 `/scan`
  约 10.58 Hz、相机约 14.36 Hz、Tag 约 8.26 Hz、决策约 50.18 Hz、串口帧约 50.00 Hz，温度
  56.5°C、`get_throttled=0x0`。STM32 仍未连接，只确认树莓派正确发送，不记录接收成功。

## 2026-08-15 禁撞 TAG 显式避让与 STM32 联动

- 融合目标类别新增 `kAvoid`：被现场排除的 TAG 仍与雷达聚类关联，但现在输出
  `TARGET_AVOID=3`，不再输出可能令 STM32 恢复巡台前进的 `TARGET_NONE`。
- 禁撞目标永不设置 stable；STM32 根据方位朝相反方向转开。可推 Tag 箱和无 Tag 对手仍须进入
  ±8° 且连续 3 次确认后才允许推进。
- 禁撞箱、可推箱、无 Tag 对手统一按雷达距离选择最近物体；距离相等时安全优先级为
  禁撞箱 > 可推箱 > 对手。
- 新增融合核心测试，覆盖“排除 Tag 明确输出避让”和“最近物体是禁撞 Tag 时优先避让”。

### 树莓派 5 与 STM32G474 实线联调

- Pi 5 上的正式设备分工保持不变：N10 为 USB-A `/dev/ttyACM0`，摄像头为 `/dev/video0`，
  STM32 使用 RP1 GPIO14/15 对应的 `/dev/ttyAMA0`；GPIO14 pinmux 为 `TXD0`。
- 使用已构建的 Kilted/OpenCV 4.10 容器与 Linux `termios` 串口桥，在 STM32 保持
  `WAIT_START` 的安全状态下，以 50 Hz 依次发送三种目标。CMSIS-DAP 在每组 3 秒后读取 STM32
  RAM，均得到 `valid_frame_count=150`，CRC、格式和序号间隙错误为 0：
  - `TARGET_OPPONENT, -32 deg, 780 mm, confidence=94, stable=1` → 动作 3（右转）；
  - `TARGET_OPPONENT, 0 deg, 600 mm, confidence=90, stable=1` → 动作 4（推进）；
  - `TARGET_AVOID, +20 deg, 500 mm, confidence=90` → 动作 6（向右避让）。
- 以上结果证明数据真实经过 Pi GPIO14 → STM32 PB11，且“先转向最近目标、对准且非禁撞目标后
  才推进、禁撞 Tag 反向避让”已经贯通 ROS 2 编码、物理 UART、STM32 解码和比赛决策层。
- 临时断点/观察 hook 只存在于 PC 的隔离副本；随后重新烧录不含测试代码的正式固件并得到
  `Erase Done / Programming Done / Verify OK`。
- 正式全栈恢复后，9 个 C++ 业务节点和 RViz2 持续运行；N10 `/scan` 实测约 9.99 Hz，相机
  约 19.73 Hz，串口桥打开 `/dev/ttyAMA0 @ 115200 8N1`。当时平台状态为 `UNKNOWN`，正式融合
  正确输出 `TARGET_NONE`，没有以模拟目标驱动车辆。

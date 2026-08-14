# ComputerSensor

Raspberry Pi 5 上的格斗机器人传感器工作区。工程使用 ROS 2 Kilted、C++17、OpenCV
4.10.0、TAG36H11、镭神 N10 USB 雷达，以及 Linux `termios` 串口连接 STM32G474。
PiOS 宿主不安装 ROS 2，全部节点在 `computer-sensor:kilted-opencv-4.10` 容器内运行。

## 一键启动

以下命令全部在树莓派 5 终端执行。

同时启动相机、AprilTag、N10、雷达聚类、融合决策、STM32 串口、AprilTag 画面和 RViz2：

```bash
cd ~/ComputerSensor
./scripts/start_all_desktop.sh
```

启动成功后有两个窗口：

- `TAG36H11 IDs 0/1/2 - 120 mm`：Tag 标注、Tag 中心、画面中心和像素偏差。
- RViz2：`laser_link` 坐标系下的 `/scan` 雷达画面。

后台正式运行、不显示窗口：

```bash
cd ~/ComputerSensor
./scripts/start_sensor_fusion.sh
```

只启动视觉标注窗口（先停止占用 `/dev/video0` 的正式栈或其他查看器）：

```bash
cd ~/ComputerSensor
DISPLAY=:0 XAUTHORITY="$HOME/.Xauthority" ./scripts/start_apriltag_view.sh
```

只启动 N10 和 RViz2；若正式栈已运行，只复用 `/scan` 并启动 RViz，不会重复打开雷达：

```bash
cd ~/ComputerSensor
DISPLAY=:0 XAUTHORITY="$HOME/.Xauthority" ./scripts/start_lidar_rviz.sh
```

停止全部正式程序：

```bash
docker rm -f computer-sensor-rviz computer-sensor-fusion
```

## 现场 TAG 排除控件

融合节点默认允许 TAG 0、1、2，并在相机与雷达匹配后优先选择雷达实测距离最近的箱子。现场需要
临时忽略其中一个 TAG 时，执行：

```bash
cd ~/ComputerSensor
./scripts/set_excluded_tag.sh
```

脚本显示一次性菜单，可选择“不排除”、排除 TAG 0、排除 TAG 1、排除 TAG 2 或查看当前设置。
它通过 ROS 2 参数服务直接修改正在运行的 `/perception_decision`，设置后立即退出，不新增常驻
GUI、轮询线程或 ROS 节点，因此空闲资源占用为零。参数改变时融合节点会清空旧目标，避免排除前的
目标继续发送给 STM32。

也可用单条命令快速操作：

```bash
./scripts/set_excluded_tag.sh 0       # 不再把 TAG 0 作为推箱目标
./scripts/set_excluded_tag.sh 1       # 不再把 TAG 1 作为推箱目标
./scripts/set_excluded_tag.sh 2       # 不再把 TAG 2 作为推箱目标
./scripts/set_excluded_tag.sh none    # 恢复 TAG 0/1/2
./scripts/set_excluded_tag.sh status  # 查看当前值
```

这只影响融合决策，标注画面仍显示被排除的 TAG，便于现场确认识别正常。运行时设置在容器重启后
恢复为“不排除”；若要改变开机默认值，修改
`src/computer_sensor_bringup/config/sensors.yaml` 中的 `excluded_tag_id`：`-1` 表示全部允许，
`0/1/2` 表示排除对应 ID。除这四个值外的输入会被节点拒绝。

## 雷达单独识别对手机器人

场上另有标称 300×300 mm、重量不超过 4 kg 的对手机器人。重量无法由二维雷达测量；并且受 N10
安装高度影响，扫描平面可能只截到机身的一小段，因此决策层不要求看到完整 300 mm 宽度。

`platform_object_detector` 已配置 `require_platform_state: true`：只有
`/lidar/platform_state=true`（确认车辆在台面上）才输出聚类；状态未知或未上台时输出空数组。上台后
它先剔除墙体、过小杂波、量程外数据和点数不足聚类，剩余每个有效聚类都进入目标决策：

1. 所有可见 TAG 0/1/2 都先和雷达聚类做角度关联，用于标记“这是 TAG 箱子”。
2. 现场排除的 TAG 不参与得分目标选择；对应聚类发送 `TARGET_AVOID`，不会误报为对手，STM32
   会朝其相反方向转开。
3. 剩余未关联 TAG 的有效非墙体、非杂波聚类全部作为 `TARGET_OPPONENT` 候选。
4. 可推 TAG 箱为 `TARGET_SCORE`；对手机器人与允许的 TAG 箱同时存在时，选择雷达距离最近者。

选中目标偏离正前方超过 8° 时，串口仍发送有效方位和距离供 STM32 转向，但不设置 `STABLE` 位。
进入正前方 8° 并连续完成 3 次新鲜融合更新后才设置 `STABLE`，作为“方向已对准且没有识别成
禁撞 TAG”的可推条件。转向过程中一旦确认最近聚类属于被排除 TAG，立即改发 `TARGET_AVOID`，
且永不设置 `STABLE`，禁止推进。

默认至少要求 3 个雷达点，并沿用量程、消息时间差和 250 ms 超时保护。由于这个
判定依赖“场上除 TAG 箱、墙和杂波外的有效物体就是对手机器人”的比赛环境假设，正式比赛前必须
用真实安装高度测试 `lidar.yaml` 的聚类与杂波参数。

## 常用检查命令

PiOS 终端中的 `ros2` 是进入 Kilted 容器的轻量代理；不要 source 主机上失效的
`~/ros2_kilted/install/setup.bash`。

```bash
type ros2
ros2 node list
ros2 topic list
ros2 topic hz /camera/image_raw
ros2 topic hz /apriltag/detections
ros2 topic hz /scan
ros2 topic echo /perception/target_info --once
ros2 topic info /scan --verbose
./scripts/set_excluded_tag.sh status
docker logs --tail 100 computer-sensor-fusion
```

设备检查：

```bash
ls -l /dev/ttyAMA0 /dev/video0 /dev/serial/by-id/
./scripts/verify_pi5_gpio_uart.sh
./scripts/inspect_lslidar_usb.sh
```

正常硬件对应关系：

| 功能 | 树莓派设备/接口 | 说明 |
|---|---|---|
| STM32 USART3 | `/dev/ttyAMA0` | RP1 UART0；GPIO14 TX、GPIO15 RX、3.3 V TTL、共地 |
| 镭神 N10 | USB-A，容器内 `/dev/lslidar_n10` | 与 STM32 串口完全独立 |
| USB 摄像头 | `/dev/video0` | 640×480，默认 20 FPS |

## 首次部署与构建

Raspberry Pi OS 64 位使用官方 ROS 2 Kilted arm64 容器路线：

```bash
cd ~/ComputerSensor
./scripts/preflight.sh
./scripts/configure_pi5_gpio_uart.sh
sudo reboot

cd ~/ComputerSensor
./scripts/verify_pi5_gpio_uart.sh
./scripts/install_docker_debian.sh
docker compose build
./scripts/run_docker.sh
```

重新构建工作区：

```bash
cd ~/ComputerSensor
docker run --rm --network host \
  --user "$(id -u):$(id -g)" \
  -e HOME=/tmp/computersensor-home \
  -v "$PWD:/workspaces/ComputerSensor" \
  -w /workspaces/ComputerSensor \
  computer-sensor:kilted-opencv-4.10 bash -lc \
  'source /opt/ros/kilted/setup.bash && ./scripts/build_workspace.sh'
```

TAG36H11 0/1/2 的黑边实体外边长是 `120 mm`，配置必须为 `tag_size: 0.12` 米，并非
120 像素。正式比赛前还必须写入真实相机标定参数和相机/雷达安装偏移。

## 数据流

```text
/dev/video0 -> usb_camera_cpp -> apriltag_detector_cpp -----+
                                                           |
N10 USB -> lslidar_driver -> lidar_perception_cpp ----------+-> perception_decision_cpp
                                                               -> stm32_target_encoder
                                                               -> linux_serial_bridge
                                                               -> /dev/ttyAMA0 -> STM32 USART3
```

没有有效候选、传感器超时或刚改变 TAG 排除设置时，融合节点以 50 Hz 发送安全的
`TARGET_NONE`，不会沿用陈旧目标。最近有效聚类若与被排除 TAG 关联则发送 `TARGET_AVOID`，
使 STM32 主动转开，而不是把它重新当成普通雷达对手。

## 项目结构

```text
ComputerSensor/
├── README.md                         # 启动、现场控制和结构入口
├── CHANGELOG.md                      # 从 2026-08-12 起的逐项变更
├── Dockerfile / compose.yaml         # Kilted + OpenCV 4.10 arm64 环境
├── config/
│   └── lslidar_n10.rviz              # RViz2 /scan 配置
├── docs/                             # 官方依据、协议、部署和验收记录
├── scripts/
│   ├── start_all_desktop.sh           # 全部节点 + 两个实时画面
│   ├── start_sensor_fusion.sh         # 无窗口正式栈
│   ├── set_excluded_tag.sh            # 零常驻开销的 TAG 排除控件
│   ├── start_apriltag_view.sh         # 单独视觉标注窗口
│   ├── start_lidar_rviz.sh            # 单独 N10/RViz2
│   ├── ros2_in_container.sh           # PiOS 到 Kilted 的 ROS CLI 代理
│   └── build/configure/verify 脚本
├── src/
│   ├── usb_camera_cpp/                # OpenCV/V4L2 相机节点
│   ├── apriltag_detector_cpp/         # TAG36H11 0/1/2 检测
│   ├── lidar_monitor_cpp/             # LaserScan 健康监视
│   ├── lidar_perception_cpp/          # 聚类、平台/墙体几何
│   ├── perception_decision_cpp/       # Tag 箱、雷达对手融合及动态排除
│   ├── stm32_link_cpp/                # 12 字节 TARGET_INFO 编码
│   ├── linux_serial_bridge_cpp/       # POSIX termios/poll 串口
│   ├── computer_sensor_interfaces/    # ROS 2 自定义消息
│   └── computer_sensor_bringup/       # XML launch 与 YAML 参数
└── tools/                             # 独立诊断工具
```

完整逐文件目录见 [`docs/DIRECTORY_TREE.md`](docs/DIRECTORY_TREE.md)。接口与验证细节见：

- [`docs/PERCEPTION_DECISION.md`](docs/PERCEPTION_DECISION.md)
- [`docs/TARGET_INFO_PROTOCOL.md`](docs/TARGET_INFO_PROTOCOL.md)
- [`docs/DEPLOYMENT_LOG.md`](docs/DEPLOYMENT_LOG.md)
- [`docs/OFFICIAL_SOURCES.md`](docs/OFFICIAL_SOURCES.md)

## Git

开发分支统一使用 `codex/` 前缀。`build/`、`install/`、`log/` 不提交；每次功能变动同步更新
`CHANGELOG.md` 与 `docs/DIRECTORY_TREE.md`。

```bash
git status --short
git diff --check
git add <明确文件>
git commit -m "feat: describe the change"
git push origin HEAD
```

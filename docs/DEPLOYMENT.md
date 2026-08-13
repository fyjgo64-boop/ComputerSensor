# Raspberry Pi 5 实机部署与验收

## 1. 一次性只读探测

在 Raspberry Pi Connect 终端粘贴：

```bash
printf '=== OS ===\n'; cat /etc/os-release
printf '=== ARCH/MODEL ===\n'; uname -m; tr -d '\0' </proc/device-tree/model; echo
printf '=== SERIAL ===\n'; ls -l /dev/serial* /dev/ttyAMA* 2>/dev/null || true
printf '=== USB SERIAL ===\n'; ls -l /dev/ttyUSB* /dev/serial/by-id/* 2>/dev/null || true; lsusb
printf '=== GPIO14/15 ===\n'; pinctrl get 14 2>/dev/null || true; pinctrl get 15 2>/dev/null || true
printf '=== OVERLAY HELP ===\n'; dtoverlay -h uart0-pi5 2>/dev/null || true
printf '=== CONSOLE ===\n'; grep -oE 'console=[^ ]+' /proc/cmdline || true
```

预期：`aarch64`/`arm64`、型号含 Raspberry Pi 5；未配置前 `/dev/ttyAMA0` 可能不存在。

## 2. 把仓库送到 Pi

当前目录是独立 Git 仓库。配置远端后，Pi 上用 `git clone`；没有远端时也可安全复制整个
`ComputerSensor` 目录（不要复制 `build/install/log`）。

## 3. 配置 GPIO14/15

```bash
cd ~/ComputerSensor
chmod +x scripts/*.sh
./scripts/preflight.sh
./scripts/configure_pi5_gpio_uart.sh
sudo reboot
```

配置脚本会在 `/boot/firmware` 建立带时间戳的备份，仅增加 `dtoverlay=uart0-pi5`，并从保持
单行格式的 `cmdline.txt` 中删除明确占用 `ttyAMA0` 的 console 参数。Pi 5 专用调试排针上的
`serial0/ttyAMA10` console 不会被误删。重启后：

```bash
cd ~/ComputerSensor
./scripts/verify_pi5_gpio_uart.sh
```

验收必须出现 `/dev/ttyAMA0`，GPIO14/15 应显示 UART0 功能，内核启动参数不得再有
`console=ttyAMA0,...`。若报告 `BOOT_UART=1`，bootloader 可能在 Linux 前向 GPIO14/15 发送
调试字节；对会执行危险命令的外设必须先按官方 EEPROM 流程处理。

## 4. 识别 N10 USB-A 串口

先拔掉其他 USB 转串口设备，仅保留 N10，运行：

```bash
./scripts/inspect_lslidar_usb.sh
ls -l /dev/serial/by-id/
# 仅当没有 by-id 时：./scripts/install_lslidar_udev_rule.sh /dev/ttyACM0
```

若存在多个 USB 串口，必须结合 `ID_VENDOR_ID`、`ID_MODEL_ID`、序列号以及插拔前后变化，
明确把 N10 的设备路径传给安装脚本。脚本不会猜测。规则安装后重新插拔 N10，验收别名存在。
GPIO14/15 的 `/dev/ttyAMA0` 始终留给 STM32。

本机实测同规格 N10 USB 串口为 `1a86:55d4`、`cdc_acm` 驱动、`/dev/ttyACM0`。车载旧雷达
序列号是 `5A6C071036`；2026-08-14 因车辆不在现场，临时接入同规格台架雷达，序列号是
`5B8E675086`。两者各自的稳定路径均位于 `/dev/serial/by-id/`。启动脚本不会硬编码某一台设备的
序列号：优先用 `/dev/lslidar_n10`，否则只在恰好存在一个匹配 `1a86:55d4` 的 by-id 设备时选择；
仍统一映射为容器内 `/dev/lslidar_n10`，不依赖 `ttyACM0` 编号。若同时连接两台相同设备，必须
先安装带序列号的 udev 规则或显式设置 `LIDAR_DEVICE_SOURCE`。

## 5. 安装和构建

Raspberry Pi OS 64 位：

```bash
./scripts/install_docker_debian.sh
# Docker Hub 直连受限时，只为本次拉取启用树莓派本机代理：
./scripts/pull_kilted_with_temporary_proxy.sh http://127.0.0.1:7897
# 构建阶段同样仅临时传入代理；不写系统全局代理：
BUILD_PROXY=http://127.0.0.1:7897 ./scripts/run_docker.sh
```

构建脚本会从厂商官方仓库导入固定提交并应用 Kilted/C++17 兼容调整。首次构建 OpenCV/PCL 会
耗时并需要足够存储空间。确保 Pi 5 有可靠电源和散热。

## 6. 运行

先按设备实际值修改 `src/computer_sensor_bringup/config/sensors.yaml`，再执行：

```bash
./scripts/run_docker.sh
```

摄像头发布方必须提供 `/camera/image_raw` 与有效 `/camera/camera_info`。N10 驱动应发布
`/scan`。若暂时只测试某一部分：

```bash
ros2 launch computer_sensor_bringup sensors.launch.xml use_serial_bridge:=false
ros2 launch computer_sensor_bringup sensors.launch.xml use_lidar_driver:=false
ros2 launch computer_sensor_bringup sensors.launch.xml use_lidar_monitor:=false
```

N10 验收：

```bash
ros2 node list
ros2 topic info /scan --verbose
ros2 topic hz /scan
ros2 topic echo /scan --once
```

## 7. STM32 串口回环验收

断电接线：GPIO14/物理 pin 8 与 GPIO15/物理 pin 10 短接，仅用于回环测试。上电运行桥后：

```bash
ros2 topic pub --once /serial/tx std_msgs/msg/UInt8MultiArray "{data: [65, 66, 67]}"
ros2 topic echo --once /serial/rx
```

应收到 `[65, 66, 67]`。测试完成后断电拆除短接，再连接实际 3.3 V 串口设备。

## 实机状态

当前已通过专用 SSH 密钥接入树莓派，逐项执行结果记录在 `docs/DEPLOYMENT_LOG.md`。计划步骤不能
代替该日志中的实测结果；未完成的硬件闭环仍会明确标注为未验收。

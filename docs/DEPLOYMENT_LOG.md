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

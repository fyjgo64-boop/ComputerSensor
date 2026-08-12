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

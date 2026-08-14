# Raspberry Pi 5 启动 STM32 `TARGET_INFO` 链路

## 启动

```bash
ssh fighter@raspberrypi.local
cd ~/ComputerSensor
./scripts/start_stm32_link.sh
```

脚本启动三个 ROS 2 Kilted C++ 节点：

- `perception_decision`：正式融合 AprilTag 与雷达聚类，按 50 Hz 发布目标或安全空目标；
- `stm32_target_encoder`：生成 12 字节 `TARGET_INFO`；
- `linux_serial_bridge`：使用 Linux `termios/poll/read/write` 写入 `/dev/ttyAMA0`。

## 检查

```bash
pinctrl get 14
pinctrl get 15
stty -F /dev/ttyAMA0 -a | head -2

docker exec computer-sensor-stm32-link bash -lc '
  source /opt/ros/kilted/setup.bash
  source /workspaces/ComputerSensor/install/setup.bash
  ros2 node list
  ros2 topic echo /perception/target_info --once
  ros2 topic echo /serial/tx --once
  ros2 topic hz /serial/tx'
```

## 本次真实验收

2026-08-13 实测 GPIO14=`TXD0`、GPIO15=`RXD0`，串口为 115200 8N1，发送频率
50.002 Hz。STM32 CMSIS-DAP 在同一硬件链路上读到 150 个合法帧，解析结果为对手、-32°、
780 mm、置信度 94，CRC/格式/序号错误均为 0。因此已确认数据真实经过 Raspberry Pi 5
GPIO14 → STM32 USART3_RX，而非只在树莓派 ROS 图内循环。

上面的 2026-08-13 记录是协议模拟阶段的跨板实测。当前默认已经切换为正式融合节点；
`USE_TARGET_SIMULATOR=1 ./scripts/start_stm32_link.sh` 仅保留用于无传感器台架测试，并会关闭融合节点。

## 停止

```bash
docker stop computer-sensor-stm32-link
```

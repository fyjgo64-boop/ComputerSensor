# 树莓派 5 → STM32 `TARGET_INFO` 协议

## 边界与数据流

树莓派负责相机/雷达感知、目标选择以及方向和距离估计；STM32 负责运动控制和执行。
比赛通信方向固定为树莓派 GPIO14/TX → STM32 USART3/RX。当前仅启用模拟目标，后续真实感知节点只需替换
`/perception/target_info` 的发布者，串口编码器保持不变。

```text
target_info_simulator (当前，50 Hz)
          │ /perception/target_info
          ▼
stm32_target_encoder (12-byte TARGET_INFO)
          │ /serial/tx
          ▼
linux_serial_bridge ── /dev/ttyAMA0 ── GPIO14/TX ── STM32 USART3/RX
```

## 12 字节帧

| 偏移 | 字段 | 长度 | 编码 |
|---:|---|---:|---|
| 0 | HEADER0 | 1 | `0xA5` |
| 1 | HEADER1 | 1 | `0x5A` |
| 2 | TYPE | 1 | `0x10` (`TARGET_INFO`) |
| 3 | SEQ | 1 | 每帧加一，`uint8` 自然回绕 |
| 4 | TARGET | 1 | 0 无目标、1 对手、2 得分点、3 躲避点、4 障碍物 |
| 5–6 | BEARING | 2 | `int16` 小端，角度；左正右负，合法范围 `[-180, 180]` |
| 7–8 | DISTANCE | 2 | `uint16` 小端，毫米；未知为 `0xFFFF` |
| 9 | CONFIDENCE | 1 | `0..100` |
| 10 | FLAGS | 1 | bit0 目标、bit1 方位、bit2 距离、bit3 稳定，bit4..7 必须为 0 |
| 11 | CRC8 | 1 | 覆盖字节 0..10 |

CRC 采用项目固定参数：CRC-8/SMBUS，`poly=0x07`、`init=0x00`、`refin=false`、
`refout=false`、`xorout=0x00`。例如序号 `0x37`、对手、`-32°`、`780 mm`、置信度
`94`、flags `0x0F` 的完整帧为：

```text
A5 5A 10 37 01 E0 FF 0C 03 5E 0F 2A
```

## 时序和失效策略

- 正常发送周期为 20 ms（50 Hz），无目标也持续发送 `TARGET_NONE`。
- STM32 收到合法 CRC 和合法字段后原子更新 `PiTargetState_t`。
- 超过 200 ms 未收到合法帧时，仅将 `frame_fresh=false`、`target_valid=false`；不触发系统故障，
  也不直接修改任何电机命令。
- 本协议不含心跳、PONG 或 STM32 → 树莓派比赛状态帧。

## 当前模拟值

`TARGET_OPPONENT`、`bearing=-32°`、`distance=780 mm`、`confidence=94`、`flags=0x0F`。
模拟节点和协议编码器分离，便于以后由 AprilTag/雷达融合节点接管同一个语义话题。

# 树莓派 5 → STM32 `TARGET_INFO` 协议

## 边界与数据流

树莓派负责相机/雷达感知、目标选择以及方向和距离估计；STM32 负责运动控制和执行。
比赛通信方向固定为树莓派 GPIO14/TX → STM32 USART3/RX。正式链路由 AprilTag 与雷达聚类融合节点
发布 `/perception/target_info`；模拟器默认关闭，只能通过显式测试开关启用，串口编码器保持不变。

```text
AprilTag 0/1/2 ─┐
                ├─ perception_decision (50 Hz，跨类别近目标优先)
雷达几何聚类 ───┘             │ /perception/target_info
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
| 10 | FLAGS | 1 | bit0 目标、bit1 方位、bit2 距离、bit3 已对准且可推确认，bit4..7 必须为 0 |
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
- 超过 200 ms 未收到合法帧时，STM32 将 `frame_fresh=false`、`target_valid=false`；若 Pi 已经接管
  目标动作则停车等待，避免恢复成盲目前进。
- 本协议不含心跳、PONG 或 STM32 → 树莓派比赛状态帧。

## 正式感知语义

- 仅 Tag36h11 ID 0/1/2 参与可推目标决策，匹配成功发布 `TARGET_SCORE`。
- 相机提供目标类别与方位；雷达聚类提供毫米级距离和最终方位，角度门限内做关联。
- 同时匹配多个可推目标时，以雷达实测距离最近者优先；等距时再比较角度误差和 Tag ID。
- 未与任何可见 TAG 关联的有效非墙体、非杂波雷达聚类发布 `TARGET_OPPONENT`；与现场排除 TAG
  关联的聚类发布 `TARGET_AVOID`，并且绝不设置 stable。雷达安装高度可能只看到局部轮廓，因此
  不以完整 300 mm 宽度为硬门限；
  二维雷达不能验证重量。得分箱和对手同时出现时仍选择实测距离最近者。
- 最近物体偏离正前方超过 8° 时 flags 为 `0x07`，STM32 只能依据 bearing 转向；进入 8° 并连续
  3 次新鲜融合更新确认仍不是被排除 TAG 后，才置 bit3，flags 变为 `0x0F`。转向后若识别出被排除
  TAG，立即切换为 `TARGET_AVOID`。STM32 还必须结合自身底盘安全条件，不能把单独的 target 类型
  当作推车命令。
- 任一传感器超时、时间不同步或没有有效匹配时，持续发布 `TARGET_NONE`，距离为 `0xFFFF`，
  flags 为 0；不会沿用旧目标。
- `simulated=false`。只有设置 `USE_TARGET_SIMULATOR=1` 的台架测试才启用模拟发布器；此时必须
  同时关闭正式决策节点，避免两个发布者争用同一语义话题。

融合细节和标定要求见 `PERCEPTION_DECISION.md`。

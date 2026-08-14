# AprilTag 与雷达聚类融合决策

## 目标与安全边界

`perception_decision_cpp` 是 ROS 2 Kilted/C++17 功能包。它只决定“当前目标在哪里、属于哪一类”，
不直接控制电机：AprilTag36h11 ID 0/1/2 确认可推箱子，N10 几何聚类给出真实距离并识别没有
TAG 的对手机器人，最终生成现有
`TargetInfo` 并经 12 字节串口协议送往 STM32。STM32 仍是唯一运动控制与安全决策端。

```text
/apriltag/detections ──┐
                       ├─ 角度关联、近目标优先、超时保护 ── /perception/target_info
/lidar/objects ────────┘                                      │
                                                              ▼
                                                编码器 → GPIO14/UART → STM32
```

## 坐标与关联

- 遵守 REP-103：机器人 `base_link` 的 `+x` 向前、`+y` 向左、偏航角逆时针为正。
- 相机已标定时，光学坐标 `x` 向右、`z` 向前，Tag 方位计算为
  `camera_yaw_offset - atan2(x, z)`，因此左为正。
- 未标定时使用 Tag 中心相对画面中心的像素偏差和配置的水平视场角近似方位；这只用于联调，
  正式比赛必须填入实测相机内参、水平视场角和安装偏航角。
- 对每个 0/1/2 Tag，在 `association_max_angle_deg` 内寻找有效雷达聚类；距离超出范围或点数不足
  的聚类会被拒绝。
- 上游 `platform_object_detector` 要求 `/lidar/platform_state=true`；未确认车辆在台面上时输出空数组。
  上台后剔除墙体和杂波，剩余每个有效聚类都进入决策；没有与任何 TAG 关联的聚类作为
  `TARGET_OPPONENT`。受安装高度影响，不设置 300 mm 完整宽度门限，最少要求 3 个点。二维雷达
  无法验证目标是否不超过 4 kg。
- 现场排除的 TAG 仍参加“箱子占用”关联，并生成永不置 stable 的 `TARGET_AVOID`；因此不会作为
  `TARGET_SCORE`，也不会误分类为对手。STM32 收到后朝该目标相反方向转开。
- `TARGET_AVOID`、`TARGET_SCORE` 与 `TARGET_OPPONENT` 候选统一按雷达距离选最近者；等距时按
  安全优先顺序选择禁撞箱、可推箱、无 TAG 对手。
- 目标超过正前方 `push_ready_max_bearing_deg` 时保持 valid/bearing/distance，但不设置 stable，供
  STM32 只做转向；进入门限并连续确认后才设置 stable。若转向后识别出被排除 TAG，立即切换为
  `TARGET_AVOID`，不能取得 stable。

默认参数：角度门限 12°、距离 0.12–4.5 m、至少 3 个雷达点、Tag/雷达各 250 ms 超时、
两消息时间差不超过 150 ms、可推对准门限 8°、门限内连续 3 次新鲜融合更新才设置 stable 位。输出
固定 50 Hz、QoS 为 Reliable + KeepLast(1)，防止串口发送积压的历史决策。

## 运行

装车时推荐一键启动完整正式链路：

```bash
cd ~/ComputerSensor
./scripts/start_sensor_fusion.sh
docker logs -f computer-sensor-fusion
```

也可用统一 launch 启动传感器和决策节点：

```bash
source /opt/ros/kilted/setup.bash
source ~/ComputerSensor/install/setup.bash
ros2 launch computer_sensor_bringup sensors.launch.xml
```

检查正式输出：

```bash
ros2 topic echo /perception/target_info
ros2 topic hz /perception/target_info
ros2 topic echo /serial/tx --once
```

仅在没有实物传感器的台架协议测试中使用：

```bash
USE_TARGET_SIMULATOR=1 ./scripts/start_stm32_link.sh
```

脚本会关闭正式融合节点再启用模拟器，避免双发布者。正式启动不设置该变量。

## 上车前必须标定

1. 用实际分辨率标定相机，并在 `sensors.yaml` 填写相机矩阵和畸变参数。
2. 实测并填写 `camera_horizontal_fov_deg`、`camera_yaw_offset_deg`。
3. 实测 N10 相对 `base_link` 的 `lidar_x/y/yaw_offset`。
4. 用放在已知角度和距离处的 120 mm Tag 箱验证角度符号、距离和关联门限。
5. 遮住 Tag、拔掉或阻挡雷达分别验证 250 ms 后输出立即变成安全的 `TARGET_NONE`。
6. STM32 只能在 target 为 `TARGET_SCORE`/`TARGET_OPPONENT`、valid/stable 均为 1 且自身底盘安全
   条件满足时进入推进行为；stable 为 0 时只允许按 bearing 转向。

未完成这些标定时，软件能安全地运行和拒绝陈旧数据，但不能声称方位具有比赛所需精度。
## 现场动态排除 TAG

正式栈运行时可通过 `excluded_tag_id` 参数排除一个目标 ID：`-1` 表示不排除，`0`、`1`、`2`
分别排除对应 TAG。参数通过 ROS 2 参数服务动态更新，不需要重启节点；改变后立即清空旧匹配，
随后只有未排除的 ID 能成为得分目标。被排除 ID 仍用于标记对应雷达聚类是箱子，并输出
`TARGET_AVOID` 让 STM32 转开，避免误判成对手或继续盲目前进。

```bash
cd ~/ComputerSensor
./scripts/set_excluded_tag.sh          # 一次性菜单
./scripts/set_excluded_tag.sh 1        # 排除 TAG 1
./scripts/set_excluded_tag.sh none     # 恢复全部
./scripts/set_excluded_tag.sh status   # 查看设置
```

脚本在参数请求完成后退出，不创建常驻进程。检测节点仍发布并显示被排除的 TAG；排除只作用于
发送给 STM32 的目标选择。

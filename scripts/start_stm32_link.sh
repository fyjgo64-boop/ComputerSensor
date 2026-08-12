#!/usr/bin/env bash
set -euo pipefail

workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
image=computer-sensor:kilted-opencv-4.10
device=/dev/ttyAMA0

[[ -c "${device}" ]] || { echo "ERROR: ${device} is unavailable." >&2; exit 2; }
device_gid="$(stat -Lc '%g' "${device}")"

docker rm -f computer-sensor-stm32-link >/dev/null 2>&1 || true
docker run --detach --name computer-sensor-stm32-link \
  --network host --ipc host \
  --user "$(id -u):$(id -g)" --group-add "${device_gid}" \
  --device "${device}:${device}" \
  --env "ROS_DOMAIN_ID=${ROS_DOMAIN_ID:-0}" --env HOME=/tmp/computersensor-home \
  --volume "${workspace}:/workspaces/ComputerSensor" \
  --workdir /workspaces/ComputerSensor \
  "${image}" bash -lc \
  'source /opt/ros/kilted/setup.bash; \
   source .cache/stm32_link_install/setup.bash; \
   exec ros2 run stm32_link_cpp stm32_link_node \
     --ros-args --params-file src/computer_sensor_bringup/config/sensors.yaml' \
  >/dev/null

docker exec --detach computer-sensor-stm32-link bash -lc \
  'source /opt/ros/kilted/setup.bash; \
   source /workspaces/ComputerSensor/.cache/stm32_link_install/setup.bash; \
   exec ros2 run linux_serial_bridge_cpp linux_serial_bridge_node \
     --ros-args --params-file /workspaces/ComputerSensor/src/computer_sensor_bringup/config/sensors.yaml'

echo "STM32 ROS 2 serial link started on ${device} at 115200 8N1."

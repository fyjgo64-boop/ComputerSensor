#!/usr/bin/env bash
set -euo pipefail

workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
image=computer-sensor:kilted-opencv-4.10
device=/dev/ttyAMA0
use_simulator="${USE_TARGET_SIMULATOR:-0}"

[[ -c "${device}" ]] || { echo "ERROR: ${device} is unavailable." >&2; exit 2; }
[[ "${use_simulator}" == 0 || "${use_simulator}" == 1 ]] || {
  echo "ERROR: USE_TARGET_SIMULATOR must be 0 or 1." >&2
  exit 64
}
device_gid="$(stat -Lc '%g' "${device}")"

docker rm -f computer-sensor-stm32-link >/dev/null 2>&1 || true
docker run --detach --name computer-sensor-stm32-link \
  --network host --ipc host \
  --user "$(id -u):$(id -g)" --group-add "${device_gid}" \
  --device "${device}:${device}" \
  --env "ROS_DOMAIN_ID=${ROS_DOMAIN_ID:-0}" --env HOME=/tmp/computersensor-home \
  --env "USE_TARGET_SIMULATOR=${use_simulator}" \
  --volume "${workspace}:/workspaces/ComputerSensor" \
  --workdir /workspaces/ComputerSensor \
  "${image}" bash -lc \
  'source /opt/ros/kilted/setup.bash; \
   source install/setup.bash; \
   if [[ "${USE_TARGET_SIMULATOR}" == 1 ]]; then \
     use_simulator=true; use_fusion=false; mode=SIMULATOR; \
   else \
     use_simulator=false; use_fusion=true; mode=FUSION; \
   fi; \
   echo "Starting STM32 TARGET_INFO mode=${mode}"; \
   exec ros2 launch computer_sensor_bringup stm32_link.launch.xml \
     use_simulator:=${use_simulator} use_perception_decision:=${use_fusion}' \
  >/dev/null

if [[ "${use_simulator}" == 1 ]]; then
  echo "WARNING: simulated TARGET_INFO started at 50 Hz on ${device}, 115200 8N1."
else
  echo "Production Tag+LiDAR fusion TARGET_INFO started at 50 Hz on ${device}, 115200 8N1."
fi

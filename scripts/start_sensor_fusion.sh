#!/usr/bin/env bash
set -euo pipefail

workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
image=computer-sensor:kilted-opencv-4.10
stm32_device=/dev/ttyAMA0
camera_device=/dev/video0

[[ -c "${stm32_device}" ]] || { echo "ERROR: ${stm32_device} is unavailable." >&2; exit 2; }
[[ -c "${camera_device}" ]] || { echo "ERROR: ${camera_device} is unavailable." >&2; exit 3; }

if [[ -e /dev/lslidar_n10 ]]; then
  lidar_device=/dev/lslidar_n10
else
  mapfile -t lidar_candidates < <(
    find /dev/serial/by-id -maxdepth 1 -type l \
      -name 'usb-1a86_USB_Single_Serial_*-if00' -print 2>/dev/null | sort
  )
  if [[ "${#lidar_candidates[@]}" -eq 1 ]]; then
    lidar_device="${lidar_candidates[0]}"
  else
    echo "ERROR: cannot identify N10 uniquely; expected exactly one matching USB device." >&2
    printf 'candidate: %s\n' "${lidar_candidates[@]:-none}" >&2
    exit 4
  fi
fi

stm32_real="$(readlink -f "${stm32_device}")"
lidar_real="$(readlink -f "${lidar_device}")"
[[ -c "${lidar_real}" ]] || { echo "ERROR: N10 device is unavailable: ${lidar_device}" >&2; exit 5; }
[[ "${stm32_real}" != "${lidar_real}" ]] || {
  echo "ERROR: STM32 and N10 resolve to the same character device." >&2
  exit 6
}

docker rm -f computer-sensor-fusion >/dev/null 2>&1 || true
docker run --detach --name computer-sensor-fusion \
  --network host --ipc host \
  --user "$(id -u):$(id -g)" \
  --group-add "$(stat -Lc '%g' "${stm32_device}")" \
  --group-add "$(stat -Lc '%g' "${camera_device}")" \
  --group-add "$(stat -Lc '%g' "${lidar_device}")" \
  --device "${stm32_device}:${stm32_device}" \
  --device "${camera_device}:${camera_device}" \
  --device "${lidar_device}:/dev/lslidar_n10" \
  --env "ROS_DOMAIN_ID=${ROS_DOMAIN_ID:-0}" --env HOME=/tmp/computersensor-home \
  --volume "${workspace}:/workspaces/ComputerSensor" \
  --workdir /workspaces/ComputerSensor \
  "${image}" bash -lc \
  'source /opt/ros/kilted/setup.bash; source install/setup.bash; \
   exec ros2 launch computer_sensor_bringup sensors.launch.xml \
     use_target_simulator:=false use_perception_decision:=true'

echo "Production camera + N10 + fusion + STM32 stack started."
echo "STM32=${stm32_real}; N10=${lidar_real}; camera=${camera_device}."
echo "Inspect: docker logs -f computer-sensor-fusion"

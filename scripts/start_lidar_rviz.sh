#!/usr/bin/env bash
set -euo pipefail

workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
image=computer-sensor:kilted-opencv-4.10
display="${DISPLAY:-:0}"
xauthority="${XAUTHORITY:-${HOME}/.Xauthority}"
rviz_config="${workspace}/config/lslidar_n10.rviz"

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
    echo "ERROR: cannot identify N10 uniquely; set up /dev/lslidar_n10 or leave exactly one matching device." >&2
    printf 'candidate: %s\n' "${lidar_candidates[@]:-none}" >&2
    exit 2
  fi
fi

[[ -S /tmp/.X11-unix/X0 ]] || { echo "ERROR: XWayland display :0 is unavailable." >&2; exit 3; }
[[ -r "${xauthority}" ]] || { echo "ERROR: Xauthority is unreadable: ${xauthority}" >&2; exit 4; }
[[ -r "${rviz_config}" ]] || { echo "ERROR: RViz config is unreadable: ${rviz_config}" >&2; exit 5; }

lidar_gid="$(stat -Lc '%g' "${lidar_device}")"
docker rm -f computer-sensor-lidar computer-sensor-rviz >/dev/null 2>&1 || true

docker run --detach --name computer-sensor-lidar \
  --network host --ipc host \
  --user "$(id -u):$(id -g)" --group-add "${lidar_gid}" \
  --device "${lidar_device}:/dev/lslidar_n10" \
  --env "ROS_DOMAIN_ID=${ROS_DOMAIN_ID:-0}" --env HOME=/tmp/computersensor-home \
  --volume "${workspace}:/workspaces/ComputerSensor" \
  --workdir /workspaces/ComputerSensor \
  "${image}" bash -lc \
  'source /opt/ros/kilted/setup.bash; source install/setup.bash; \
   exec ros2 launch /workspaces/ComputerSensor/src/computer_sensor_bringup/launch/lidar.launch.xml \
     lidar_params_file:=/workspaces/ComputerSensor/src/computer_sensor_bringup/config/lslidar_n10.yaml \
     monitor_params_file:=/workspaces/ComputerSensor/src/computer_sensor_bringup/config/sensors.yaml'

docker run --detach --name computer-sensor-rviz \
  --network host --ipc host \
  --user "$(id -u):$(id -g)" \
  --env "ROS_DOMAIN_ID=${ROS_DOMAIN_ID:-0}" \
  --env "DISPLAY=${display}" --env XAUTHORITY=/tmp/.Xauthority \
  --volume /tmp/.X11-unix:/tmp/.X11-unix:rw \
  --volume "${xauthority}:/tmp/.Xauthority:ro" \
  --volume "${workspace}:/workspaces/ComputerSensor" \
  --workdir /workspaces/ComputerSensor \
  "${image}" bash -lc \
  'source /opt/ros/kilted/setup.bash; exec rviz2 -d /workspaces/ComputerSensor/config/lslidar_n10.rviz'

echo "N10 driver and RViz2 started; RViz topic=/scan, fixed_frame=laser_link."

#!/usr/bin/env bash
set -euo pipefail

workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
image=computer-sensor:kilted-opencv-4.10
display="${DISPLAY:-:0}"
xauthority="${XAUTHORITY:-${HOME}/.Xauthority}"
rviz_config="${workspace}/config/lslidar_n10.rviz"
fusion_running="$(
  docker inspect -f '{{.State.Running}}' computer-sensor-fusion 2>/dev/null || true
)"

if [[ "${fusion_running}" != true ]]; then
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
      echo "ERROR: cannot identify N10 uniquely; expected exactly one matching device." >&2
      printf 'candidate: %s\n' "${lidar_candidates[@]:-none}" >&2
      exit 2
    fi
  fi
fi

[[ -S /tmp/.X11-unix/X0 ]] || { echo "ERROR: XWayland display :0 is unavailable." >&2; exit 3; }
[[ -r "${xauthority}" ]] || { echo "ERROR: Xauthority is unreadable: ${xauthority}" >&2; exit 4; }
[[ -r "${rviz_config}" ]] || { echo "ERROR: RViz config is unreadable: ${rviz_config}" >&2; exit 5; }

docker rm -f computer-sensor-rviz >/dev/null 2>&1 || true

if [[ "${fusion_running}" != true ]]; then
  lidar_gid="$(stat -Lc '%g' "${lidar_device}")"
  docker rm -f computer-sensor-lidar >/dev/null 2>&1 || true
  docker run --detach --name computer-sensor-lidar \
    --network host --ipc host \
    --user "$(id -u):$(id -g)" --group-add "${lidar_gid}" \
    --device "${lidar_device}:/dev/lslidar_n10" \
    --env "ROS_DOMAIN_ID=${ROS_DOMAIN_ID:-0}" --env HOME=/tmp/computersensor-home \
    --volume "${workspace}:/workspaces/ComputerSensor" \
    --workdir /workspaces/ComputerSensor \
    "${image}" bash -lc \
    'source /opt/ros/kilted/setup.bash; source install/setup.bash; \
     exec ros2 launch computer_sensor_bringup lidar.launch.xml'
fi

gpu_args=()
for gpu_device in /dev/dri/card0 /dev/dri/card1 /dev/dri/renderD128; do
  if [[ -c "${gpu_device}" ]]; then
    gpu_args+=(--device "${gpu_device}:${gpu_device}")
    gpu_args+=(--group-add "$(stat -Lc '%g' "${gpu_device}")")
  fi
done

docker run --detach --name computer-sensor-rviz \
  --network host --ipc host \
  --user "$(id -u):$(id -g)" \
  "${gpu_args[@]}" \
  --env "ROS_DOMAIN_ID=${ROS_DOMAIN_ID:-0}" \
  --env "DISPLAY=${display}" --env XAUTHORITY=/tmp/.Xauthority \
  --volume /tmp/.X11-unix:/tmp/.X11-unix:rw \
  --volume "${xauthority}:/tmp/.Xauthority:ro" \
  --volume "${workspace}:/workspaces/ComputerSensor" \
  --workdir /workspaces/ComputerSensor \
  "${image}" bash -lc \
  'source /opt/ros/kilted/setup.bash; exec rviz2 -d /workspaces/ComputerSensor/config/lslidar_n10.rviz'

if [[ "${fusion_running}" == true ]]; then
  echo "Existing fusion stack detected; RViz2-only viewer started without a duplicate N10 driver."
else
  echo "N10 driver and RViz2 started."
fi
echo "RViz topic=/scan, fixed_frame=laser_link, QoS=Best Effort."

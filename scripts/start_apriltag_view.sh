#!/usr/bin/env bash
set -euo pipefail

workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
image=computer-sensor:kilted-opencv-4.10
display="${DISPLAY:-:0}"
xauthority="${XAUTHORITY:-${HOME}/.Xauthority}"

[[ -S /tmp/.X11-unix/X0 ]] || { echo "ERROR: XWayland display :0 is unavailable." >&2; exit 2; }
[[ -r "${xauthority}" ]] || { echo "ERROR: Xauthority is unreadable: ${xauthority}" >&2; exit 3; }
[[ -c /dev/video0 ]] || { echo "ERROR: /dev/video0 is unavailable." >&2; exit 4; }

docker rm -f computer-sensor-apriltag-view >/dev/null 2>&1 || true

docker run --detach --network host --ipc host \
  --name computer-sensor-apriltag-view \
  --user "$(id -u):$(id -g)" --group-add "$(stat -c '%g' /dev/video0)" \
  --env "DISPLAY=${display}" --env "XAUTHORITY=/tmp/.Xauthority" \
  --volume /tmp/.X11-unix:/tmp/.X11-unix:rw \
  --volume "${xauthority}:/tmp/.Xauthority:ro" \
  --volume "${workspace}:/workspaces/ComputerSensor" \
  --device /dev/video0:/dev/video0 \
  --workdir /workspaces/ComputerSensor \
  "${image}" bash -lc '
    source /opt/ros/kilted/setup.bash
    source /workspaces/ComputerSensor/.cache/apriltag_latency_install/setup.bash
    params=/workspaces/ComputerSensor/src/computer_sensor_bringup/config/sensors.yaml
    exec_prefix="taskset -c 0,1"
    ${exec_prefix} ros2 run usb_camera_cpp usb_camera_node --ros-args --params-file "${params}" &
    camera_pid=$!
    trap "kill ${camera_pid} 2>/dev/null || true" EXIT INT TERM
    ${exec_prefix} ros2 run apriltag_detector_cpp apriltag_detector_node --ros-args \
      --params-file "${params}" -p show_window:=true
  '

echo "AprilTag window started on ${display}."
echo "Targets: TAG36H11 IDs 0,1,2; physical edge: 120 mm."
echo "Close: docker stop computer-sensor-apriltag-view"

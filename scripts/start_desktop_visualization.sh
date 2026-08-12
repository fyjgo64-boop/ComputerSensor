#!/usr/bin/env bash
set -euo pipefail

workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
image=computer-sensor:kilted-opencv-4.10
display="${DISPLAY:-:0}"
xauthority="${XAUTHORITY:-${HOME}/.Xauthority}"

[[ -S /tmp/.X11-unix/X0 ]] || { echo "ERROR: XWayland display :0 is unavailable." >&2; exit 2; }
[[ -r "${xauthority}" ]] || { echo "ERROR: Xauthority is unreadable: ${xauthority}" >&2; exit 3; }
[[ -c /dev/video0 ]] || { echo "ERROR: /dev/video0 is unavailable." >&2; exit 4; }

docker rm -f computer-sensor-rviz computer-sensor-opencv-viewer >/dev/null 2>&1 || true

common=(
  --detach --network host --ipc host
  --user "$(id -u):$(id -g)" --group-add "$(stat -c '%g' /dev/video0)"
  --env "DISPLAY=${display}" --env "XAUTHORITY=/tmp/.Xauthority"
  --volume /tmp/.X11-unix:/tmp/.X11-unix:rw
  --volume "${xauthority}:/tmp/.Xauthority:ro"
  --volume "${workspace}:/workspaces/ComputerSensor"
  --workdir /workspaces/ComputerSensor
)

docker run "${common[@]}" --name computer-sensor-rviz \
  "${image}" bash -lc 'source /opt/ros/kilted/setup.bash; exec rviz2'

docker run "${common[@]}" --name computer-sensor-opencv-viewer \
  --device /dev/video0:/dev/video0 \
  "${image}" bash -lc \
  'c++ -std=c++17 tools/opencv_native_viewer.cpp -o /tmp/opencv_native_viewer \
    -I/opt/opencv-4.10/include/opencv4 \
    -L/opt/opencv-4.10/lib -Wl,-rpath,/opt/opencv-4.10/lib \
    -lopencv_highgui -lopencv_videoio -lopencv_imgcodecs -lopencv_imgproc -lopencv_core && \
    exec /tmp/opencv_native_viewer /dev/video0'

echo "RViz2 and native OpenCV windows started on ${display}."

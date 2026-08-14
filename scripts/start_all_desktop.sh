#!/usr/bin/env bash
set -euo pipefail

workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export DISPLAY="${DISPLAY:-:0}"
export XAUTHORITY="${XAUTHORITY:-${HOME}/.Xauthority}"
export SHOW_APRILTAG_WINDOW=1

# Remove only obsolete/standalone viewers; the production stack owns camera and N10.
docker rm -f computer-sensor-apriltag-view computer-sensor-opencv-viewer \
  computer-sensor-lidar >/dev/null 2>&1 || true

"${workspace}/scripts/start_sensor_fusion.sh"
"${workspace}/scripts/start_lidar_rviz.sh"

echo "All production nodes are running with AprilTag and RViz2 windows."
echo "Stop: docker rm -f computer-sensor-rviz computer-sensor-fusion"

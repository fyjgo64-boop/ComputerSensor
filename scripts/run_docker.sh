#!/usr/bin/env bash
set -euo pipefail
workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${workspace}"
export LOCAL_UID="$(id -u)"
export LOCAL_GID="$(id -g)"
export SERIAL_GID="$(stat -c '%g' /dev/ttyAMA0 2>/dev/null || getent group dialout | cut -d: -f3 || echo 20)"
export VIDEO_GID="$(stat -c '%g' /dev/video0 2>/dev/null || getent group video | cut -d: -f3 || echo 44)"
docker compose build
docker compose run --rm computer-sensor bash -lc \
  './scripts/build_workspace.sh && source install/setup.bash && ros2 launch computer_sensor_bringup sensors.launch.xml'

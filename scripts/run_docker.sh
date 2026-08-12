#!/usr/bin/env bash
set -euo pipefail
workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${workspace}"
export LOCAL_UID="$(id -u)"
export LOCAL_GID="$(id -g)"
export SERIAL_GID="$(stat -c '%g' /dev/ttyAMA0 2>/dev/null || getent group dialout | cut -d: -f3 || echo 20)"
export LIDAR_GID="$(stat -Lc '%g' /dev/lslidar_n10 2>/dev/null || getent group dialout | cut -d: -f3 || echo 20)"
export VIDEO_GID="$(stat -c '%g' /dev/video0 2>/dev/null || getent group video | cut -d: -f3 || echo 44)"

if [[ ! -c /dev/ttyAMA0 ]]; then
  echo "ERROR: STM32 UART /dev/ttyAMA0 is absent. Configure uart0-pi5 and reboot." >&2
  exit 2
fi
if [[ ! -e /dev/lslidar_n10 ]]; then
  echo "ERROR: N10 alias /dev/lslidar_n10 is absent. Run install_lslidar_udev_rule.sh." >&2
  exit 3
fi
if [[ "$(readlink -f /dev/ttyAMA0)" == "$(readlink -f /dev/lslidar_n10)" ]]; then
  echo "ERROR: STM32 UART and N10 unexpectedly resolve to the same device." >&2
  exit 4
fi
docker compose build
docker compose run --rm computer-sensor bash -lc \
  './scripts/build_workspace.sh && source install/setup.bash && ros2 launch computer_sensor_bringup sensors.launch.xml'

#!/usr/bin/env bash
set -euo pipefail
workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${workspace}"
export LOCAL_UID="$(id -u)"
export LOCAL_GID="$(id -g)"
export SERIAL_GID="$(stat -c '%g' /dev/ttyAMA0 2>/dev/null || getent group dialout | cut -d: -f3 || echo 20)"
export VIDEO_GID="$(stat -c '%g' /dev/video0 2>/dev/null || getent group video | cut -d: -f3 || echo 44)"

if [[ -z "${LIDAR_DEVICE_SOURCE:-}" ]]; then
  preferred="/dev/serial/by-id/usb-1a86_USB_Single_Serial_5A6C071036-if00"
  if [[ -e "${preferred}" ]]; then
    export LIDAR_DEVICE_SOURCE="${preferred}"
  elif [[ -e /dev/lslidar_n10 ]]; then
    export LIDAR_DEVICE_SOURCE=/dev/lslidar_n10
  else
    mapfile -t lidar_candidates < <(find /dev/serial/by-id -maxdepth 1 -type l -print 2>/dev/null | sort)
    if [[ "${#lidar_candidates[@]}" -eq 1 ]]; then
      export LIDAR_DEVICE_SOURCE="${lidar_candidates[0]}"
    else
      echo "ERROR: cannot identify N10 uniquely; set LIDAR_DEVICE_SOURCE to its /dev/serial/by-id path." >&2
      printf 'candidate: %s\n' "${lidar_candidates[@]:-none}" >&2
      exit 3
    fi
  fi
fi
export LIDAR_GID="$(stat -Lc '%g' "${LIDAR_DEVICE_SOURCE}" 2>/dev/null || getent group dialout | cut -d: -f3 || echo 20)"

if [[ ! -c /dev/ttyAMA0 ]]; then
  echo "ERROR: STM32 UART /dev/ttyAMA0 is absent. Configure uart0-pi5 and reboot." >&2
  exit 2
fi
if [[ ! -e "${LIDAR_DEVICE_SOURCE}" ]]; then
  echo "ERROR: N10 device ${LIDAR_DEVICE_SOURCE} is absent." >&2
  exit 3
fi
if [[ "$(readlink -f /dev/ttyAMA0)" == "$(readlink -f "${LIDAR_DEVICE_SOURCE}")" ]]; then
  echo "ERROR: STM32 UART and N10 unexpectedly resolve to the same device." >&2
  exit 4
fi
run_command='./scripts/build_workspace.sh && source install/setup.bash && ros2 launch computer_sensor_bringup sensors.launch.xml'
if docker compose version >/dev/null 2>&1; then
  docker compose build
  docker compose run --rm computer-sensor bash -lc "${run_command}"
else
  echo "Docker Compose plugin not found; using equivalent native Docker commands."
  build_args=(--network host --build-arg OPENCV_VERSION=4.10.0)
  if [[ -n "${BUILD_PROXY:-}" ]]; then
    build_args+=(
      --build-arg "HTTP_PROXY=${BUILD_PROXY}"
      --build-arg "HTTPS_PROXY=${BUILD_PROXY}"
      --build-arg NO_PROXY=localhost,127.0.0.1
    )
  fi
  docker build "${build_args[@]}" \
    --tag computer-sensor:kilted-opencv-4.10 .
  docker run --rm --network host --ipc host --privileged \
    --user "${LOCAL_UID}:${LOCAL_GID}" \
    --group-add "${SERIAL_GID}" --group-add "${LIDAR_GID}" --group-add "${VIDEO_GID}" \
    --device /dev/ttyAMA0:/dev/ttyAMA0 \
    --device /dev/video0:/dev/video0 \
    --device "${LIDAR_DEVICE_SOURCE}:/dev/lslidar_n10" \
    --env "ROS_DOMAIN_ID=${ROS_DOMAIN_ID:-0}" --env HOME=/tmp/computersensor-home \
    --volume "${workspace}:/workspaces/ComputerSensor" \
    --workdir /workspaces/ComputerSensor \
    computer-sensor:kilted-opencv-4.10 bash -lc "${run_command}"
fi

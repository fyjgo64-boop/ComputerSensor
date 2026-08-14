#!/usr/bin/env bash
set -euo pipefail

workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
image=computer-sensor:kilted-opencv-4.10
container="${COMPUTER_SENSOR_ROS_CONTAINER:-computer-sensor-fusion}"

tty_args=(-i)
if [[ -t 0 && -t 1 ]]; then
  tty_args=(-it)
fi

run_ros2=(
  bash -lc
  'set +u; source /opt/ros/kilted/setup.bash; source install/setup.bash; exec ros2 "$@"'
  bash
)

if [[ "$(docker inspect -f '{{.State.Running}}' "${container}" 2>/dev/null || true)" == true ]]; then
  exec docker exec "${tty_args[@]}" --workdir /workspaces/ComputerSensor \
    "${container}" "${run_ros2[@]}" "$@"
fi

echo "INFO: ${container} is not running; using a temporary Kilted CLI container." >&2
exec docker run --rm "${tty_args[@]}" --network host --ipc host \
  --user "$(id -u):$(id -g)" --env "ROS_DOMAIN_ID=${ROS_DOMAIN_ID:-0}" \
  --env HOME=/tmp/computersensor-home \
  --volume "${workspace}:/workspaces/ComputerSensor" \
  --workdir /workspaces/ComputerSensor \
  "${image}" "${run_ros2[@]}" "$@"

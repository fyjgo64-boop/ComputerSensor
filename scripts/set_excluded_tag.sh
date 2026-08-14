#!/usr/bin/env bash
set -euo pipefail

container=computer-sensor-fusion
node=/perception_decision

usage() {
  cat <<'EOF'
Usage: ./scripts/set_excluded_tag.sh [none|0|1|2|status]

  none    allow TAG 0/1/2 (excluded_tag_id=-1)
  0/1/2   exclude that TAG from target selection
  status  show the current exclusion

With no argument, an interactive one-shot menu is shown. The script exits after
the parameter request and does not leave a resident process.
EOF
}

if ! docker inspect -f '{{.State.Running}}' "${container}" 2>/dev/null | grep -qx true; then
  echo "ERROR: ${container} is not running; start ./scripts/start_all_desktop.sh first." >&2
  exit 2
fi

choice="${1:-}"
if [[ -z "${choice}" ]]; then
  printf '%s\n' \
    '1) 不排除（允许 TAG 0/1/2）' \
    '2) 排除 TAG 0' \
    '3) 排除 TAG 1' \
    '4) 排除 TAG 2' \
    '5) 查看当前设置'
  read -r -p '请选择 [1-5]: ' menu_choice
  case "${menu_choice}" in
    1) choice=none ;;
    2) choice=0 ;;
    3) choice=1 ;;
    4) choice=2 ;;
    5) choice=status ;;
    *) echo 'ERROR: 请选择 1-5。' >&2; exit 64 ;;
  esac
fi

case "${choice}" in
  none|-1) value=-1 ;;
  0|1|2) value="${choice}" ;;
  status)
    docker exec "${container}" bash -lc \
      "source /opt/ros/kilted/setup.bash; source /workspaces/ComputerSensor/install/setup.bash; ros2 param get ${node} excluded_tag_id"
    exit 0
    ;;
  -h|--help) usage; exit 0 ;;
  *) usage >&2; exit 64 ;;
esac

docker exec "${container}" bash -lc \
  "source /opt/ros/kilted/setup.bash; source /workspaces/ComputerSensor/install/setup.bash; ros2 param set ${node} excluded_tag_id ${value}"

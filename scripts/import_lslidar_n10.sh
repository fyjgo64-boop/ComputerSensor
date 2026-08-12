#!/usr/bin/env bash
set -euo pipefail

workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
destination="${workspace}/src/lslidar_ros2_driver"
expected_commit="bef9d813d108c4dde2523b9d20f76e4936016ee0"

command -v vcs >/dev/null 2>&1 || {
  echo "ERROR: vcs is missing; install python3-vcstool in the ROS environment." >&2
  exit 1
}

if [[ ! -d "${destination}/.git" ]]; then
  vcs import "${workspace}/src" < "${workspace}/lslidar_n10.repos"
fi

actual_commit="$(git -C "${destination}" rev-parse HEAD)"
if [[ "${actual_commit}" != "${expected_commit}" ]]; then
  echo "ERROR: unexpected Lslidar commit: ${actual_commit}" >&2
  exit 2
fi

"${workspace}/scripts/patch_lslidar_kilted.sh"
echo "Lslidar N10 source ready at ${expected_commit}."

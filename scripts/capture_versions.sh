#!/usr/bin/env bash
set -euo pipefail

workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "${workspace}"
echo "timestamp=$(date --iso-8601=seconds)"
echo "git_commit=$(git rev-parse HEAD 2>/dev/null || echo uncommitted)"
echo "kernel=$(uname -srmo)"
echo "architecture=$(uname -m)"
if [[ -r /etc/os-release ]]; then
  source /etc/os-release
  echo "os=${PRETTY_NAME:-unknown}"
fi
command -v ros2 >/dev/null 2>&1 && echo "ros_distro=${ROS_DISTRO:-unset}"
command -v opencv_version >/dev/null 2>&1 && echo "opencv=$(opencv_version)"
command -v cmake >/dev/null 2>&1 && cmake --version | head -n 1
command -v g++ >/dev/null 2>&1 && g++ --version | head -n 1
command -v docker >/dev/null 2>&1 && docker --version

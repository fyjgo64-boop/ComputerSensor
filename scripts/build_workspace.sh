#!/usr/bin/env bash
set -eo pipefail

workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# The generated ROS setup files intentionally probe optional variables.
set +u
source /opt/ros/kilted/setup.bash
set -u
if [[ -f /opt/opencv-4.10/lib/cmake/opencv4/OpenCVConfig.cmake ]]; then
  export OpenCV_DIR=/opt/opencv-4.10/lib/cmake/opencv4
  export LD_LIBRARY_PATH="/opt/opencv-4.10/lib:${LD_LIBRARY_PATH:-}"
fi

cd "${workspace}"
"${workspace}/scripts/import_lslidar_n10.sh"
rosdep update --rosdistro kilted
rosdep install --from-paths src --ignore-src --rosdistro kilted -y \
  --skip-keys libopencv-dev
colcon build --symlink-install --event-handlers console_direct+ \
  --cmake-args -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
colcon test --event-handlers console_direct+
colcon test-result --verbose

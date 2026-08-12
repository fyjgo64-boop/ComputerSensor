#!/usr/bin/env bash
set -euo pipefail

workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
vendor="${workspace}/src/lslidar_ros2_driver"
expected_commit="bef9d813d108c4dde2523b9d20f76e4936016ee0"

[[ -d "${vendor}/.git" ]] || {
  echo "ERROR: import the Lslidar source first." >&2
  exit 1
}
[[ "$(git -C "${vendor}" rev-parse HEAD)" == "${expected_commit}" ]] || {
  echo "ERROR: refusing to patch an unreviewed Lslidar revision." >&2
  exit 2
}
driver_cmake="${vendor}/lslidar_driver/CMakeLists.txt"
messages_cmake="${vendor}/lslidar_msgs/CMakeLists.txt"

if [[ -n "$(git -C "${vendor}" status --porcelain)" ]]; then
  mapfile -t modified < <(git -C "${vendor}" diff --name-only)
  if [[ "${#modified[@]}" -eq 6 && \
        "${modified[0]}" == "lslidar_driver/CMakeLists.txt" && \
        "${modified[1]}" == "lslidar_driver/package.xml" && \
        "${modified[2]}" == "lslidar_driver/src/input.cc" && \
        "${modified[3]}" == "lslidar_driver/src/lslidar_driver.cc" && \
        "${modified[4]}" == "lslidar_driver/src/lslidar_driver_node.cc" && \
        "${modified[5]}" == "lslidar_msgs/CMakeLists.txt" ]] && \
     grep -q 'set(CMAKE_CXX_STANDARD 17)' "${driver_cmake}" && \
     grep -q 'set(CMAKE_CXX_STANDARD 17)' "${messages_cmake}" && \
     ! grep -qE 'find_package\((pluginlib|rclpy) REQUIRED\)' "${driver_cmake}" && \
     grep -q 'std::array<unsigned char, 500> packet_storage' "${vendor}/lslidar_driver/src/lslidar_driver.cc" && \
     ! grep -q 'delete packet_bytes;' "${vendor}/lslidar_driver/src/lslidar_driver.cc" && \
     ! grep -q 'extern volatile sig_atomic_t flag' "${vendor}/lslidar_driver/src/input.cc" && \
     grep -q 'while (rclcpp::ok())' "${vendor}/lslidar_driver/src/input.cc" && \
     ! grep -q 'abort();' "${vendor}/lslidar_driver/src/input.cc" && \
     grep -q 'rosidl_generate_interfaces(' "${messages_cmake}" && \
     grep -q '^[[:space:]]*${PROJECT_NAME}$' "${messages_cmake}" && \
     grep -q '^)$' "${messages_cmake}" && \
     grep -q 'executor.spin_some();' "${vendor}/lslidar_driver/src/lslidar_driver_node.cc"; then
    git -C "${vendor}" diff --check
    echo "Audited ROS 2 Kilted compatibility edits are already present."
    exit 0
  fi
  if [[ "${#modified[@]}" -eq 5 && \
        "${modified[0]}" == "lslidar_driver/CMakeLists.txt" && \
        "${modified[1]}" == "lslidar_driver/package.xml" && \
        "${modified[2]}" == "lslidar_driver/src/lslidar_driver.cc" && \
        "${modified[3]}" == "lslidar_driver/src/lslidar_driver_node.cc" && \
        "${modified[4]}" == "lslidar_msgs/CMakeLists.txt" ]] && \
     grep -q 'std::array<unsigned char, 500> packet_storage' "${vendor}/lslidar_driver/src/lslidar_driver.cc" && \
     grep -q 'executor.spin_some();' "${vendor}/lslidar_driver/src/lslidar_driver_node.cc"; then
    input_source="${vendor}/lslidar_driver/src/input.cc"
    sed -i \
      -e '/extern volatile sig_atomic_t flag;/d' \
      -e 's/while (flag == 1)/while (rclcpp::ok())/g' \
      -e '/^[[:space:]]*if (flag == 0)/,/^[[:space:]]*}/d' \
      "${input_source}"
    ! grep -q 'extern volatile sig_atomic_t flag' "${input_source}"
    grep -q 'while (rclcpp::ok())' "${input_source}"
    ! grep -q 'abort();' "${input_source}"
    git -C "${vendor}" diff --check
    echo "Upgraded the earlier audited patch with ROS context shutdown handling."
    exit 0
  fi
  if [[ "${#modified[@]}" -eq 6 && \
        "${modified[0]}" == "lslidar_driver/CMakeLists.txt" && \
        "${modified[1]}" == "lslidar_driver/package.xml" && \
        "${modified[2]}" == "lslidar_driver/src/input.cc" && \
        "${modified[3]}" == "lslidar_driver/src/lslidar_driver.cc" && \
        "${modified[4]}" == "lslidar_driver/src/lslidar_driver_node.cc" && \
        "${modified[5]}" == "lslidar_msgs/CMakeLists.txt" ]] && \
     grep -q 'while (rclcpp::ok())' "${vendor}/lslidar_driver/src/input.cc"; then
    sed -i -e 's/rosidl_generate_interfaces(\\n  /rosidl_generate_interfaces(/' \
      "${messages_cmake}"
    if ! grep -q '^[[:space:]]*${PROJECT_NAME}$' "${messages_cmake}"; then
      sed -i \
        -e 's/rosidl_generate_interfaces(${PROJECT_NAME}/rosidl_generate_interfaces(\
  ${PROJECT_NAME}/' \
        "${messages_cmake}"
    fi
    sed -i -e 's/^[[:space:]]*)$/)/' "${messages_cmake}"
    grep -q '^[[:space:]]*${PROJECT_NAME}$' "${messages_cmake}"
    git -C "${vendor}" diff --check
    echo "Upgraded the audited patch with standard interface project naming."
    exit 0
  fi
  echo "ERROR: vendor checkout contains changes outside the audited compatibility edits." >&2
  exit 3
fi

sed -i \
  -e 's/cmake_minimum_required(VERSION 3.5)/cmake_minimum_required(VERSION 3.16)/' \
  -e 's/set(CMAKE_CXX_STANDARD 14)/set(CMAKE_CXX_STANDARD 17)/' \
  -e '/find_package(pluginlib REQUIRED)/d' \
  -e '/find_package(rclpy REQUIRED)/d' \
  -e 's/ament_export_dependencies(rclcpp pluginlib /ament_export_dependencies(rclcpp /' \
  "${driver_cmake}"

sed -i \
  -e '/<build_depend>rclpy<\/build_depend>/d' \
  -e '/<build_depend>pluginlib<\/build_depend>/d' \
  -e '/<exec_depend>rclpy<\/exec_depend>/d' \
  -e '/<exec_depend>pluginlib<\/exec_depend>/d' \
  "${vendor}/lslidar_driver/package.xml"

driver_source="${vendor}/lslidar_driver/src/lslidar_driver.cc"
sed -i \
  -e '/#include <string>/i#include <array>' \
  -e 's/unsigned char \*packet_bytes = new unsigned char\[500\];/std::array<unsigned char, 500> packet_storage{};\n\t\tunsigned char *packet_bytes = packet_storage.data();/' \
  -e '/packet_bytes = {0x00};/,/^[[:space:]]*}/d' \
  -e '/delete packet_bytes;/d' \
  -e '/static void my_hander(int sig)/,/^[[:space:]]*}/d' \
  -e '/signal(SIGINT, my_hander);/d' \
  "${driver_source}"

node_source="${vendor}/lslidar_driver/src/lslidar_driver_node.cc"
sed -i \
  -e '/volatile sig_atomic_t flag = 1;/d' \
  -e '/auto node = std::make_shared/a\  rclcpp::executors::SingleThreadedExecutor executor;\n  executor.add_node(node);' \
  -e 's/rclcpp::spin_some(node);/executor.spin_some();/' \
  "${node_source}"

input_source="${vendor}/lslidar_driver/src/input.cc"
sed -i \
  -e '/extern volatile sig_atomic_t flag;/d' \
  -e 's/while (flag == 1)/while (rclcpp::ok())/g' \
  -e '/^[[:space:]]*if (flag == 0)/,/^[[:space:]]*}/d' \
  "${input_source}"

sed -i \
  -e 's/cmake_minimum_required(VERSION 3.5)/cmake_minimum_required(VERSION 3.16)/' \
  -e 's/set(CMAKE_CXX_STANDARD 14)/set(CMAKE_CXX_STANDARD 17)/' \
  -e 's/rosidl_generate_interfaces(lslidar_msgs/rosidl_generate_interfaces(\
  ${PROJECT_NAME}/' \
  -e 's/^[[:space:]]*)$/)/' \
  "${messages_cmake}"

grep -q 'set(CMAKE_CXX_STANDARD 17)' "${driver_cmake}"
grep -q 'set(CMAKE_CXX_STANDARD 17)' "${messages_cmake}"
grep -q '^[[:space:]]*${PROJECT_NAME}$' "${messages_cmake}"
grep -q '^)$' "${messages_cmake}"
grep -q 'std::array<unsigned char, 500> packet_storage' "${driver_source}"
! grep -q 'delete packet_bytes;' "${driver_source}"
! grep -q 'extern volatile sig_atomic_t flag' "${input_source}"
grep -q 'while (rclcpp::ok())' "${input_source}"
! grep -q 'abort();' "${input_source}"
grep -q 'executor.spin_some();' "${node_source}"
git -C "${vendor}" diff --check
echo "Applied the audited ROS 2 Kilted/C++17 compatibility edits."

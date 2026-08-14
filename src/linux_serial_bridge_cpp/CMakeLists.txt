cmake_minimum_required(VERSION 3.16)
project(linux_serial_bridge_cpp)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)

add_executable(linux_serial_bridge_node src/linux_serial_bridge_node.cpp)
target_compile_options(linux_serial_bridge_node PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(linux_serial_bridge_node PRIVATE
  ${std_msgs_TARGETS}
  rclcpp::rclcpp)
install(TARGETS linux_serial_bridge_node DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  ament_lint_auto_find_test_dependencies()
endif()
ament_package()

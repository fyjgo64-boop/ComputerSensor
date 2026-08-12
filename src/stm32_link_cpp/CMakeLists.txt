cmake_minimum_required(VERSION 3.16)
project(stm32_link_cpp)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ament_cmake REQUIRED)
find_package(computer_sensor_interfaces REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)

add_executable(stm32_link_node src/stm32_link_node.cpp)
target_compile_options(stm32_link_node PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(stm32_link_node PUBLIC
  ${computer_sensor_interfaces_TARGETS}
  ${std_msgs_TARGETS}
  rclcpp::rclcpp)
install(TARGETS stm32_link_node DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()

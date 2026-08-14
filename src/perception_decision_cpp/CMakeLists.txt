cmake_minimum_required(VERSION 3.16)
project(perception_decision_cpp)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ament_cmake REQUIRED)
find_package(computer_sensor_interfaces REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rcl_interfaces REQUIRED)

add_library(perception_decision_core src/fusion_core.cpp)
target_compile_options(perception_decision_core PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(perception_decision_core PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)

add_executable(perception_decision_node src/perception_decision_node.cpp)
target_compile_options(perception_decision_node PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(perception_decision_node PRIVATE
  perception_decision_core
  ${computer_sensor_interfaces_TARGETS}
  rclcpp::rclcpp
  ${rcl_interfaces_TARGETS})

install(TARGETS perception_decision_core perception_decision_node
  EXPORT export_perception_decision_core
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY include/ DESTINATION include)
ament_export_targets(export_perception_decision_core HAS_LIBRARY_TARGET)

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  find_package(ament_lint_auto REQUIRED)
  ament_lint_auto_find_test_dependencies()
  ament_add_gtest(test_fusion_core test/test_fusion_core.cpp)
  target_link_libraries(test_fusion_core perception_decision_core)
endif()

ament_package()

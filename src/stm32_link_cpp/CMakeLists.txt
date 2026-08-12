cmake_minimum_required(VERSION 3.16)
project(stm32_link_cpp)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ament_cmake REQUIRED)
find_package(computer_sensor_interfaces REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)

add_library(target_info_protocol src/target_info_protocol.cpp)
target_include_directories(target_info_protocol PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>)
target_compile_options(target_info_protocol PRIVATE -Wall -Wextra -Wpedantic)

add_executable(stm32_target_encoder_node src/stm32_target_encoder_node.cpp)
target_compile_options(stm32_target_encoder_node PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(stm32_target_encoder_node PUBLIC
  target_info_protocol
  ${computer_sensor_interfaces_TARGETS}
  ${std_msgs_TARGETS}
  rclcpp::rclcpp)

add_executable(target_info_simulator_node src/target_info_simulator_node.cpp)
target_compile_options(target_info_simulator_node PRIVATE -Wall -Wextra -Wpedantic)
target_link_libraries(target_info_simulator_node PUBLIC
  target_info_protocol
  ${computer_sensor_interfaces_TARGETS}
  rclcpp::rclcpp)

install(TARGETS target_info_protocol stm32_target_encoder_node target_info_simulator_node
  EXPORT export_target_info_protocol
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY include/ DESTINATION include)
ament_export_targets(export_target_info_protocol HAS_LIBRARY_TARGET)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  ament_lint_auto_find_test_dependencies()
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_target_info_protocol test/test_target_info_protocol.cpp)
  target_link_libraries(test_target_info_protocol target_info_protocol)
endif()

ament_package()

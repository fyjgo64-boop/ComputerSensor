cmake_minimum_required(VERSION 3.8)
project(lidar_perception_cpp)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(computer_sensor_interfaces REQUIRED)

add_library(lidar_perception_core
  src/scan_utils.cpp
  src/geometry_utils.cpp
)

target_compile_features(lidar_perception_core PUBLIC cxx_std_17)

target_include_directories(lidar_perception_core
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

target_link_libraries(lidar_perception_core
  PUBLIC
    ${sensor_msgs_TARGETS}
    sensor_msgs::sensor_msgs_library
)

add_executable(platform_object_detector
  src/platform_object_detector.cpp
)

target_compile_features(platform_object_detector PUBLIC cxx_std_17)

target_link_libraries(
  platform_object_detector
  PRIVATE
    lidar_perception_core
    ${computer_sensor_interfaces_TARGETS}
    ${sensor_msgs_TARGETS}
    ${std_msgs_TARGETS}
    rclcpp::rclcpp
    sensor_msgs::sensor_msgs_library
)

add_executable(recovery_wall_detector
  src/recovery_wall_detector.cpp
)

target_compile_features(recovery_wall_detector PUBLIC cxx_std_17)

target_link_libraries(
  recovery_wall_detector
  PRIVATE
    lidar_perception_core
    ${geometry_msgs_TARGETS}
    ${sensor_msgs_TARGETS}
    ${std_msgs_TARGETS}
    rclcpp::rclcpp
    sensor_msgs::sensor_msgs_library
)

install(
  TARGETS lidar_perception_core
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin
)

install(
  TARGETS
    platform_object_detector
    recovery_wall_detector
  DESTINATION lib/${PROJECT_NAME}
)

install(
  DIRECTORY include/
  DESTINATION include
)

install(
  DIRECTORY config launch
  DESTINATION share/${PROJECT_NAME}
)

ament_package()

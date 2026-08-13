cmake_minimum_required(VERSION 3.16)
project(apriltag_detector_cpp)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(ament_cmake REQUIRED)
find_package(computer_sensor_interfaces REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(OpenCV 4.10.0 EXACT REQUIRED COMPONENTS calib3d core highgui imgproc objdetect)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)

add_executable(apriltag_detector_node src/apriltag_detector_node.cpp)
target_compile_options(apriltag_detector_node PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(apriltag_detector_node SYSTEM PRIVATE ${OpenCV_INCLUDE_DIRS})
target_link_libraries(apriltag_detector_node ${OpenCV_LIBS})
ament_target_dependencies(apriltag_detector_node
  computer_sensor_interfaces geometry_msgs rclcpp sensor_msgs)

install(TARGETS apriltag_detector_node DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()

cmake_minimum_required(VERSION 3.16)
project(usb_camera_cpp)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 17)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ament_cmake REQUIRED)
find_package(OpenCV 4.10.0 EXACT REQUIRED COMPONENTS core videoio)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)

add_executable(usb_camera_node src/usb_camera_node.cpp)
target_compile_options(usb_camera_node PRIVATE -Wall -Wextra -Wpedantic)
target_include_directories(usb_camera_node SYSTEM PRIVATE ${OpenCV_INCLUDE_DIRS})
target_link_libraries(usb_camera_node ${OpenCV_LIBS})
ament_target_dependencies(usb_camera_node rclcpp sensor_msgs)

install(TARGETS usb_camera_node DESTINATION lib/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()

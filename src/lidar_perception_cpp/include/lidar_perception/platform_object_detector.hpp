#ifndef LIDAR_PERCEPTION__PLATFORM_OBJECT_DETECTOR_HPP_
#define LIDAR_PERCEPTION__PLATFORM_OBJECT_DETECTOR_HPP_

#include <memory>
#include <string>

#include <rclcpp/rclcpp.hpp>

#include <sensor_msgs/msg/laser_scan.hpp>

#include <std_msgs/msg/bool.hpp>

#include "computer_sensor_interfaces/msg/lidar_cluster_array.hpp"

#include "lidar_perception/geometry_utils.hpp"
#include "lidar_perception/scan_utils.hpp"


namespace lidar_perception
{

class PlatformObjectDetector :
  public rclcpp::Node
{

public:

  PlatformObjectDetector();


private:

  void scanCallback(
    const sensor_msgs::msg::LaserScan::SharedPtr msg
  );


  void platformStateCallback(
    const std_msgs::msg::Bool::SharedPtr msg
  );


  bool isWall(
    const ClusterFeatures & features
  ) const;


  std::string scan_topic_;

  std::string objects_topic_;

  std::string platform_state_topic_;

  std::string base_frame_;


  bool require_platform_state_{true};

  bool platform_state_known_{false};

  bool on_platform_{false};


  ScanConversionConfig scan_config_;

  JumpDistanceConfig cluster_config_;


  std::size_t min_cluster_points_{3U};

  double min_object_extent_{0.025};


  double wall_min_length_{0.70};

  double wall_hard_length_{1.20};

  double wall_min_linearity_{0.92};


  rclcpp::Subscription<
    sensor_msgs::msg::LaserScan
  >::SharedPtr scan_sub_;


  rclcpp::Subscription<
    std_msgs::msg::Bool
  >::SharedPtr platform_state_sub_;


  rclcpp::Publisher<
    computer_sensor_interfaces::msg::LidarClusterArray
  >::SharedPtr objects_pub_;
};

}  // namespace lidar_perception

#endif

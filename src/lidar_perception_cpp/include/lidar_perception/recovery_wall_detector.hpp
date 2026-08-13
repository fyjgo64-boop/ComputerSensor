#ifndef LIDAR_PERCEPTION__RECOVERY_WALL_DETECTOR_HPP_
#define LIDAR_PERCEPTION__RECOVERY_WALL_DETECTOR_HPP_

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#include <geometry_msgs/msg/vector3_stamped.hpp>

#include <rclcpp/rclcpp.hpp>

#include <sensor_msgs/msg/laser_scan.hpp>

#include <std_msgs/msg/bool.hpp>
#include <std_msgs/msg/float32.hpp>

#include "lidar_perception/geometry_utils.hpp"
#include "lidar_perception/scan_utils.hpp"


namespace lidar_perception
{

class RecoveryWallDetector :
  public rclcpp::Node
{

public:

  RecoveryWallDetector();


private:

  enum class PlatformState
  {
    UNKNOWN,

    ON_PLATFORM,

    OFF_PLATFORM
  };


  struct DirectionalWall
  {
    bool valid{false};

    double distance{0.0};

    double alignment_dot{-1.0};
  };


  void scanCallback(
    const sensor_msgs::msg::LaserScan::SharedPtr msg
  );


  std::vector<LineModel>
  extractWallCandidates(
    const std::vector<Point2D> & points,
    const sensor_msgs::msg::LaserScan & scan
  ) const;


  DirectionalWall
  findDirectionalWall(
    const std::vector<LineModel> & lines,
    double dir_x,
    double dir_y
  ) const;


  void updatePlatformState(
    bool geometry_valid,
    double nearest_wall_distance
  );


  bool computeRotationSafe(
    double front,
    double left,
    double right
  ) const;


  bool computeBackupPositionValid(
    double front,
    double left,
    double right,
    double wall_angle_error
  ) const;


  void publishOutputs(
    const sensor_msgs::msg::LaserScan & scan,
    bool wall_valid,
    double front,
    double left,
    double right,
    double wall_angle_error,
    bool rotation_safe,
    bool backup_valid
  );


  std::string scan_topic_;

  std::string base_frame_;

  std::string platform_state_topic_;

  std::string wall_valid_topic_;

  std::string wall_distances_topic_;

  std::string wall_angle_topic_;

  std::string rotation_safe_topic_;

  std::string backup_valid_topic_;


  ScanConversionConfig scan_config_;

  JumpDistanceConfig wall_segment_config_;


  double split_threshold_{0.03};

  std::size_t split_min_points_{6U};

  int split_max_depth_{8};


  double wall_min_length_{0.60};

  double wall_max_rms_error_{0.035};

  double wall_min_linearity_{0.94};


  double direction_tolerance_rad_{
    0.4363323129985824
  };


  double field_size_tolerance_{0.30};


  /*
   * Official competition field geometry.
   */

  double field_size_{3.80};

  double platform_size_{2.40};

  double platform_border_{0.70};


  /*
   * Robot geometry.
   */

  double robot_width_{0.30};

  double robot_length_{0.30};


  double safety_margin_{0.05};

  double rotation_margin_{0.03};


  double alignment_tolerance_rad_{
    0.08726646259971647
  };


  /*
   * Platform state hysteresis.
   */

  double off_platform_enter_distance_{0.62};

  double on_platform_enter_distance_{0.78};

  int state_confirm_frames_{3};


  PlatformState platform_state_{
    PlatformState::UNKNOWN
  };


  int on_counter_{0};

  int off_counter_{0};


  rclcpp::Subscription<
    sensor_msgs::msg::LaserScan
  >::SharedPtr scan_sub_;


  rclcpp::Publisher<
    std_msgs::msg::Bool
  >::SharedPtr platform_state_pub_;


  rclcpp::Publisher<
    std_msgs::msg::Bool
  >::SharedPtr wall_valid_pub_;


  rclcpp::Publisher<
    geometry_msgs::msg::Vector3Stamped
  >::SharedPtr wall_distances_pub_;


  rclcpp::Publisher<
    std_msgs::msg::Float32
  >::SharedPtr wall_angle_pub_;


  rclcpp::Publisher<
    std_msgs::msg::Bool
  >::SharedPtr rotation_safe_pub_;


  rclcpp::Publisher<
    std_msgs::msg::Bool
  >::SharedPtr backup_valid_pub_;
};

}  // namespace lidar_perception

#endif
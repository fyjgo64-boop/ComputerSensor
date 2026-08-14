#include "lidar_perception/platform_object_detector.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>

#include "computer_sensor_interfaces/msg/lidar_cluster.hpp"


namespace lidar_perception
{

using std::placeholders::_1;


PlatformObjectDetector::PlatformObjectDetector()
:
  Node(
    "platform_object_detector"
  )
{
  scan_topic_ =
    this->declare_parameter<std::string>(
      "scan_topic",
      "/scan"
    );


  objects_topic_ =
    this->declare_parameter<std::string>(
      "objects_topic",
      "/lidar/objects"
    );


  platform_state_topic_ =
    this->declare_parameter<std::string>(
      "platform_state_topic",
      "/lidar/platform_state"
    );

  base_frame_ =
    this->declare_parameter<std::string>(
      "base_frame",
      "base_link"
    );


  require_platform_state_ =
    this->declare_parameter<bool>(
      "require_platform_state",
      true
    );


  scan_config_.min_range =
    this->declare_parameter<double>(
      "min_range",
      0.12
    );


  scan_config_.max_range =
    this->declare_parameter<double>(
      "max_range",
      5.0
    );


  scan_config_.lidar_x_offset =
    this->declare_parameter<double>(
      "lidar_x_offset",
      0.0
    );


  scan_config_.lidar_y_offset =
    this->declare_parameter<double>(
      "lidar_y_offset",
      0.0
    );


  scan_config_.lidar_yaw_offset =
    this->declare_parameter<double>(
      "lidar_yaw_offset",
      0.0
    );


  /*
   * Adaptive Jump Distance parameters.
   */

  cluster_config_.base_gap =
    this->declare_parameter<double>(
      "cluster.base_gap",
      0.035
    );


  cluster_config_.range_scale =
    this->declare_parameter<double>(
      "cluster.range_scale",
      1.5
    );


  cluster_config_.min_gap =
    this->declare_parameter<double>(
      "cluster.min_gap",
      0.03
    );


  cluster_config_.max_gap =
    this->declare_parameter<double>(
      "cluster.max_gap",
      0.12
    );


  cluster_config_.max_missing_rays =
    static_cast<int>(
      this->declare_parameter<int64_t>(
        "cluster.max_missing_rays",
        1
      )
    );


  min_cluster_points_ =
    static_cast<std::size_t>(
      std::max<int64_t>(
        2,
        this->declare_parameter<int64_t>(
          "object.min_cluster_points",
          3
        )
      )
    );


  min_object_extent_ =
    this->declare_parameter<double>(
      "object.min_extent",
      0.025
    );


  /*
   * Wall rejection.
   */

  wall_min_length_ =
    this->declare_parameter<double>(
      "wall.min_length",
      0.70
    );


  wall_hard_length_ =
    this->declare_parameter<double>(
      "wall.hard_length",
      1.20
    );


  wall_min_linearity_ =
    this->declare_parameter<double>(
      "wall.min_linearity",
      0.92
    );


  /*
   * LaserScan:
   * use SensorDataQoS.
   */

  scan_sub_ =
    this->create_subscription<
      sensor_msgs::msg::LaserScan
    >(
      scan_topic_,
      rclcpp::SensorDataQoS().keep_last(1),
      std::bind(
        &PlatformObjectDetector::scanCallback,
        this,
        _1
      )
    );


  /*
   * Platform state is latched.
   */

  const auto state_qos =
    rclcpp::QoS(
      rclcpp::KeepLast(1)
    )
    .reliable()
    .transient_local();


  platform_state_sub_ =
    this->create_subscription<
      std_msgs::msg::Bool
    >(
      platform_state_topic_,
      state_qos,
      std::bind(
        &PlatformObjectDetector::platformStateCallback,
        this,
        _1
      )
    );


  objects_pub_ =
    this->create_publisher<
      computer_sensor_interfaces::msg::LidarClusterArray
    >(
      objects_topic_,
      rclcpp::QoS(rclcpp::KeepLast(1)).reliable()
    );


  RCLCPP_INFO(
    this->get_logger(),
    "platform_object_detector started: scan=%s objects=%s",
    scan_topic_.c_str(),
    objects_topic_.c_str()
  );
}


void
PlatformObjectDetector::platformStateCallback(
  const std_msgs::msg::Bool::SharedPtr msg
)
{
  platform_state_known_ =
    true;


  on_platform_ =
    msg->data;
}


bool
PlatformObjectDetector::isWall(
  const ClusterFeatures & features
) const
{
  if (!features.valid)
  {
    return false;
  }


  /*
   * Very large structure:
   *
   * directly reject.
   *
   * This also helps reject an L-shaped wall corner,
   * whose PCA linearity may be lower than a straight wall.
   */

  if (
    features.major_length
      >=
    wall_hard_length_
  )
  {
    return true;
  }


  /*
   * Normal straight wall.
   */

  return
    features.major_length
      >=
    wall_min_length_
    &&
    features.linearity
      >=
    wall_min_linearity_;
}


void
PlatformObjectDetector::scanCallback(
  const sensor_msgs::msg::LaserScan::SharedPtr msg
)
{
  computer_sensor_interfaces::msg::LidarClusterArray output;


  output.header =
    msg->header;

  /*
   * scanToPoints() has already applied the configured LiDAR pose offsets,
   * therefore the output coordinates belong to the robot base frame rather
   * than to the original laser frame.
   */
  output.header.frame_id =
    base_frame_;


  /*
   * Do not run object perception while the robot is
   * outside the platform.
   */

  if (
    require_platform_state_
    &&
    (
      !platform_state_known_
      ||
      !on_platform_
    )
  )
  {
    objects_pub_->publish(
      output
    );

    return;
  }


  /*
   * LaserScan → robot-frame points.
   */

  const auto points =
    scanToPoints(
      *msg,
      scan_config_
    );


  /*
   * Ordered adaptive clustering.
   *
   * Complexity is approximately O(N).
   */

  const auto clusters =
    segmentOrderedPoints(
      points,
      *msg,
      cluster_config_,
      true
    );


  int32_t object_id =
    0;


  for (
    const auto & cluster_points :
    clusters
  )
  {
    if (
      cluster_points.size()
        <
      min_cluster_points_
    )
    {
      continue;
    }


    const ClusterFeatures features =
      computeClusterFeatures(
        cluster_points
      );


    if (!features.valid)
    {
      continue;
    }


    /*
     * Wall is background here.
     *
     * Do not publish.
     */

    if (
      isWall(
        features
      )
    )
    {
      continue;
    }


    /*
     * Reject very small noise.
     */

    const double observed_extent =
      std::max(
        {
          features.tangential_width,
          features.radial_depth,
          features.major_length
        }
      );


    if (
      observed_extent
        <
      min_object_extent_
    )
    {
      continue;
    }


    /*
     * Everything else is a geometric OBJECT.
     *
     * Semantic identity is intentionally NOT decided here.
     */

    computer_sensor_interfaces::msg::LidarCluster object;


    object.id =
      object_id++;


    object.x =
      static_cast<float>(
        features.centroid_x
      );


    object.y =
      static_cast<float>(
        features.centroid_y
      );


    object.distance =
      static_cast<float>(
        features.centroid_distance
      );


    object.angle =
      static_cast<float>(
        features.bearing
      );


    /*
     * IMPORTANT:
     *
     * width no longer means:
     *
     * max_x - min_x
     *
     * It now means actual viewing-tangential width.
     */

    object.width =
      static_cast<float>(
        features.tangential_width
      );


    object.point_count =
      static_cast<std::uint16_t>(
        std::min<std::size_t>(
          features.point_count,
          std::numeric_limits<std::uint16_t>::max()
        )
      );


    output.clusters.push_back(
      object
    );
  }


  objects_pub_->publish(
    output
  );


  RCLCPP_INFO_THROTTLE(
    this->get_logger(),
    *this->get_clock(),
    1000,
    "platform objects=%zu raw_valid_points=%zu",
    output.clusters.size(),
    points.size()
  );
}

}  // namespace lidar_perception


int main(
  int argc,
  char ** argv
)
{
  rclcpp::init(
    argc,
    argv
  );


  rclcpp::spin(
    std::make_shared<
      lidar_perception::PlatformObjectDetector
    >()
  );


  rclcpp::shutdown();


  return 0;
}

#ifndef LIDAR_PERCEPTION__SCAN_UTILS_HPP_
#define LIDAR_PERCEPTION__SCAN_UTILS_HPP_

#include <cstddef>
#include <vector>

#include <sensor_msgs/msg/laser_scan.hpp>

namespace lidar_perception
{

struct Point2D
{
  double x{0.0};
  double y{0.0};

  double range{0.0};
  double angle{0.0};

  std::size_t scan_index{0};
};


struct ScanConversionConfig
{
  double min_range{0.12};
  double max_range{5.0};

  /*
   * LiDAR optical center relative to robot geometric center.
   *
   * These values must eventually be measured.
   */
  double lidar_x_offset{0.0};
  double lidar_y_offset{0.0};
  double lidar_yaw_offset{0.0};
};


struct JumpDistanceConfig
{
  /*
   * Adaptive jump threshold:
   *
   * threshold =
   *   base_gap
   *   +
   *   range_scale * range * angular_gap
   *
   * Then clamp into [min_gap, max_gap].
   */

  double base_gap{0.035};

  double range_scale{1.5};

  double min_gap{0.03};

  double max_gap{0.12};

  int max_missing_rays{1};
};


double normalizeAngle(
  double angle
);


double pointDistance(
  const Point2D & a,
  const Point2D & b
);


std::vector<Point2D> scanToPoints(
  const sensor_msgs::msg::LaserScan & scan,
  const ScanConversionConfig & config
);


double adaptiveJumpThreshold(
  const Point2D & a,
  const Point2D & b,
  double angular_gap,
  const JumpDistanceConfig & config
);


std::vector<std::vector<Point2D>> segmentOrderedPoints(
  const std::vector<Point2D> & points,
  const sensor_msgs::msg::LaserScan & scan,
  const JumpDistanceConfig & config,
  bool merge_wraparound = true
);

}  // namespace lidar_perception

#endif
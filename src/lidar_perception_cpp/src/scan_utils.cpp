#include "lidar_perception/scan_utils.hpp"

#include <algorithm>
#include <cmath>

namespace lidar_perception
{

namespace
{

constexpr double kPi =
  3.14159265358979323846;

}


double normalizeAngle(
  double angle
)
{
  while (angle > kPi)
  {
    angle -= 2.0 * kPi;
  }

  while (angle < -kPi)
  {
    angle += 2.0 * kPi;
  }

  return angle;
}


double pointDistance(
  const Point2D & a,
  const Point2D & b
)
{
  const double dx =
    a.x - b.x;

  const double dy =
    a.y - b.y;

  return std::hypot(
    dx,
    dy
  );
}


std::vector<Point2D> scanToPoints(
  const sensor_msgs::msg::LaserScan & scan,
  const ScanConversionConfig & config
)
{
  std::vector<Point2D> points;

  points.reserve(
    scan.ranges.size()
  );


  double min_range =
    config.min_range;

  double max_range =
    config.max_range;


  /*
   * Respect both:
   *
   * application range limit
   *
   * and
   *
   * sensor driver range limit.
   */

  if (
    std::isfinite(scan.range_min) &&
    scan.range_min > 0.0F
  )
  {
    min_range =
      std::max(
        min_range,
        static_cast<double>(
          scan.range_min
        )
      );
  }


  if (
    std::isfinite(scan.range_max) &&
    scan.range_max > 0.0F
  )
  {
    max_range =
      std::min(
        max_range,
        static_cast<double>(
          scan.range_max
        )
      );
  }


  /*
   * LiDAR → robot base rotation.
   */

  const double cy =
    std::cos(
      config.lidar_yaw_offset
    );

  const double sy =
    std::sin(
      config.lidar_yaw_offset
    );


  for (
    std::size_t i = 0;
    i < scan.ranges.size();
    ++i
  )
  {
    const double r =
      static_cast<double>(
        scan.ranges[i]
      );


    if (
      !std::isfinite(r) ||
      r < min_range ||
      r > max_range
    )
    {
      continue;
    }


    const double laser_angle =
      static_cast<double>(
        scan.angle_min
      )
      +
      static_cast<double>(i)
      *
      static_cast<double>(
        scan.angle_increment
      );


    /*
     * Point in LiDAR coordinate.
     */

    const double lx =
      r * std::cos(
        laser_angle
      );

    const double ly =
      r * std::sin(
        laser_angle
      );


    Point2D p;


    /*
     * Transform into robot geometric-center frame.
     */

    p.x =
      config.lidar_x_offset
      +
      cy * lx
      -
      sy * ly;


    p.y =
      config.lidar_y_offset
      +
      sy * lx
      +
      cy * ly;


    p.range = r;


    p.angle =
      std::atan2(
        p.y,
        p.x
      );


    /*
     * Keep original LaserScan index.
     *
     * This is very important.
     *
     * It allows us to know whether two valid points
     * were adjacent laser rays or separated by invalid rays.
     */

    p.scan_index = i;


    points.push_back(
      p
    );
  }


  return points;
}


double adaptiveJumpThreshold(
  const Point2D & a,
  const Point2D & b,
  double angular_gap,
  const JumpDistanceConfig & config
)
{
  const double representative_range =
    std::min(
      a.range,
      b.range
    );


  double threshold =
    config.base_gap
    +
    config.range_scale
    *
    representative_range
    *
    std::abs(
      angular_gap
    );


  threshold =
    std::clamp(
      threshold,
      config.min_gap,
      config.max_gap
    );


  return threshold;
}


std::vector<std::vector<Point2D>>
segmentOrderedPoints(
  const std::vector<Point2D> & points,
  const sensor_msgs::msg::LaserScan & scan,
  const JumpDistanceConfig & config,
  bool merge_wraparound
)
{
  std::vector<
    std::vector<Point2D>
  > segments;


  if (points.empty())
  {
    return segments;
  }


  std::vector<Point2D> current;

  current.reserve(
    points.size()
  );


  current.push_back(
    points.front()
  );


  for (
    std::size_t i = 1;
    i < points.size();
    ++i
  )
  {
    const auto & prev =
      points[i - 1];

    const auto & now =
      points[i];


    const std::size_t index_step =
      now.scan_index
      -
      prev.scan_index;


    const int missing_rays =
      index_step > 0
      ?
      static_cast<int>(
        index_step - 1U
      )
      :
      0;


    bool same_segment =
      missing_rays
      <=
      config.max_missing_rays;


    if (same_segment)
    {
      const double angular_gap =
        std::abs(
          static_cast<double>(
            scan.angle_increment
          )
        )
        *
        static_cast<double>(
          index_step
        );


      const double threshold =
        adaptiveJumpThreshold(
          prev,
          now,
          angular_gap,
          config
        );


      same_segment =
        pointDistance(
          prev,
          now
        )
        <=
        threshold;
    }


    if (same_segment)
    {
      current.push_back(
        now
      );
    }
    else
    {
      segments.push_back(
        std::move(
          current
        )
      );


      current.clear();


      current.push_back(
        now
      );
    }
  }


  if (!current.empty())
  {
    segments.push_back(
      std::move(
        current
      )
    );
  }


  /*
   * 360 degree scan:
   *
   * first point and last point can actually
   * belong to the same physical object.
   */

  if (
    !merge_wraparound ||
    segments.size() < 2U ||
    scan.ranges.size() < 3U
  )
  {
    return segments;
  }


  const double covered_angle =
    std::abs(
      static_cast<double>(
        scan.angle_increment
      )
    )
    *
    static_cast<double>(
      scan.ranges.size() - 1U
    );


  /*
   * Only consider wrap-around when the scan
   * is approximately a full 360 degrees.
   */

  if (covered_angle < 5.8)
  {
    return segments;
  }


  const auto & last_point =
    segments.back().back();

  const auto & first_point =
    segments.front().front();


  const std::size_t step_count =
    (
      scan.ranges.size()
      -
      last_point.scan_index
    )
    +
    first_point.scan_index;


  const int missing_rays =
    step_count > 0U
    ?
    static_cast<int>(
      step_count - 1U
    )
    :
    0;


  if (
    missing_rays
    >
    config.max_missing_rays
  )
  {
    return segments;
  }


  const double angular_gap =
    std::abs(
      static_cast<double>(
        scan.angle_increment
      )
    )
    *
    static_cast<double>(
      step_count
    );


  const double threshold =
    adaptiveJumpThreshold(
      last_point,
      first_point,
      angular_gap,
      config
    );


  if (
    pointDistance(
      last_point,
      first_point
    )
    >
    threshold
  )
  {
    return segments;
  }


  std::vector<Point2D> merged;


  merged.reserve(
    segments.back().size()
    +
    segments.front().size()
  );


  merged.insert(
    merged.end(),
    segments.back().begin(),
    segments.back().end()
  );


  merged.insert(
    merged.end(),
    segments.front().begin(),
    segments.front().end()
  );


  segments.front() =
    std::move(
      merged
    );


  segments.pop_back();


  return segments;
}

}  // namespace lidar_perception
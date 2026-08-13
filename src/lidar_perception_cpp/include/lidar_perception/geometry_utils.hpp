#ifndef LIDAR_PERCEPTION__GEOMETRY_UTILS_HPP_
#define LIDAR_PERCEPTION__GEOMETRY_UTILS_HPP_

#include <cstddef>
#include <vector>

#include "lidar_perception/scan_utils.hpp"

namespace lidar_perception
{

struct LineModel
{
  bool valid{false};


  /*
   * Normalized line:
   *
   * nx*x + ny*y = c
   *
   * sqrt(nx^2 + ny^2) = 1
   *
   * c >= 0
   *
   * Therefore c is the perpendicular
   * distance from robot origin to line.
   */

  double nx{1.0};
  double ny{0.0};

  double c{0.0};


  /*
   * Unit tangent.
   */

  double tx{0.0};
  double ty{1.0};


  double centroid_x{0.0};
  double centroid_y{0.0};


  double length{0.0};

  double rms_error{0.0};

  double linearity{0.0};


  std::size_t point_count{0};
};


struct ClusterFeatures
{
  bool valid{false};


  double centroid_x{0.0};
  double centroid_y{0.0};


  double centroid_distance{0.0};

  double nearest_distance{0.0};

  double bearing{0.0};


  /*
   * Width perpendicular to viewing direction.
   */

  double tangential_width{0.0};


  /*
   * Depth along viewing direction.
   */

  double radial_depth{0.0};


  /*
   * PCA geometry.
   */

  double major_length{0.0};

  double minor_length{0.0};

  double linearity{0.0};


  std::size_t point_count{0};
};


LineModel fitLineTLS(
  const std::vector<Point2D> & points
);


double pointToLineDistance(
  const Point2D & point,
  const LineModel & line
);


ClusterFeatures computeClusterFeatures(
  const std::vector<Point2D> & points
);


std::vector<LineModel>
splitAndFitLines(
  const std::vector<Point2D> & points,
  double split_threshold,
  std::size_t min_points,
  int max_depth = 8
);

}  // namespace lidar_perception

#endif
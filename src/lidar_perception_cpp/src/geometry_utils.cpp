#include "lidar_perception/geometry_utils.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace lidar_perception
{

namespace
{

constexpr double kEpsilon =
  1e-12;


LineModel fitLineRange(
  const std::vector<Point2D> & points,
  std::size_t begin,
  std::size_t end
)
{
  LineModel line;


  if (
    end <= begin ||
    (end - begin) < 2U
  )
  {
    return line;
  }


  const std::size_t n =
    end - begin;


  double cx = 0.0;
  double cy = 0.0;


  for (
    std::size_t i = begin;
    i < end;
    ++i
  )
  {
    cx += points[i].x;
    cy += points[i].y;
  }


  cx /=
    static_cast<double>(n);

  cy /=
    static_cast<double>(n);


  /*
   * 2x2 covariance matrix.
   */

  double sxx = 0.0;
  double syy = 0.0;
  double sxy = 0.0;


  for (
    std::size_t i = begin;
    i < end;
    ++i
  )
  {
    const double dx =
      points[i].x - cx;

    const double dy =
      points[i].y - cy;


    sxx += dx * dx;

    syy += dy * dy;

    sxy += dx * dy;
  }


  sxx /=
    static_cast<double>(n);

  syy /=
    static_cast<double>(n);

  sxy /=
    static_cast<double>(n);


  const double trace =
    sxx + syy;


  const double diff =
    sxx - syy;


  const double root =
    std::sqrt(
      std::max(
        0.0,
        diff * diff
        +
        4.0 * sxy * sxy
      )
    );


  const double lambda_major =
    0.5
    *
    (
      trace + root
    );


  const double lambda_minor =
    0.5
    *
    (
      trace - root
    );


  /*
   * Major PCA axis.
   */

  const double theta =
    0.5
    *
    std::atan2(
      2.0 * sxy,
      diff
    );


  double tx =
    std::cos(
      theta
    );

  double ty =
    std::sin(
      theta
    );


  /*
   * Normal axis.
   */

  double nx =
    -ty;

  double ny =
    tx;


  double c =
    nx * cx
    +
    ny * cy;


  /*
   * Make c positive.
   *
   * This means the normal points from
   * the robot origin toward the line.
   */

  if (c < 0.0)
  {
    nx = -nx;
    ny = -ny;
    c = -c;
  }


  double min_t =
    std::numeric_limits<double>::infinity();

  double max_t =
    -std::numeric_limits<double>::infinity();


  double squared_error_sum =
    0.0;


  for (
    std::size_t i = begin;
    i < end;
    ++i
  )
  {
    const double projection =
      tx
      *
      (
        points[i].x - cx
      )
      +
      ty
      *
      (
        points[i].y - cy
      );


    min_t =
      std::min(
        min_t,
        projection
      );


    max_t =
      std::max(
        max_t,
        projection
      );


    const double residual =
      nx * points[i].x
      +
      ny * points[i].y
      -
      c;


    squared_error_sum +=
      residual
      *
      residual;
  }


  line.valid =
    true;


  line.nx =
    nx;

  line.ny =
    ny;

  line.c =
    c;


  line.tx =
    tx;

  line.ty =
    ty;


  line.centroid_x =
    cx;

  line.centroid_y =
    cy;


  line.length =
    std::max(
      0.0,
      max_t - min_t
    );


  line.rms_error =
    std::sqrt(
      squared_error_sum
      /
      static_cast<double>(n)
    );


  line.linearity =
    lambda_major > kEpsilon
    ?
    std::clamp(
      (
        lambda_major
        -
        lambda_minor
      )
      /
      lambda_major,
      0.0,
      1.0
    )
    :
    0.0;


  line.point_count =
    n;


  return line;
}


void splitRecursive(
  const std::vector<Point2D> & points,
  std::size_t begin,
  std::size_t end,
  double split_threshold,
  std::size_t min_points,
  int depth,
  int max_depth,
  std::vector<LineModel> & output
)
{
  const std::size_t count =
    end - begin;


  if (
    count
    <
    min_points
  )
  {
    return;
  }


  const LineModel line =
    fitLineRange(
      points,
      begin,
      end
    );


  if (!line.valid)
  {
    return;
  }


  if (
    depth
    >=
    max_depth
  )
  {
    output.push_back(
      line
    );

    return;
  }


  double max_distance =
    -1.0;


  std::size_t split_index =
    begin;


  for (
    std::size_t i = begin;
    i < end;
    ++i
  )
  {
    const double d =
      std::abs(
        line.nx
        *
        points[i].x
        +
        line.ny
        *
        points[i].y
        -
        line.c
      );


    if (
      d
      >
      max_distance
    )
    {
      max_distance =
        d;

      split_index =
        i;
    }
  }


  const bool can_split_left =
    split_index
    >=
    begin + min_points;


  const bool can_split_right =
    (
      end - split_index
    )
    >=
    min_points;


  if (
    max_distance
      >
    split_threshold
    &&
    can_split_left
    &&
    can_split_right
  )
  {
    splitRecursive(
      points,
      begin,
      split_index,
      split_threshold,
      min_points,
      depth + 1,
      max_depth,
      output
    );


    splitRecursive(
      points,
      split_index,
      end,
      split_threshold,
      min_points,
      depth + 1,
      max_depth,
      output
    );
  }
  else
  {
    output.push_back(
      line
    );
  }
}

}  // namespace


LineModel fitLineTLS(
  const std::vector<Point2D> & points
)
{
  return fitLineRange(
    points,
    0U,
    points.size()
  );
}


double pointToLineDistance(
  const Point2D & point,
  const LineModel & line
)
{
  if (!line.valid)
  {
    return
      std::numeric_limits<
        double
      >::infinity();
  }


  return
    std::abs(
      line.nx
      *
      point.x
      +
      line.ny
      *
      point.y
      -
      line.c
    );
}


ClusterFeatures
computeClusterFeatures(
  const std::vector<Point2D> & points
)
{
  ClusterFeatures features;


  if (points.empty())
  {
    return features;
  }


  features.point_count =
    points.size();


  double cx = 0.0;
  double cy = 0.0;


  double nearest =
    std::numeric_limits<
      double
    >::infinity();


  for (
    const auto & p :
    points
  )
  {
    cx += p.x;

    cy += p.y;


    nearest =
      std::min(
        nearest,
        std::hypot(
          p.x,
          p.y
        )
      );
  }


  cx /=
    static_cast<double>(
      points.size()
    );

  cy /=
    static_cast<double>(
      points.size()
    );


  features.centroid_x =
    cx;

  features.centroid_y =
    cy;


  features.centroid_distance =
    std::hypot(
      cx,
      cy
    );


  features.nearest_distance =
    nearest;


  features.bearing =
    std::atan2(
      cy,
      cx
    );


  /*
   * Build local radial/tangential coordinates.
   */

  const double radial_x =
    std::cos(
      features.bearing
    );

  const double radial_y =
    std::sin(
      features.bearing
    );


  const double tangent_x =
    -radial_y;

  const double tangent_y =
    radial_x;


  double min_radial =
    std::numeric_limits<
      double
    >::infinity();


  double max_radial =
    -std::numeric_limits<
      double
    >::infinity();


  double min_tangent =
    std::numeric_limits<
      double
    >::infinity();


  double max_tangent =
    -std::numeric_limits<
      double
    >::infinity();


  for (
    const auto & p :
    points
  )
  {
    const double radial =
      p.x * radial_x
      +
      p.y * radial_y;


    const double tangent =
      p.x * tangent_x
      +
      p.y * tangent_y;


    min_radial =
      std::min(
        min_radial,
        radial
      );


    max_radial =
      std::max(
        max_radial,
        radial
      );


    min_tangent =
      std::min(
        min_tangent,
        tangent
      );


    max_tangent =
      std::max(
        max_tangent,
        tangent
      );
  }


  features.radial_depth =
    std::max(
      0.0,
      max_radial
      -
      min_radial
    );


  features.tangential_width =
    std::max(
      0.0,
      max_tangent
      -
      min_tangent
    );


  /*
   * PCA.
   */

  const LineModel pca =
    fitLineTLS(
      points
    );


  if (pca.valid)
  {
    features.major_length =
      pca.length;


    features.linearity =
      pca.linearity;


    double min_normal =
      std::numeric_limits<
        double
      >::infinity();


    double max_normal =
      -std::numeric_limits<
        double
      >::infinity();


    for (
      const auto & p :
      points
    )
    {
      const double normal_projection =
        pca.nx
        *
        (
          p.x
          -
          pca.centroid_x
        )
        +
        pca.ny
        *
        (
          p.y
          -
          pca.centroid_y
        );


      min_normal =
        std::min(
          min_normal,
          normal_projection
        );


      max_normal =
        std::max(
          max_normal,
          normal_projection
        );
    }


    features.minor_length =
      std::max(
        0.0,
        max_normal
        -
        min_normal
      );
  }


  features.valid =
    true;


  return features;
}


std::vector<LineModel>
splitAndFitLines(
  const std::vector<Point2D> & points,
  double split_threshold,
  std::size_t min_points,
  int max_depth
)
{
  std::vector<LineModel> lines;


  if (
    points.size()
      <
    min_points
    ||
    min_points < 2U
  )
  {
    return lines;
  }


  splitRecursive(
    points,
    0U,
    points.size(),
    split_threshold,
    min_points,
    0,
    std::max(
      1,
      max_depth
    ),
    lines
  );


  return lines;
}

}  // namespace lidar_perception
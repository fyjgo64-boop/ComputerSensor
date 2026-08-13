#include "lidar_perception/recovery_wall_detector.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <vector>


namespace lidar_perception
{

namespace
{

constexpr double kPi =
  3.14159265358979323846;


inline double deg2rad(
  double deg
)
{
  return
    deg
    *
    kPi
    /
    180.0;
}


inline double clampDot(
  double v
)
{
  return
    std::clamp(
      v,
      -1.0,
      1.0
    );
}


/*
 * Distance between a point and an axis-aligned rectangle.
 *
 * Used to decide whether the complete rotating robot envelope
 * could touch the 2.4m platform.
 */

inline double pointToAxisAlignedRectangleDistance(
  double x,
  double y,
  double min_x,
  double max_x,
  double min_y,
  double max_y
)
{
  const double dx =
    x < min_x
    ?
    min_x - x
    :
    x > max_x
    ?
    x - max_x
    :
    0.0;


  const double dy =
    y < min_y
    ?
    min_y - y
    :
    y > max_y
    ?
    y - max_y
    :
    0.0;


  return
    std::hypot(
      dx,
      dy
    );
}

}  // namespace


using std::placeholders::_1;


RecoveryWallDetector::RecoveryWallDetector()
:
  Node(
    "recovery_wall_detector"
  )
{
  scan_topic_ =
    this->declare_parameter<std::string>(
      "scan_topic",
      "/scan"
    );


  base_frame_ =
    this->declare_parameter<std::string>(
      "base_frame",
      "base_link"
    );


  platform_state_topic_ =
    this->declare_parameter<std::string>(
      "platform_state_topic",
      "/lidar/platform_state"
    );


  wall_valid_topic_ =
    this->declare_parameter<std::string>(
      "wall_valid_topic",
      "/lidar/recovery/wall_valid"
    );


  wall_distances_topic_ =
    this->declare_parameter<std::string>(
      "wall_distances_topic",
      "/lidar/recovery/wall_distances"
    );


  wall_angle_topic_ =
    this->declare_parameter<std::string>(
      "wall_angle_topic",
      "/lidar/recovery/wall_angle_error"
    );


  rotation_safe_topic_ =
    this->declare_parameter<std::string>(
      "rotation_safe_topic",
      "/lidar/recovery/rotation_safe"
    );


  backup_valid_topic_ =
    this->declare_parameter<std::string>(
      "backup_valid_topic",
      "/lidar/recovery/backup_position_valid"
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
   * Recovery wall preprocessing.
   */

  wall_segment_config_.base_gap =
    this->declare_parameter<double>(
      "wall_segment.base_gap",
      0.05
    );


  wall_segment_config_.range_scale =
    this->declare_parameter<double>(
      "wall_segment.range_scale",
      2.0
    );


  wall_segment_config_.min_gap =
    this->declare_parameter<double>(
      "wall_segment.min_gap",
      0.04
    );


  wall_segment_config_.max_gap =
    this->declare_parameter<double>(
      "wall_segment.max_gap",
      0.20
    );


  wall_segment_config_.max_missing_rays =
    static_cast<int>(
      this->declare_parameter<int64_t>(
        "wall_segment.max_missing_rays",
        2
      )
    );


  /*
   * Split-and-Merge line extraction.
   */

  split_threshold_ =
    this->declare_parameter<double>(
      "line.split_threshold",
      0.03
    );


  split_min_points_ =
    static_cast<std::size_t>(
      std::max<int64_t>(
        4,
        this->declare_parameter<int64_t>(
          "line.split_min_points",
          6
        )
      )
    );


  split_max_depth_ =
    static_cast<int>(
      this->declare_parameter<int64_t>(
        "line.split_max_depth",
        8
      )
    );


  /*
   * Wall candidate filter.
   *
   * 15cm cube and about 30cm robot faces
   * should not satisfy a 60cm wall-length requirement.
   */

  wall_min_length_ =
    this->declare_parameter<double>(
      "wall.min_length",
      0.60
    );


  wall_max_rms_error_ =
    this->declare_parameter<double>(
      "wall.max_rms_error",
      0.035
    );


  wall_min_linearity_ =
    this->declare_parameter<double>(
      "wall.min_linearity",
      0.94
    );


  direction_tolerance_rad_ =
    deg2rad(
      this->declare_parameter<double>(
        "wall.direction_tolerance_deg",
        25.0
      )
    );


  field_size_tolerance_ =
    this->declare_parameter<double>(
      "wall.field_size_tolerance",
      0.30
    );


  /*
   * Competition geometry.
   */

  field_size_ =
    this->declare_parameter<double>(
      "field.size",
      3.80
    );


  platform_size_ =
    this->declare_parameter<double>(
      "field.platform_size",
      2.40
    );


  platform_border_ =
    0.5
    *
    (
      field_size_
      -
      platform_size_
    );


  /*
   * Robot geometry.
   */

  robot_width_ =
    this->declare_parameter<double>(
      "robot.width",
      0.30
    );


  robot_length_ =
    this->declare_parameter<double>(
      "robot.length",
      0.30
    );


  safety_margin_ =
    this->declare_parameter<double>(
      "robot.backup_safety_margin",
      0.05
    );


  rotation_margin_ =
    this->declare_parameter<double>(
      "robot.rotation_margin",
      0.03
    );


  alignment_tolerance_rad_ =
    deg2rad(
      this->declare_parameter<double>(
        "robot.alignment_tolerance_deg",
        5.0
      )
    );


  /*
   * ON/OFF platform hysteresis.
   */

  off_platform_enter_distance_ =
    this->declare_parameter<double>(
      "platform_state.off_enter_distance",
      0.62
    );


  on_platform_enter_distance_ =
    this->declare_parameter<double>(
      "platform_state.on_enter_distance",
      0.78
    );


  state_confirm_frames_ =
    static_cast<int>(
      std::max<int64_t>(
        1,
        this->declare_parameter<int64_t>(
          "platform_state.confirm_frames",
          3
        )
      )
    );


  if (
    off_platform_enter_distance_
      >=
    on_platform_enter_distance_
  )
  {
    RCLCPP_WARN(
      this->get_logger(),
      "off_enter_distance should be smaller than on_enter_distance; "
      "using defaults 0.62/0.78"
    );


    off_platform_enter_distance_ =
      0.62;


    on_platform_enter_distance_ =
      0.78;
  }


  /*
   * Subscribe LiDAR.
   */

  scan_sub_ =
    this->create_subscription<
      sensor_msgs::msg::LaserScan
    >(
      scan_topic_,
      rclcpp::SensorDataQoS().keep_last(1),
      std::bind(
        &RecoveryWallDetector::scanCallback,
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


  platform_state_pub_ =
    this->create_publisher<
      std_msgs::msg::Bool
    >(
      platform_state_topic_,
      state_qos
    );


  wall_valid_pub_ =
    this->create_publisher<
      std_msgs::msg::Bool
    >(
      wall_valid_topic_,
      10
    );


  wall_distances_pub_ =
    this->create_publisher<
      geometry_msgs::msg::Vector3Stamped
    >(
      wall_distances_topic_,
      10
    );


  wall_angle_pub_ =
    this->create_publisher<
      std_msgs::msg::Float32
    >(
      wall_angle_topic_,
      10
    );


  rotation_safe_pub_ =
    this->create_publisher<
      std_msgs::msg::Bool
    >(
      rotation_safe_topic_,
      10
    );


  backup_valid_pub_ =
    this->create_publisher<
      std_msgs::msg::Bool
    >(
      backup_valid_topic_,
      10
    );


  RCLCPP_INFO(
    this->get_logger(),
    "recovery_wall_detector started: "
    "field=%.2fm platform=%.2fm border=%.2fm",
    field_size_,
    platform_size_,
    platform_border_
  );
}


std::vector<LineModel>
RecoveryWallDetector::extractWallCandidates(
  const std::vector<Point2D> & points,
  const sensor_msgs::msg::LaserScan & scan
) const
{
  std::vector<LineModel> candidates;


  /*
   * First divide scan into physically continuous sections.
   */

  const auto contiguous_segments =
    segmentOrderedPoints(
      points,
      scan,
      wall_segment_config_,
      false
    );


  for (
    const auto & segment :
    contiguous_segments
  )
  {
    if (
      segment.size()
        <
      split_min_points_
    )
    {
      continue;
    }


    /*
     * Split curved/L-shaped/corner structures
     * into straight lines.
     */

    const auto lines =
      splitAndFitLines(
        segment,
        split_threshold_,
        split_min_points_,
        split_max_depth_
      );


    for (
      const auto & line :
      lines
    )
    {
      if (!line.valid)
      {
        continue;
      }


      if (
        line.length
          <
        wall_min_length_
      )
      {
        continue;
      }


      if (
        line.rms_error
          >
        wall_max_rms_error_
      )
      {
        continue;
      }


      if (
        line.linearity
          <
        wall_min_linearity_
      )
      {
        continue;
      }


      candidates.push_back(
        line
      );
    }
  }


  return candidates;
}


RecoveryWallDetector::DirectionalWall
RecoveryWallDetector::findDirectionalWall(
  const std::vector<LineModel> & lines,
  double dir_x,
  double dir_y
) const
{
  DirectionalWall result;


  const double norm =
    std::hypot(
      dir_x,
      dir_y
    );


  if (
    norm < 1e-9
  )
  {
    return result;
  }


  dir_x /=
    norm;

  dir_y /=
    norm;


  const double min_dot =
    std::cos(
      direction_tolerance_rad_
    );


  for (
    const auto & line :
    lines
  )
  {
    const double dot =
      clampDot(
        line.nx * dir_x
        +
        line.ny * dir_y
      );


    if (
      dot
        <
      min_dot
    )
    {
      continue;
    }


    if (
      !result.valid
      ||
      dot
        >
      result.alignment_dot + 1e-6
      ||
      (
        std::abs(
          dot
          -
          result.alignment_dot
        )
        <=
        1e-6
        &&
        line.c
          <
        result.distance
      )
    )
    {
      result.valid =
        true;


      result.distance =
        line.c;


      result.alignment_dot =
        dot;
    }
  }


  return result;
}


void
RecoveryWallDetector::updatePlatformState(
  bool geometry_valid,
  double nearest_wall_distance
)
{
  /*
   * Do not change state when wall geometry is unreliable.
   */

  if (
    !geometry_valid
    ||
    !std::isfinite(
      nearest_wall_distance
    )
  )
  {
    on_counter_ =
      0;

    off_counter_ =
      0;

    return;
  }


  const bool indicates_off =
    nearest_wall_distance
      <
    off_platform_enter_distance_;


  const bool indicates_on =
    nearest_wall_distance
      >
    on_platform_enter_distance_;


  switch (
    platform_state_
  )
  {
    case PlatformState::UNKNOWN:
    {
      if (indicates_off)
      {
        ++off_counter_;

        on_counter_ =
          0;
      }
      else if (indicates_on)
      {
        ++on_counter_;

        off_counter_ =
          0;
      }
      else
      {
        on_counter_ =
          0;

        off_counter_ =
          0;
      }


      if (
        off_counter_
          >=
        state_confirm_frames_
      )
      {
        platform_state_ =
          PlatformState::OFF_PLATFORM;


        off_counter_ =
          0;
      }
      else if (
        on_counter_
          >=
        state_confirm_frames_
      )
      {
        platform_state_ =
          PlatformState::ON_PLATFORM;


        on_counter_ =
          0;
      }

      break;
    }


    case PlatformState::ON_PLATFORM:
    {
      if (indicates_off)
      {
        ++off_counter_;
      }
      else
      {
        off_counter_ =
          0;
      }


      if (
        off_counter_
          >=
        state_confirm_frames_
      )
      {
        platform_state_ =
          PlatformState::OFF_PLATFORM;


        off_counter_ =
          0;
      }

      break;
    }


    case PlatformState::OFF_PLATFORM:
    {
      if (indicates_on)
      {
        ++on_counter_;
      }
      else
      {
        on_counter_ =
          0;
      }


      if (
        on_counter_
          >=
        state_confirm_frames_
      )
      {
        platform_state_ =
          PlatformState::ON_PLATFORM;


        on_counter_ =
          0;
      }

      break;
    }
  }
}


bool
RecoveryWallDetector::computeRotationSafe(
  double front,
  double left,
  double right
) const
{
  if (
    !std::isfinite(front)
    ||
    !std::isfinite(left)
    ||
    !std::isfinite(right)
  )
  {
    return false;
  }


  /*
   * Check whether two side walls actually
   * agree with 3.8m field geometry.
   */

  const double side_sum =
    left + right;


  if (
    std::abs(
      side_sum
      -
      field_size_
    )
      >
    field_size_tolerance_
  )
  {
    return false;
  }


  /*
   * Recovery wall coordinate:
   *
   * x:
   * distance from selected nearest wall inward
   *
   * y:
   * distance from right outer wall
   *
   * after robot aligns its front to selected wall.
   */

  const double x =
    front;


  const double y =
    right;


  /*
   * 30 x 30 cm robot rotating envelope:
   *
   * radius = half diagonal.
   */

  const double rotation_radius =
    std::hypot(
      0.5 * robot_length_,
      0.5 * robot_width_
    );


  const double required_clearance =
    rotation_radius
    +
    rotation_margin_;


  /*
   * Clearance to any outer fence.
   */

  const double outer_wall_clearance =
    std::min(
      {
        x,
        field_size_ - x,
        y,
        field_size_ - y
      }
    );


  if (
    outer_wall_clearance
      <=
    required_clearance
  )
  {
    return false;
  }


  /*
   * Platform occupies:
   *
   * [0.7, 3.1] x [0.7, 3.1]
   *
   * inside the 3.8m field.
   */

  const double platform_min =
    platform_border_;


  const double platform_max =
    field_size_
    -
    platform_border_;


  /*
   * Distance from robot center to entire
   * 2.4 x 2.4 platform rectangle.
   *
   * This also handles platform corners correctly.
   */

  const double platform_clearance =
    pointToAxisAlignedRectangleDistance(
      x,
      y,
      platform_min,
      platform_max,
      platform_min,
      platform_max
    );


  /*
   * The full rotating envelope must not touch
   * the platform edge/corner.
   */

  return
    platform_clearance
      >
    required_clearance;
}


bool
RecoveryWallDetector::computeBackupPositionValid(
  double front,
  double left,
  double right,
  double wall_angle_error
) const
{
  (void)front;


  /*
   * Only meaningful while outside platform.
   */

  if (
    platform_state_
      !=
    PlatformState::OFF_PLATFORM
  )
  {
    return false;
  }


  if (
    !std::isfinite(left)
    ||
    !std::isfinite(right)
    ||
    !std::isfinite(
      wall_angle_error
    )
  )
  {
    return false;
  }


  /*
   * Car must first point toward nearest fence.
   */

  if (
    std::abs(
      wall_angle_error
    )
      >
    alignment_tolerance_rad_
  )
  {
    return false;
  }


  /*
   * Validate 3.8m field width.
   */

  if (
    std::abs(
      (
        left + right
      )
      -
      field_size_
    )
      >
    field_size_tolerance_
  )
  {
    return false;
  }


  /*
   * Platform begins 0.70m from each outer wall.
   *
   * Robot center must additionally leave:
   *
   * half robot width
   *
   * +
   *
   * safety margin.
   */

  const double required_side_clearance =
    platform_border_
    +
    0.5 * robot_width_
    +
    safety_margin_;


  /*
   * With:
   *
   * platform_border = 0.70
   * robot_width     = 0.30
   * margin          = 0.05
   *
   * required distance becomes:
   *
   * 0.70 + 0.15 + 0.05
   *
   * = 0.90m
   */

  return
    left
      >=
    required_side_clearance
    &&
    right
      >=
    required_side_clearance;
}


void
RecoveryWallDetector::publishOutputs(
  const sensor_msgs::msg::LaserScan & scan,
  bool wall_valid,
  double front,
  double left,
  double right,
  double wall_angle_error,
  bool rotation_safe,
  bool backup_valid
)
{
  /*
   * Wall geometry validity.
   */

  std_msgs::msg::Bool wall_valid_msg;


  wall_valid_msg.data =
    wall_valid;


  wall_valid_pub_->publish(
    wall_valid_msg
  );


  /*
   * Vector semantics:
   *
   * x = front wall distance
   * y = left wall distance
   * z = right wall distance
   *
   * These are Recovery Wall Frame semantics.
   */

  geometry_msgs::msg::Vector3Stamped distances_msg;


  distances_msg.header.stamp =
    scan.header.stamp;


  distances_msg.header.frame_id =
    base_frame_;


  distances_msg.vector.x =
    front;


  distances_msg.vector.y =
    left;


  distances_msg.vector.z =
    right;


  wall_distances_pub_->publish(
    distances_msg
  );


  /*
   * Positive:
   * nearest-wall normal lies to the robot's left
   * relative to current front direction.
   *
   * Unit: rad.
   */

  std_msgs::msg::Float32 angle_msg;


  angle_msg.data =
    static_cast<float>(
      wall_angle_error
    );


  wall_angle_pub_->publish(
    angle_msg
  );


  /*
   * Is it geometrically safe to rotate the
   * complete robot envelope at current point?
   */

  std_msgs::msg::Bool rotation_msg;


  rotation_msg.data =
    rotation_safe;


  rotation_safe_pub_->publish(
    rotation_msg
  );


  /*
   * If true:
   *
   * robot is aligned
   * +
   * left/right position is safely inside platform width
   *
   * therefore straight reverse can enter platform.
   */

  std_msgs::msg::Bool backup_msg;


  backup_msg.data =
    backup_valid;


  backup_valid_pub_->publish(
    backup_msg
  );


  /*
   * Bool semantics:
   *
   * true  = ON_PLATFORM
   * false = OFF_PLATFORM
   *
   * UNKNOWN is not published.
   */

  if (
    platform_state_
      !=
    PlatformState::UNKNOWN
  )
  {
    std_msgs::msg::Bool state_msg;


    state_msg.data =
      platform_state_
      ==
      PlatformState::ON_PLATFORM;


    platform_state_pub_->publish(
      state_msg
    );
  }
}


void
RecoveryWallDetector::scanCallback(
  const sensor_msgs::msg::LaserScan::SharedPtr msg
)
{
  const double nan =
    std::numeric_limits<
      double
    >::quiet_NaN();


  /*
   * Raw scan → robot-frame points.
   */

  const auto points =
    scanToPoints(
      *msg,
      scan_config_
    );


  /*
   * Extract long straight wall candidates.
   */

  const auto walls =
    extractWallCandidates(
      points,
      *msg
    );


  if (walls.empty())
  {
    updatePlatformState(
      false,
      nan
    );


    publishOutputs(
      *msg,
      false,
      nan,
      nan,
      nan,
      nan,
      false,
      false
    );


    return;
  }


  /*
   * Select nearest long wall.
   *
   * This becomes the wall that robot
   * should point its front toward.
   */

  const auto nearest_it =
    std::min_element(
      walls.begin(),
      walls.end(),

      [](
        const LineModel & a,
        const LineModel & b
      )
      {
        return
          a.c < b.c;
      }
    );


  const LineModel & nearest =
    *nearest_it;


  /*
   * Since c >= 0:
   *
   * nearest.n points from robot center
   * toward nearest outer fence.
   */

  const double front_dir_x =
    nearest.nx;


  const double front_dir_y =
    nearest.ny;


  /*
   * Desired left/right/back directions
   * after robot has aligned its front
   * to the nearest wall.
   */

  const double left_dir_x =
    -front_dir_y;


  const double left_dir_y =
    front_dir_x;


  const double right_dir_x =
    front_dir_y;


  const double right_dir_y =
    -front_dir_x;


  const double back_dir_x =
    -front_dir_x;


  const double back_dir_y =
    -front_dir_y;


  /*
   * Find the corresponding other three
   * sides of the square outer fence.
   */

  const DirectionalWall left_wall =
    findDirectionalWall(
      walls,
      left_dir_x,
      left_dir_y
    );


  const DirectionalWall right_wall =
    findDirectionalWall(
      walls,
      right_dir_x,
      right_dir_y
    );


  const DirectionalWall back_wall =
    findDirectionalWall(
      walls,
      back_dir_x,
      back_dir_y
    );


  const double front_distance =
    nearest.c;


  const double left_distance =
    left_wall.valid
    ?
    left_wall.distance
    :
    nan;


  const double right_distance =
    right_wall.valid
    ?
    right_wall.distance
    :
    nan;


  /*
   * Robot current front is +X = 0 rad.
   *
   * Therefore nearest wall normal angle
   * is directly the desired rotation error.
   */

  const double nearest_normal_angle =
    std::atan2(
      front_dir_y,
      front_dir_x
    );


  const double wall_angle_error =
    normalizeAngle(
      nearest_normal_angle
    );


  /*
   * Very important:
   *
   * Do not believe a random long object is a field wall.
   *
   * Validate complete 3.8m square geometry:
   *
   * left + right ≈ 3.8
   *
   * front + back ≈ 3.8
   */

  bool geometry_valid =
    left_wall.valid
    &&
    right_wall.valid
    &&
    back_wall.valid;


  if (geometry_valid)
  {
    const bool side_pair_ok =
      std::abs(
        (
          left_distance
          +
          right_distance
        )
        -
        field_size_
      )
      <=
      field_size_tolerance_;


    const bool front_back_pair_ok =
      std::abs(
        (
          front_distance
          +
          back_wall.distance
        )
        -
        field_size_
      )
      <=
      field_size_tolerance_;


    geometry_valid =
      side_pair_ok
      &&
      front_back_pair_ok;
  }


  /*
   * Update ON/OFF platform state.
   */

  updatePlatformState(
    geometry_valid,
    front_distance
  );


  /*
   * Rotation safety considers BOTH:
   *
   * outer fence
   *
   * and
   *
   * invisible 6cm platform edge.
   */

  const bool rotation_safe =
    geometry_valid
    &&
    computeRotationSafe(
      front_distance,
      left_distance,
      right_distance
    );


  /*
   * Ready to reverse?
   */

  const bool backup_valid =
    geometry_valid
    &&
    computeBackupPositionValid(
      front_distance,
      left_distance,
      right_distance,
      wall_angle_error
    );


  publishOutputs(
    *msg,
    geometry_valid,
    front_distance,
    left_distance,
    right_distance,
    wall_angle_error,
    rotation_safe,
    backup_valid
  );


  RCLCPP_INFO_THROTTLE(
    this->get_logger(),
    *this->get_clock(),
    500,

    "walls=%zu valid=%d "
    "front=%.3f left=%.3f right=%.3f "
    "angle=%.1fdeg "
    "rot_safe=%d backup=%d state=%s",

    walls.size(),

    geometry_valid
    ?
    1
    :
    0,

    front_distance,

    left_distance,

    right_distance,

    wall_angle_error
    *
    180.0
    /
    kPi,

    rotation_safe
    ?
    1
    :
    0,

    backup_valid
    ?
    1
    :
    0,

    platform_state_
      ==
    PlatformState::ON_PLATFORM
    ?
    "ON"
    :
    platform_state_
      ==
    PlatformState::OFF_PLATFORM
    ?
    "OFF"
    :
    "UNKNOWN"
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
      lidar_perception::RecoveryWallDetector
    >()
  );


  rclcpp::shutdown();


  return 0;
}

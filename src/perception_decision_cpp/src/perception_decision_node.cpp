// Copyright 2026 ComputerSensor contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <computer_sensor_interfaces/msg/april_tag_detection_array.hpp>
#include <computer_sensor_interfaces/msg/lidar_cluster_array.hpp>
#include <computer_sensor_interfaces/msg/target_info.hpp>
#include <rcl_interfaces/msg/set_parameters_result.hpp>
#include <rclcpp/rclcpp.hpp>

#include "perception_decision_cpp/fusion_core.hpp"

namespace perception_decision_cpp
{

class PerceptionDecisionNode final : public rclcpp::Node
{
public:
  PerceptionDecisionNode()
  : Node("perception_decision")
  {
    tag_topic_ = declare_parameter<std::string>("tag_topic", "/apriltag/detections");
    lidar_topic_ = declare_parameter<std::string>("lidar_topic", "/lidar/objects");
    output_topic_ = declare_parameter<std::string>("output_topic", "/perception/target_info");
    base_frame_ = declare_parameter<std::string>("base_frame", "base_link");
    output_rate_hz_ = declare_parameter<double>("output_rate_hz", 50.0);
    tag_timeout_s_ = declare_parameter<double>("tag_timeout_s", 0.25);
    lidar_timeout_s_ = declare_parameter<double>("lidar_timeout_s", 0.25);
    max_pair_skew_s_ = declare_parameter<double>("max_pair_skew_s", 0.15);
    camera_yaw_offset_rad_ = degrees_to_radians(
      declare_parameter<double>("camera_yaw_offset_deg", 0.0));
    camera_horizontal_fov_rad_ = degrees_to_radians(
      declare_parameter<double>("camera_horizontal_fov_deg", 60.0));
    fusion_config_.max_angular_error_rad = degrees_to_radians(
      declare_parameter<double>("association_max_angle_deg", 12.0));
    fusion_config_.min_distance_m = declare_parameter<double>("min_lidar_distance_m", 0.12);
    fusion_config_.max_distance_m = declare_parameter<double>("max_lidar_distance_m", 4.5);
    const int min_points = declare_parameter<int>("min_lidar_points", 3);
    const int stable_frames = declare_parameter<int>("stable_frames", 3);
    push_ready_max_bearing_rad_ = degrees_to_radians(
      declare_parameter<double>("push_ready_max_bearing_deg", 8.0));
    pose_base_confidence_ = declare_parameter<int>("pose_base_confidence", 85);
    fallback_base_confidence_ = declare_parameter<int>("fallback_base_confidence", 60);
    opponent_base_confidence_ = declare_parameter<int>("opponent_base_confidence", 60);
    pushable_tag_ids_ = declare_parameter<std::vector<std::int64_t>>(
      "pushable_tag_ids", std::vector<std::int64_t>{0, 1, 2});
    excluded_tag_id_ = declare_parameter<std::int64_t>("excluded_tag_id", -1);
    opponent_config_.enabled = declare_parameter<bool>("opponent_detection_enabled", true);
    const int opponent_min_points = declare_parameter<int>("opponent_min_lidar_points", 3);

    validate_parameters(min_points, stable_frames, opponent_min_points);
    fusion_config_.min_lidar_points = static_cast<std::uint16_t>(min_points);
    opponent_config_.min_lidar_points = static_cast<std::uint16_t>(opponent_min_points);
    stable_frames_required_ = static_cast<std::uint32_t>(stable_frames);
    parameter_callback_handle_ = add_on_set_parameters_callback(
      std::bind(&PerceptionDecisionNode::set_parameters, this, std::placeholders::_1));

    const auto input_qos = rclcpp::QoS(rclcpp::KeepLast(1)).reliable();
    tag_sub_ = create_subscription<TagArray>(
      tag_topic_, input_qos,
      std::bind(&PerceptionDecisionNode::tag_callback, this, std::placeholders::_1));
    lidar_sub_ = create_subscription<LidarArray>(
      lidar_topic_, input_qos,
      std::bind(&PerceptionDecisionNode::lidar_callback, this, std::placeholders::_1));
    output_pub_ = create_publisher<TargetInfo>(
      output_topic_, rclcpp::QoS(rclcpp::KeepLast(1)).reliable());
    timer_ = create_wall_timer(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::duration<double>(1.0 / output_rate_hz_)),
      std::bind(&PerceptionDecisionNode::publish_decision, this));

    RCLCPP_INFO(
      get_logger(),
      "Fusion ready: tags=%s lidar=%s output=%s rate=%.1fHz gate=%.1fdeg "
      "opponent_min_points=%u push_ready_gate=%.1fdeg",
      tag_topic_.c_str(), lidar_topic_.c_str(), output_topic_.c_str(), output_rate_hz_,
      radians_to_degrees(fusion_config_.max_angular_error_rad),
      static_cast<unsigned int>(opponent_config_.min_lidar_points),
      radians_to_degrees(push_ready_max_bearing_rad_));
    RCLCPP_WARN(
      get_logger(),
      "Uncalibrated tag bearing uses configured camera_horizontal_fov_deg=%.1f; calibrate camera "
      "and camera_yaw_offset_deg before competition",
      radians_to_degrees(camera_horizontal_fov_rad_));
  }

private:
  using TagArray = computer_sensor_interfaces::msg::AprilTagDetectionArray;
  using LidarArray = computer_sensor_interfaces::msg::LidarClusterArray;
  using TargetInfo = computer_sensor_interfaces::msg::TargetInfo;

  static constexpr double kPi = 3.14159265358979323846;
  static constexpr std::uint16_t kUnknownDistanceMm = 0xFFFFU;

  static double degrees_to_radians(const double degrees)
  {
    return degrees * kPi / 180.0;
  }

  static double radians_to_degrees(const double radians)
  {
    return radians * 180.0 / kPi;
  }

  void validate_parameters(
    const int min_points, const int stable_frames, const int opponent_min_points)
  {
    const double camera_fov = camera_horizontal_fov_rad_;
    const double association_gate = fusion_config_.max_angular_error_rad;
    const bool finite_positive_rates =
      std::isfinite(output_rate_hz_) && output_rate_hz_ > 0.0 &&
      std::isfinite(tag_timeout_s_) && tag_timeout_s_ > 0.0 &&
      std::isfinite(lidar_timeout_s_) && lidar_timeout_s_ > 0.0 &&
      std::isfinite(max_pair_skew_s_) && max_pair_skew_s_ >= 0.0;
    const bool valid_camera_fov =
      std::isfinite(camera_fov) && camera_fov > 0.0 && !(camera_fov >= kPi);
    const bool valid_association_gate =
      std::isfinite(association_gate) && association_gate > 0.0 && association_gate <= kPi;
    const bool valid_angles =
      std::isfinite(camera_yaw_offset_rad_) && valid_camera_fov && valid_association_gate &&
      std::isfinite(push_ready_max_bearing_rad_) && push_ready_max_bearing_rad_ >= 0.0 &&
      push_ready_max_bearing_rad_ <= fusion_config_.max_angular_error_rad;
    const bool valid_distances =
      std::isfinite(fusion_config_.min_distance_m) &&
      std::isfinite(fusion_config_.max_distance_m) &&
      fusion_config_.min_distance_m >= 0.0 &&
      fusion_config_.max_distance_m >= fusion_config_.min_distance_m;
    if (!finite_positive_rates || !valid_angles || !valid_distances || min_points < 1 ||
      min_points > std::numeric_limits<std::uint16_t>::max() || stable_frames < 1 ||
      pose_base_confidence_ < 0 || pose_base_confidence_ > 100 ||
      fallback_base_confidence_ < 0 || fallback_base_confidence_ > 100 ||
      opponent_base_confidence_ < 0 || opponent_base_confidence_ > 100 ||
      opponent_min_points < 1 ||
      opponent_min_points > std::numeric_limits<std::uint16_t>::max() ||
      pushable_tag_ids_.empty() || !is_valid_excluded_tag_id(excluded_tag_id_))
    {
      throw std::invalid_argument("Invalid perception_decision parameter");
    }
  }

  static bool is_valid_excluded_tag_id(const std::int64_t id)
  {
    return id == -1 || id == 0 || id == 1 || id == 2;
  }

  rcl_interfaces::msg::SetParametersResult set_parameters(
    const std::vector<rclcpp::Parameter> & parameters)
  {
    rcl_interfaces::msg::SetParametersResult result;
    result.successful = true;
    for (const auto & parameter : parameters) {
      if (parameter.get_name() != "excluded_tag_id") {
        continue;
      }
      if (parameter.get_type() != rclcpp::ParameterType::PARAMETER_INTEGER ||
        !is_valid_excluded_tag_id(parameter.as_int()))
      {
        result.successful = false;
        result.reason = "excluded_tag_id must be -1, 0, 1, or 2";
        return result;
      }
      const auto next_excluded_tag_id = parameter.as_int();
      if (next_excluded_tag_id != excluded_tag_id_) {
        excluded_tag_id_ = next_excluded_tag_id;
        reset_tracking();
        const std::string excluded_tag_text = std::to_string(excluded_tag_id_);
        RCLCPP_WARN(
          get_logger(), "Target exclusion changed immediately: excluded_tag_id=%s",
          excluded_tag_text.c_str());
      }
    }
    return result;
  }

  bool is_known_score_tag(const std::int32_t id) const
  {
    return std::find(pushable_tag_ids_.begin(), pushable_tag_ids_.end(), id) !=
           pushable_tag_ids_.end();
  }

  std::vector<TagObservation> make_tag_observations(
    const TagArray & message, const bool include_excluded) const
  {
    std::vector<TagObservation> observations;
    observations.reserve(message.detections.size());
    for (const auto & detection : message.detections) {
      if (!is_known_score_tag(detection.id) ||
        (!include_excluded && detection.id == excluded_tag_id_))
      {
        continue;
      }
      const double x = detection.pose.position.x;
      const double z = detection.pose.position.z;
      const bool pose_valid =
        std::isfinite(detection.reprojection_error) && std::isfinite(x) && std::isfinite(z) &&
        z > 0.0;
      double bearing = 0.0;
      if (pose_valid) {
        // REP-103 camera optical x points right; robot/base_link y points left.
        bearing = camera_yaw_offset_rad_ - std::atan2(x, z);
      } else {
        const double half_image_width = detection.image_center.x;
        const double horizontal_offset = detection.center_offset.x;
        if (!std::isfinite(half_image_width) || half_image_width <= 1.0 ||
          !std::isfinite(horizontal_offset))
        {
          continue;
        }
        const double normalized_offset = std::clamp(
          horizontal_offset / half_image_width, -1.0, 1.0);
        bearing = camera_yaw_offset_rad_ -
          normalized_offset * camera_horizontal_fov_rad_ * 0.5;
      }
      observations.push_back(
        TagObservation{detection.id, normalize_angle(bearing), pose_valid});
    }
    return observations;
  }

  static std::vector<LidarObservation> make_lidar_observations(const LidarArray & message)
  {
    std::vector<LidarObservation> observations;
    observations.reserve(message.clusters.size());
    for (const auto & cluster : message.clusters) {
      observations.push_back(
        LidarObservation{
          cluster.id, cluster.angle, cluster.distance, cluster.width, cluster.point_count});
    }
    return observations;
  }

  static rclcpp::Time message_time_or_received(
    const builtin_interfaces::msg::Time & stamp, const rclcpp::Time & received)
  {
    const rclcpp::Time message_time(stamp, RCL_ROS_TIME);
    return message_time.nanoseconds() == 0 ? received : message_time;
  }

  void tag_callback(const TagArray::ConstSharedPtr message)
  {
    tags_ = message;
    tag_received_at_ = now();
    update_match();
  }

  void lidar_callback(const LidarArray::ConstSharedPtr message)
  {
    lidar_ = message;
    lidar_received_at_ = now();
    update_match();
  }

  void reset_tracking()
  {
    match_.reset();
    last_target_class_.reset();
    last_tag_id_ = TagArray::NO_SELECTION;
    last_lidar_id_ = -1;
    stable_count_ = 0;
  }

  void update_match()
  {
    if (!tags_ || !lidar_) {
      return;
    }
    const rclcpp::Time tag_stamp = message_time_or_received(tags_->header.stamp, tag_received_at_);
    const rclcpp::Time lidar_stamp = message_time_or_received(
      lidar_->header.stamp, lidar_received_at_);
    if (tag_stamp.nanoseconds() == last_processed_tag_stamp_ns_ &&
      lidar_stamp.nanoseconds() == last_processed_lidar_stamp_ns_)
    {
      return;
    }
    last_processed_tag_stamp_ns_ = tag_stamp.nanoseconds();
    last_processed_lidar_stamp_ns_ = lidar_stamp.nanoseconds();
    if (std::abs((tag_stamp - lidar_stamp).seconds()) > max_pair_skew_s_) {
      reset_tracking();
      return;
    }

    const auto all_tags = make_tag_observations(*tags_, true);
    const auto allowed_score_tags = make_tag_observations(*tags_, false);
    const auto candidate = select_nearest_target(
      allowed_score_tags, all_tags, make_lidar_observations(*lidar_), fusion_config_,
      opponent_config_);
    if (!candidate) {
      reset_tracking();
      return;
    }
    const bool same_target =
      last_target_class_ && candidate->target_class == *last_target_class_ &&
      candidate->tag_id == last_tag_id_ && candidate->lidar_id == last_lidar_id_;
    if (candidate->target_class == TargetClass::kAvoid ||
      !is_target_aligned(candidate->bearing_rad, push_ready_max_bearing_rad_))
    {
      stable_count_ = 0U;
    } else if (same_target) {
      stable_count_ = std::min(stable_count_ + 1U, stable_frames_required_);
    } else {
      stable_count_ = 1U;
    }
    last_target_class_ = candidate->target_class;
    last_tag_id_ = candidate->tag_id;
    last_lidar_id_ = candidate->lidar_id;
    match_ = candidate;
  }

  bool inputs_are_fresh(const rclcpp::Time & current_time) const
  {
    if (!tags_ || !lidar_) {
      return false;
    }
    const double tag_age = (current_time - tag_received_at_).seconds();
    const double lidar_age = (current_time - lidar_received_at_).seconds();
    return tag_age >= 0.0 && tag_age <= tag_timeout_s_ &&
           lidar_age >= 0.0 && lidar_age <= lidar_timeout_s_;
  }

  std::uint8_t confidence_for(const FusionMatch & match) const
  {
    if (match.target_class == TargetClass::kOpponent) {
      return static_cast<std::uint8_t>(opponent_base_confidence_);
    }
    const int base = match.tag_pose_bearing_valid ?
      pose_base_confidence_ : fallback_base_confidence_;
    const double quality = std::clamp(
      1.0 - match.angular_error_rad / fusion_config_.max_angular_error_rad, 0.0, 1.0);
    return static_cast<std::uint8_t>(
      std::clamp(std::lround(base + static_cast<double>(100 - base) * quality), 0L, 100L));
  }

  void publish_decision()
  {
    const rclcpp::Time current_time = now();
    TargetInfo output;
    output.header.stamp = current_time;
    output.header.frame_id = base_frame_;
    output.target = TargetInfo::TARGET_NONE;
    output.bearing_deg = 0;
    output.distance_mm = kUnknownDistanceMm;
    output.confidence = 0;
    output.flags = 0;
    output.simulated = false;

    if (inputs_are_fresh(current_time) && match_) {
      const std::int32_t bearing = static_cast<std::int32_t>(
        std::lround(radians_to_degrees(match_->bearing_rad)));
      const std::int32_t distance = static_cast<std::int32_t>(
        std::lround(match_->distance_m * 1000.0));
      output.target = match_->target_class == TargetClass::kOpponent ?
        TargetInfo::TARGET_OPPONENT :
        (match_->target_class == TargetClass::kAvoid ?
        TargetInfo::TARGET_AVOID : TargetInfo::TARGET_SCORE);
      output.bearing_deg = static_cast<std::int16_t>(std::clamp(bearing, -180, 180));
      output.distance_mm = static_cast<std::uint16_t>(
        std::clamp(distance, 0, static_cast<std::int32_t>(kUnknownDistanceMm - 1U)));
      output.confidence = confidence_for(*match_);
      output.flags = static_cast<std::uint8_t>(
        TargetInfo::FLAG_TARGET_VALID |
        TargetInfo::FLAG_BEARING_VALID |
        TargetInfo::FLAG_DISTANCE_VALID);
      if (match_->target_class != TargetClass::kAvoid &&
        stable_count_ >= stable_frames_required_)
      {
        output.flags = static_cast<std::uint8_t>(
          output.flags | TargetInfo::FLAG_TARGET_STABLE);
      }
      RCLCPP_INFO_THROTTLE(
        get_logger(), *get_clock(), 1000,
        "%s tag=%d cluster=%d bearing=%ddeg distance=%umm width=%.3fm confidence=%u stable=%s",
        output.target == TargetInfo::TARGET_OPPONENT ? "OPPONENT" :
        (output.target == TargetInfo::TARGET_AVOID ? "AVOID" : "SCORE"),
        match_->tag_id, match_->lidar_id, output.bearing_deg,
        static_cast<unsigned int>(output.distance_mm),
        match_->lidar_width_m,
        static_cast<unsigned int>(output.confidence),
        (output.flags & TargetInfo::FLAG_TARGET_STABLE) != 0U ? "true" : "false");
    } else {
      reset_tracking();
    }
    output_pub_->publish(output);
  }

  std::string tag_topic_;
  std::string lidar_topic_;
  std::string output_topic_;
  std::string base_frame_;
  double output_rate_hz_{50.0};
  double tag_timeout_s_{0.25};
  double lidar_timeout_s_{0.25};
  double max_pair_skew_s_{0.15};
  double camera_yaw_offset_rad_{0.0};
  double camera_horizontal_fov_rad_{0.0};
  double push_ready_max_bearing_rad_{0.0};
  FusionConfig fusion_config_;
  OpponentConfig opponent_config_;
  int pose_base_confidence_{85};
  int fallback_base_confidence_{60};
  int opponent_base_confidence_{60};
  std::vector<std::int64_t> pushable_tag_ids_;
  std::int64_t excluded_tag_id_{-1};
  std::uint32_t stable_frames_required_{3};

  TagArray::ConstSharedPtr tags_;
  LidarArray::ConstSharedPtr lidar_;
  rclcpp::Time tag_received_at_{0, 0, RCL_ROS_TIME};
  rclcpp::Time lidar_received_at_{0, 0, RCL_ROS_TIME};
  std::int64_t last_processed_tag_stamp_ns_{-1};
  std::int64_t last_processed_lidar_stamp_ns_{-1};
  std::optional<FusionMatch> match_;
  std::optional<TargetClass> last_target_class_;
  std::int32_t last_tag_id_{TagArray::NO_SELECTION};
  std::int32_t last_lidar_id_{-1};
  std::uint32_t stable_count_{0};

  rclcpp::Subscription<TagArray>::SharedPtr tag_sub_;
  rclcpp::Subscription<LidarArray>::SharedPtr lidar_sub_;
  rclcpp::Publisher<TargetInfo>::SharedPtr output_pub_;
  rclcpp::TimerBase::SharedPtr timer_;
  rclcpp::node_interfaces::OnSetParametersCallbackHandle::SharedPtr parameter_callback_handle_;
};

}  // namespace perception_decision_cpp

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  try {
    rclcpp::spin(std::make_shared<perception_decision_cpp::PerceptionDecisionNode>());
  } catch (const std::exception & error) {
    RCLCPP_FATAL(rclcpp::get_logger("perception_decision"), "%s", error.what());
    rclcpp::shutdown();
    return 1;
  }
  rclcpp::shutdown();
  return 0;
}

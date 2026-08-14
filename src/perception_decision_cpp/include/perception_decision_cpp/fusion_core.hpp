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

#ifndef PERCEPTION_DECISION_CPP__FUSION_CORE_HPP_
#define PERCEPTION_DECISION_CPP__FUSION_CORE_HPP_

#include <cstdint>
#include <optional>
#include <vector>

namespace perception_decision_cpp
{

struct TagObservation
{
  std::int32_t id{0};
  double bearing_rad{0.0};
  bool pose_bearing_valid{false};
};

struct LidarObservation
{
  std::int32_t id{0};
  double bearing_rad{0.0};
  double distance_m{0.0};
  double width_m{0.0};
  std::uint16_t point_count{0};
};

struct FusionConfig
{
  double max_angular_error_rad{0.0};
  double min_distance_m{0.0};
  double max_distance_m{0.0};
  std::uint16_t min_lidar_points{0};
};

struct OpponentConfig
{
  bool enabled{true};
  std::uint16_t min_lidar_points{3};
};

enum class TargetClass : std::uint8_t
{
  kScore,
  kOpponent,
  kAvoid
};

struct FusionMatch
{
  TargetClass target_class{TargetClass::kScore};
  std::int32_t tag_id{0};
  std::int32_t lidar_id{0};
  double bearing_rad{0.0};
  double distance_m{0.0};
  double lidar_width_m{0.0};
  double angular_error_rad{0.0};
  bool tag_pose_bearing_valid{false};
  std::uint16_t lidar_point_count{0};
};

double normalize_angle(double angle_rad);

bool is_target_aligned(double bearing_rad, double max_abs_bearing_rad);

std::optional<FusionMatch> select_nearest_fused_target(
  const std::vector<TagObservation> & tags,
  const std::vector<LidarObservation> & clusters,
  const FusionConfig & config);

std::optional<FusionMatch> select_nearest_target(
  const std::vector<TagObservation> & allowed_score_tags,
  const std::vector<TagObservation> & all_detected_tags,
  const std::vector<LidarObservation> & clusters,
  const FusionConfig & fusion_config,
  const OpponentConfig & opponent_config);

}  // namespace perception_decision_cpp

#endif  // PERCEPTION_DECISION_CPP__FUSION_CORE_HPP_

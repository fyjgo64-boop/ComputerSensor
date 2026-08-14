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

#include "perception_decision_cpp/fusion_core.hpp"

#include <cmath>
#include <limits>
#include <set>

namespace perception_decision_cpp
{

namespace
{
constexpr double kTwoPi = 6.28318530717958647692;
constexpr double kComparisonTolerance = 1.0e-9;

bool match_is_better(const FusionMatch & candidate, const FusionMatch & current)
{
  if (candidate.distance_m < current.distance_m - kComparisonTolerance) {
    return true;
  }
  if (candidate.distance_m > current.distance_m + kComparisonTolerance) {
    return false;
  }
  if (candidate.angular_error_rad < current.angular_error_rad - kComparisonTolerance) {
    return true;
  }
  if (candidate.angular_error_rad > current.angular_error_rad + kComparisonTolerance) {
    return false;
  }
  return candidate.tag_id < current.tag_id;
}

int target_safety_priority(const TargetClass target_class)
{
  switch (target_class) {
    case TargetClass::kAvoid:
      return 0;
    case TargetClass::kScore:
      return 1;
    case TargetClass::kOpponent:
    default:
      return 2;
  }
}

bool overall_match_is_better(const FusionMatch & candidate, const FusionMatch & current)
{
  if (candidate.distance_m < current.distance_m - kComparisonTolerance) {
    return true;
  }
  if (candidate.distance_m > current.distance_m + kComparisonTolerance) {
    return false;
  }
  const int candidate_priority = target_safety_priority(candidate.target_class);
  const int current_priority = target_safety_priority(current.target_class);
  if (candidate_priority != current_priority) {
    return candidate_priority < current_priority;
  }
  return match_is_better(candidate, current);
}

bool valid_cluster(const LidarObservation & cluster, const FusionConfig & config)
{
  return std::isfinite(cluster.bearing_rad) && std::isfinite(cluster.distance_m) &&
         cluster.distance_m >= config.min_distance_m &&
         cluster.distance_m <= config.max_distance_m &&
         cluster.point_count >= config.min_lidar_points;
}

std::vector<FusionMatch> associate_tags_to_lidar(
  const std::vector<TagObservation> & tags,
  const std::vector<LidarObservation> & clusters,
  const FusionConfig & config)
{
  std::vector<FusionMatch> matches;
  matches.reserve(tags.size());
  for (const auto & tag : tags) {
    if (!std::isfinite(tag.bearing_rad)) {
      continue;
    }
    std::optional<FusionMatch> best_for_tag;
    for (const auto & cluster : clusters) {
      if (!valid_cluster(cluster, config)) {
        continue;
      }
      const double error = std::abs(normalize_angle(cluster.bearing_rad - tag.bearing_rad));
      if (!std::isfinite(error) || error > config.max_angular_error_rad) {
        continue;
      }
      const FusionMatch candidate{
        TargetClass::kScore,
        tag.id,
        cluster.id,
        normalize_angle(cluster.bearing_rad),
        cluster.distance_m,
        cluster.width_m,
        error,
        tag.pose_bearing_valid,
        cluster.point_count};
      if (!best_for_tag ||
        candidate.angular_error_rad < best_for_tag->angular_error_rad - kComparisonTolerance ||
        (std::abs(candidate.angular_error_rad - best_for_tag->angular_error_rad) <=
        kComparisonTolerance && candidate.distance_m < best_for_tag->distance_m))
      {
        best_for_tag = candidate;
      }
    }
    if (best_for_tag) {
      matches.push_back(*best_for_tag);
    }
  }
  return matches;
}
}  // namespace

double normalize_angle(const double angle_rad)
{
  if (!std::isfinite(angle_rad)) {
    return std::numeric_limits<double>::quiet_NaN();
  }
  return std::remainder(angle_rad, kTwoPi);
}

bool is_target_aligned(const double bearing_rad, const double max_abs_bearing_rad)
{
  if (!std::isfinite(bearing_rad) || !std::isfinite(max_abs_bearing_rad) ||
    max_abs_bearing_rad < 0.0)
  {
    return false;
  }
  return std::abs(normalize_angle(bearing_rad)) <= max_abs_bearing_rad;
}

std::optional<FusionMatch> select_nearest_fused_target(
  const std::vector<TagObservation> & tags,
  const std::vector<LidarObservation> & clusters,
  const FusionConfig & config)
{
  if (!std::isfinite(config.max_angular_error_rad) ||
    config.max_angular_error_rad < 0.0 ||
    !std::isfinite(config.min_distance_m) ||
    !std::isfinite(config.max_distance_m) ||
    config.min_distance_m < 0.0 ||
    config.max_distance_m < config.min_distance_m)
  {
    return std::nullopt;
  }

  std::optional<FusionMatch> best;
  for (const auto & candidate : associate_tags_to_lidar(tags, clusters, config)) {
    if (!best || match_is_better(candidate, *best)) {
      best = candidate;
    }
  }
  return best;
}

std::optional<FusionMatch> select_nearest_target(
  const std::vector<TagObservation> & allowed_score_tags,
  const std::vector<TagObservation> & all_detected_tags,
  const std::vector<LidarObservation> & clusters,
  const FusionConfig & fusion_config,
  const OpponentConfig & opponent_config)
{
  const auto score = select_nearest_fused_target(
    allowed_score_tags, clusters, fusion_config);

  std::set<std::int32_t> allowed_tag_ids;
  for (const auto & tag : allowed_score_tags) {
    allowed_tag_ids.insert(tag.id);
  }

  std::set<std::int32_t> tagged_cluster_ids;
  std::optional<FusionMatch> avoid;
  for (auto match : associate_tags_to_lidar(all_detected_tags, clusters, fusion_config)) {
    tagged_cluster_ids.insert(match.lidar_id);
    if (allowed_tag_ids.count(match.tag_id) == 0U) {
      match.target_class = TargetClass::kAvoid;
      if (!avoid || match_is_better(match, *avoid)) {
        avoid = match;
      }
    }
  }

  std::optional<FusionMatch> opponent;
  if (opponent_config.enabled && opponent_config.min_lidar_points >= 1) {
    for (const auto & cluster : clusters) {
      if (!valid_cluster(cluster, fusion_config) ||
        cluster.point_count < opponent_config.min_lidar_points ||
        tagged_cluster_ids.count(cluster.id) != 0U)
      {
        continue;
      }
      const FusionMatch candidate{
        TargetClass::kOpponent,
        -1,
        cluster.id,
        normalize_angle(cluster.bearing_rad),
        cluster.distance_m,
        cluster.width_m,
        0.0,
        false,
        cluster.point_count};
      if (!opponent || match_is_better(candidate, *opponent)) {
        opponent = candidate;
      }
    }
  }

  std::optional<FusionMatch> selected;
  for (const auto & candidate : {avoid, score, opponent}) {
    if (candidate && (!selected || overall_match_is_better(*candidate, *selected))) {
      selected = candidate;
    }
  }
  return selected;
}

}  // namespace perception_decision_cpp

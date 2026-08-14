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
}  // namespace

double normalize_angle(const double angle_rad)
{
  if (!std::isfinite(angle_rad)) {
    return std::numeric_limits<double>::quiet_NaN();
  }
  return std::remainder(angle_rad, kTwoPi);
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
  for (const auto & tag : tags) {
    if (!std::isfinite(tag.bearing_rad)) {
      continue;
    }
    for (const auto & cluster : clusters) {
      if (!std::isfinite(cluster.bearing_rad) || !std::isfinite(cluster.distance_m) ||
        cluster.distance_m < config.min_distance_m ||
        cluster.distance_m > config.max_distance_m ||
        cluster.point_count < config.min_lidar_points)
      {
        continue;
      }
      const double error = std::abs(normalize_angle(cluster.bearing_rad - tag.bearing_rad));
      if (!std::isfinite(error) || error > config.max_angular_error_rad) {
        continue;
      }
      const FusionMatch candidate{
        tag.id,
        cluster.id,
        normalize_angle(cluster.bearing_rad),
        cluster.distance_m,
        error,
        tag.pose_bearing_valid,
        cluster.point_count};
      if (!best || match_is_better(candidate, *best)) {
        best = candidate;
      }
    }
  }
  return best;
}

}  // namespace perception_decision_cpp

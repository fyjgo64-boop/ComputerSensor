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

#include <gtest/gtest.h>

#include <cmath>
#include <vector>

#include "perception_decision_cpp/fusion_core.hpp"

namespace
{
constexpr double kPi = 3.14159265358979323846;

perception_decision_cpp::FusionConfig default_config()
{
  return {12.0 * kPi / 180.0, 0.12, 4.5, 3};
}
}  // namespace

TEST(FusionCore, SelectsNearestLidarAssociatedPushTarget)
{
  const std::vector<perception_decision_cpp::TagObservation> tags{
    {0, -0.30, false}, {1, 0.20, true}};
  const std::vector<perception_decision_cpp::LidarObservation> clusters{
    {10, -0.28, 1.20, 10}, {11, 0.18, 0.65, 8}};
  const auto result = perception_decision_cpp::select_nearest_fused_target(
    tags, clusters, default_config());
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->tag_id, 1);
  EXPECT_EQ(result->lidar_id, 11);
  EXPECT_NEAR(result->distance_m, 0.65, 1.0e-9);
  EXPECT_TRUE(result->tag_pose_bearing_valid);
}

TEST(FusionCore, RejectsClusterOutsideAngularGate)
{
  const std::vector<perception_decision_cpp::TagObservation> tags{{0, 0.0, false}};
  const std::vector<perception_decision_cpp::LidarObservation> clusters{{5, 0.5, 0.4, 20}};
  EXPECT_FALSE(perception_decision_cpp::select_nearest_fused_target(
    tags, clusters, default_config()).has_value());
}

TEST(FusionCore, AssociatesAcrossPlusMinusPiBoundary)
{
  const std::vector<perception_decision_cpp::TagObservation> tags{{0, kPi - 0.04, true}};
  const std::vector<perception_decision_cpp::LidarObservation> clusters{
    {7, -kPi + 0.03, 1.0, 5}};
  const auto result = perception_decision_cpp::select_nearest_fused_target(
    tags, clusters, default_config());
  ASSERT_TRUE(result.has_value());
  EXPECT_NEAR(result->angular_error_rad, 0.07, 1.0e-9);
}

TEST(FusionCore, RejectsNoiseAndOutOfRangeClusters)
{
  const std::vector<perception_decision_cpp::TagObservation> tags{{0, 0.0, false}};
  const std::vector<perception_decision_cpp::LidarObservation> clusters{
    {1, 0.0, 0.5, 2}, {2, 0.0, 5.0, 20}};
  EXPECT_FALSE(perception_decision_cpp::select_nearest_fused_target(
    tags, clusters, default_config()).has_value());
}

TEST(FusionCore, BreaksEqualRangeTieByAssociationErrorThenTagId)
{
  const std::vector<perception_decision_cpp::TagObservation> tags{
    {2, 0.05, false}, {1, 0.01, false}};
  const std::vector<perception_decision_cpp::LidarObservation> clusters{{4, 0.0, 1.0, 10}};
  const auto result = perception_decision_cpp::select_nearest_fused_target(
    tags, clusters, default_config());
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->tag_id, 1);
}

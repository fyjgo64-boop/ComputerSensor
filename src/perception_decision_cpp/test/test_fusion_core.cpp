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
#include <limits>
#include <vector>

#include "perception_decision_cpp/fusion_core.hpp"

namespace
{
constexpr double kPi = 3.14159265358979323846;

perception_decision_cpp::FusionConfig default_config()
{
  return {12.0 * kPi / 180.0, 0.12, 4.5, 3};
}

perception_decision_cpp::OpponentConfig default_opponent_config()
{
  return {true, 3};
}
}  // namespace

TEST(FusionCore, SelectsNearestLidarAssociatedPushTarget)
{
  const std::vector<perception_decision_cpp::TagObservation> tags{
    {0, -0.30, false}, {1, 0.20, true}};
  const std::vector<perception_decision_cpp::LidarObservation> clusters{
    {10, -0.28, 1.20, 0.25, 10}, {11, 0.18, 0.65, 0.25, 8}};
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
  const std::vector<perception_decision_cpp::LidarObservation> clusters{
    {5, 0.5, 0.4, 0.25, 20}};
  EXPECT_FALSE(perception_decision_cpp::select_nearest_fused_target(
    tags, clusters, default_config()).has_value());
}

TEST(FusionCore, AssociatesAcrossPlusMinusPiBoundary)
{
  const std::vector<perception_decision_cpp::TagObservation> tags{{0, kPi - 0.04, true}};
  const std::vector<perception_decision_cpp::LidarObservation> clusters{
    {7, -kPi + 0.03, 1.0, 0.25, 5}};
  const auto result = perception_decision_cpp::select_nearest_fused_target(
    tags, clusters, default_config());
  ASSERT_TRUE(result.has_value());
  EXPECT_NEAR(result->angular_error_rad, 0.07, 1.0e-9);
}

TEST(FusionCore, RejectsNoiseAndOutOfRangeClusters)
{
  const std::vector<perception_decision_cpp::TagObservation> tags{{0, 0.0, false}};
  const std::vector<perception_decision_cpp::LidarObservation> clusters{
    {1, 0.0, 0.5, 0.25, 2}, {2, 0.0, 5.0, 0.25, 20}};
  EXPECT_FALSE(perception_decision_cpp::select_nearest_fused_target(
    tags, clusters, default_config()).has_value());
}

TEST(FusionCore, BreaksEqualRangeTieByAssociationErrorThenTagId)
{
  const std::vector<perception_decision_cpp::TagObservation> tags{
    {2, 0.05, false}, {1, 0.01, false}};
  const std::vector<perception_decision_cpp::LidarObservation> clusters{
    {4, 0.0, 1.0, 0.25, 10}};
  const auto result = perception_decision_cpp::select_nearest_fused_target(
    tags, clusters, default_config());
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->tag_id, 1);
}

TEST(FusionCore, SelectsNearestRadarOnlyOpponent)
{
  const std::vector<perception_decision_cpp::LidarObservation> clusters{
    {4, -0.2, 1.4, 0.30, 8}, {5, 0.3, 0.8, 0.32, 7}, {6, 0.0, 0.6, 0.10, 2}};
  const auto result = perception_decision_cpp::select_nearest_target(
    {}, {}, clusters, default_config(), default_opponent_config());
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->target_class, perception_decision_cpp::TargetClass::kOpponent);
  EXPECT_EQ(result->lidar_id, 5);
  EXPECT_NEAR(result->lidar_width_m, 0.32, 1.0e-9);
}

TEST(FusionCore, MarksAnExcludedTagBoxAsAvoid)
{
  const std::vector<perception_decision_cpp::TagObservation> all_tags{{2, 0.1, true}};
  const std::vector<perception_decision_cpp::LidarObservation> clusters{
    {7, 0.1, 0.7, 0.30, 9}};
  const auto result = perception_decision_cpp::select_nearest_target(
    {}, all_tags, clusters, default_config(), default_opponent_config());
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->target_class, perception_decision_cpp::TargetClass::kAvoid);
  EXPECT_EQ(result->tag_id, 2);
  EXPECT_EQ(result->lidar_id, 7);
}

TEST(FusionCore, NearestForbiddenTagTakesSafetyPriority)
{
  const std::vector<perception_decision_cpp::TagObservation> allowed_tags{{0, -0.2, true}};
  const std::vector<perception_decision_cpp::TagObservation> all_tags{
    {0, -0.2, true}, {2, 0.1, true}};
  const std::vector<perception_decision_cpp::LidarObservation> clusters{
    {3, -0.2, 1.0, 0.25, 8}, {4, 0.1, 0.6, 0.25, 8}};
  const auto result = perception_decision_cpp::select_nearest_target(
    allowed_tags, all_tags, clusters, default_config(), default_opponent_config());
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->target_class, perception_decision_cpp::TargetClass::kAvoid);
  EXPECT_EQ(result->lidar_id, 4);
}

TEST(FusionCore, ChoosesNearestAcrossScoreBoxAndOpponent)
{
  const std::vector<perception_decision_cpp::TagObservation> tags{{0, -0.2, true}};
  const std::vector<perception_decision_cpp::LidarObservation> clusters{
    {3, -0.2, 1.2, 0.25, 8}, {4, 0.3, 0.9, 0.30, 8}};
  const auto result = perception_decision_cpp::select_nearest_target(
    tags, tags, clusters, default_config(), default_opponent_config());
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->target_class, perception_decision_cpp::TargetClass::kOpponent);
  EXPECT_EQ(result->lidar_id, 4);
}

TEST(FusionCore, PrefersTaggedScoreBoxWhenRangesAreEqual)
{
  const std::vector<perception_decision_cpp::TagObservation> tags{{1, -0.2, true}};
  const std::vector<perception_decision_cpp::LidarObservation> clusters{
    {3, -0.2, 0.9, 0.25, 8}, {4, 0.3, 0.9, 0.08, 4}};
  const auto result = perception_decision_cpp::select_nearest_target(
    tags, tags, clusters, default_config(), default_opponent_config());
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->target_class, perception_decision_cpp::TargetClass::kScore);
  EXPECT_EQ(result->tag_id, 1);
}

TEST(FusionCore, AcceptsPartialOpponentProfileButRejectsPointNoise)
{
  const std::vector<perception_decision_cpp::LidarObservation> clusters{
    {1, 0.0, 0.5, 0.02, 2}, {2, 0.1, 0.6, 0.06, 3}};
  const auto result = perception_decision_cpp::select_nearest_target(
    {}, {}, clusters, default_config(), default_opponent_config());
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->lidar_id, 2);
}

TEST(FusionCore, PushAlignmentRequiresFiniteBearingInsideGate)
{
  constexpr double gate = 8.0 * kPi / 180.0;
  EXPECT_TRUE(perception_decision_cpp::is_target_aligned(0.0, gate));
  EXPECT_TRUE(perception_decision_cpp::is_target_aligned(gate, gate));
  EXPECT_TRUE(perception_decision_cpp::is_target_aligned(-gate, gate));
  EXPECT_FALSE(perception_decision_cpp::is_target_aligned(9.0 * kPi / 180.0, gate));
  EXPECT_FALSE(perception_decision_cpp::is_target_aligned(
      std::numeric_limits<double>::quiet_NaN(), gate));
}

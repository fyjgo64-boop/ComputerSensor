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

#include "apriltag_detector_cpp/target_selection.hpp"

using apriltag_detector_cpp::TargetRank;
using apriltag_detector_cpp::target_is_nearer;

TEST(TargetSelection, UsesMetricPoseDistanceWhenAvailable)
{
  const TargetRank near{1, true, 0.8, 100.0};
  const TargetRank far{2, true, 1.4, 500.0};
  EXPECT_TRUE(target_is_nearer(near, far));
  EXPECT_FALSE(target_is_nearer(far, near));
}

TEST(TargetSelection, FallsBackToLargerImageAreaWithoutCalibration)
{
  const TargetRank larger{1, false, 0.0, 900.0};
  const TargetRank smaller{2, false, 0.0, 400.0};
  EXPECT_TRUE(target_is_nearer(larger, smaller));
  EXPECT_FALSE(target_is_nearer(smaller, larger));
}

TEST(TargetSelection, PrefersAValidPoseAndHasDeterministicTieBreak)
{
  const TargetRank solved{2, true, 2.0, 100.0};
  const TargetRank unsolved{0, false, 0.0, 1000.0};
  const TargetRank lower_id{0, false, 0.0, 100.0};
  const TargetRank higher_id{1, false, 0.0, 100.0};
  EXPECT_TRUE(target_is_nearer(solved, unsolved));
  EXPECT_TRUE(target_is_nearer(lower_id, higher_id));
}

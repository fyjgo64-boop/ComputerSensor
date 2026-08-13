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

#ifndef APRILTAG_DETECTOR_CPP__TARGET_SELECTION_HPP_
#define APRILTAG_DETECTOR_CPP__TARGET_SELECTION_HPP_

namespace apriltag_detector_cpp
{

struct TargetRank
{
  int id{0};
  bool pose_valid{false};
  double distance_m{0.0};
  double image_area_px2{0.0};
};

inline bool target_is_nearer(const TargetRank & left, const TargetRank & right)
{
  if (left.pose_valid != right.pose_valid) {
    return left.pose_valid;
  }
  if (left.pose_valid && left.distance_m != right.distance_m) {
    return left.distance_m < right.distance_m;
  }
  if (!left.pose_valid && left.image_area_px2 != right.image_area_px2) {
    return left.image_area_px2 > right.image_area_px2;
  }
  return left.id < right.id;
}

}  // namespace apriltag_detector_cpp

#endif  // APRILTAG_DETECTOR_CPP__TARGET_SELECTION_HPP_

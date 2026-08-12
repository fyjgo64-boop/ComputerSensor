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

#include <array>
#include <stdexcept>

#include "stm32_link_cpp/target_info_protocol.hpp"

TEST(TargetInfoProtocol, EncodesSpecifiedExampleLittleEndian)
{
  const stm32_link_cpp::TargetInfo target{1U, -32, 780U, 94U, 0x0FU};
  const auto actual = stm32_link_cpp::encode_target_info(target, 0x37U);
  const std::array<uint8_t, stm32_link_cpp::kTargetInfoFrameSize> expected{
    0xA5U, 0x5AU, 0x10U, 0x37U, 0x01U, 0xE0U,
    0xFFU, 0x0CU, 0x03U, 0x5EU, 0x0FU, 0x2AU};
  EXPECT_EQ(actual, expected);
}

TEST(TargetInfoProtocol, RejectsInvalidBearingWhenFlaggedValid)
{
  const stm32_link_cpp::TargetInfo target{1U, 181, 780U, 94U, 0x0FU};
  EXPECT_FALSE(stm32_link_cpp::is_valid(target));
  EXPECT_THROW(stm32_link_cpp::encode_target_info(target, 0U), std::invalid_argument);
}

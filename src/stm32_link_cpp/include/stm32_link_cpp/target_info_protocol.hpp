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

#ifndef STM32_LINK_CPP__TARGET_INFO_PROTOCOL_HPP_
#define STM32_LINK_CPP__TARGET_INFO_PROTOCOL_HPP_

#include <array>
#include <cstddef>
#include <cstdint>

namespace stm32_link_cpp
{

constexpr uint8_t kHeader0 = 0xA5;
constexpr uint8_t kHeader1 = 0x5A;
constexpr uint8_t kTargetInfoType = 0x10;
constexpr std::size_t kTargetInfoFrameSize = 12;
constexpr uint16_t kUnknownDistanceMm = 0xFFFF;

struct TargetInfo
{
  uint8_t target{0};
  int16_t bearing_deg{0};
  uint16_t distance_mm{kUnknownDistanceMm};
  uint8_t confidence{0};
  uint8_t flags{0};
};

uint8_t crc8_smbus(const uint8_t * data, std::size_t length);
bool is_valid(const TargetInfo & target_info);
std::array<uint8_t, kTargetInfoFrameSize> encode_target_info(
  const TargetInfo & target_info, uint8_t sequence);

}  // namespace stm32_link_cpp

#endif  // STM32_LINK_CPP__TARGET_INFO_PROTOCOL_HPP_

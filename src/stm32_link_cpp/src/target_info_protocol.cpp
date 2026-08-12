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

#include "stm32_link_cpp/target_info_protocol.hpp"

#include <stdexcept>

namespace stm32_link_cpp
{

uint8_t crc8_smbus(const uint8_t * data, const std::size_t length)
{
  uint8_t crc = 0x00;
  for (std::size_t index = 0; index < length; ++index) {
    crc ^= data[index];
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x80U) != 0U ?
        static_cast<uint8_t>((crc << 1U) ^ 0x07U) :
        static_cast<uint8_t>(crc << 1U);
    }
  }
  return crc;
}

bool is_valid(const TargetInfo & target_info)
{
  constexpr uint8_t kKnownFlagsMask = 0x0F;
  constexpr uint8_t kBearingValid = 0x02;
  return target_info.target <= 4U && target_info.confidence <= 100U &&
         (target_info.flags & static_cast<uint8_t>(~kKnownFlagsMask)) == 0U &&
         ((target_info.flags & kBearingValid) == 0U ||
         (target_info.bearing_deg >= -180 && target_info.bearing_deg <= 180));
}

std::array<uint8_t, kTargetInfoFrameSize> encode_target_info(
  const TargetInfo & target_info, const uint8_t sequence)
{
  if (!is_valid(target_info)) {
    throw std::invalid_argument("TARGET_INFO field is outside the wire protocol range");
  }

  std::array<uint8_t, kTargetInfoFrameSize> frame{};
  frame[0] = kHeader0;
  frame[1] = kHeader1;
  frame[2] = kTargetInfoType;
  frame[3] = sequence;
  frame[4] = target_info.target;
  const auto bearing_bits = static_cast<uint16_t>(target_info.bearing_deg);
  frame[5] = static_cast<uint8_t>(bearing_bits & 0xFFU);
  frame[6] = static_cast<uint8_t>(bearing_bits >> 8U);
  frame[7] = static_cast<uint8_t>(target_info.distance_mm & 0xFFU);
  frame[8] = static_cast<uint8_t>(target_info.distance_mm >> 8U);
  frame[9] = target_info.confidence;
  frame[10] = target_info.flags;
  frame[11] = crc8_smbus(frame.data(), frame.size() - 1U);
  return frame;
}

}  // namespace stm32_link_cpp

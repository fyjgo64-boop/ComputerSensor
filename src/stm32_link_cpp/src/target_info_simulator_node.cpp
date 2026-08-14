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

#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>

#include <computer_sensor_interfaces/msg/target_info.hpp>
#include <rclcpp/rclcpp.hpp>

#include "stm32_link_cpp/target_info_protocol.hpp"

namespace stm32_link_cpp
{

class TargetInfoSimulatorNode final : public rclcpp::Node
{
public:
  TargetInfoSimulatorNode()
  : Node("target_info_simulator")
  {
    topic_ = declare_parameter<std::string>("output_topic", "/perception/target_info");
    period_ms_ = declare_parameter<int>("period_ms", 20);
    const int target = declare_parameter<int>("target", 1);
    const int bearing_deg = declare_parameter<int>("bearing_deg", -32);
    const int distance_mm = declare_parameter<int>("distance_mm", 780);
    const int confidence = declare_parameter<int>("confidence", 94);
    const int flags = declare_parameter<int>("flags", 15);
    if (period_ms_ <= 0 || target < 0 || target > 4 || bearing_deg < -32768 ||
      bearing_deg > 32767 || distance_mm < 0 || distance_mm > 65535 || confidence < 0 ||
      confidence > 100 || flags < 0 || flags > 15)
    {
      throw std::invalid_argument("Invalid TARGET_INFO simulator parameter");
    }
    target_info_.target = static_cast<uint8_t>(target);
    target_info_.bearing_deg = static_cast<int16_t>(bearing_deg);
    target_info_.distance_mm = static_cast<uint16_t>(distance_mm);
    target_info_.confidence = static_cast<uint8_t>(confidence);
    target_info_.flags = static_cast<uint8_t>(flags);
    if (!is_valid(target_info_)) {
      throw std::invalid_argument("Invalid TARGET_INFO simulator field combination");
    }

    pub_ = create_publisher<computer_sensor_interfaces::msg::TargetInfo>(
      topic_, rclcpp::QoS(rclcpp::KeepLast(1)).reliable());
    timer_ = create_wall_timer(std::chrono::milliseconds(period_ms_), [this]() {publish_target();});
    RCLCPP_INFO(
      get_logger(), "Simulating target=%u bearing=%ddeg distance=%umm confidence=%u at %.1fHz",
      target_info_.target, target_info_.bearing_deg, target_info_.distance_mm,
      target_info_.confidence, 1000.0 / static_cast<double>(period_ms_));
  }

private:
  void publish_target()
  {
    computer_sensor_interfaces::msg::TargetInfo message;
    message.header.stamp = now();
    message.header.frame_id = "base_link";
    message.target = target_info_.target;
    message.bearing_deg = target_info_.bearing_deg;
    message.distance_mm = target_info_.distance_mm;
    message.confidence = target_info_.confidence;
    message.flags = target_info_.flags;
    message.simulated = true;
    pub_->publish(std::move(message));
  }

  std::string topic_;
  int period_ms_{20};
  TargetInfo target_info_{};
  rclcpp::Publisher<computer_sensor_interfaces::msg::TargetInfo>::SharedPtr pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace stm32_link_cpp

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  try {
    rclcpp::spin(std::make_shared<stm32_link_cpp::TargetInfoSimulatorNode>());
  } catch (const std::exception & error) {
    RCLCPP_FATAL(rclcpp::get_logger("target_info_simulator"), "%s", error.what());
    rclcpp::shutdown();
    return 1;
  }
  rclcpp::shutdown();
  return 0;
}

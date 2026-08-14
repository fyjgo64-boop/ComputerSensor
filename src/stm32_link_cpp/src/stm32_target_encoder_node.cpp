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

#include <memory>
#include <string>

#include <computer_sensor_interfaces/msg/target_info.hpp>
#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/u_int8_multi_array.hpp>

#include "stm32_link_cpp/target_info_protocol.hpp"

namespace stm32_link_cpp
{

class Stm32TargetEncoderNode final : public rclcpp::Node
{
public:
  Stm32TargetEncoderNode()
  : Node("stm32_target_encoder")
  {
    input_topic_ = declare_parameter<std::string>("input_topic", "/perception/target_info");
    tx_topic_ = declare_parameter<std::string>("tx_topic", "/serial/tx");
    const auto qos = rclcpp::QoS(rclcpp::KeepLast(1)).reliable();
    tx_pub_ = create_publisher<std_msgs::msg::UInt8MultiArray>(tx_topic_, qos);
    target_sub_ = create_subscription<computer_sensor_interfaces::msg::TargetInfo>(
      input_topic_, qos,
      [this](const computer_sensor_interfaces::msg::TargetInfo::ConstSharedPtr message) {
        publish_frame(*message);
      });
    RCLCPP_INFO(
      get_logger(), "TARGET_INFO encoder input=%s tx=%s", input_topic_.c_str(),
      tx_topic_.c_str());
  }

private:
  void publish_frame(const computer_sensor_interfaces::msg::TargetInfo & message)
  {
    const TargetInfo target_info{
      message.target, message.bearing_deg, message.distance_mm, message.confidence, message.flags};
    if (!is_valid(target_info)) {
      RCLCPP_ERROR_THROTTLE(
        get_logger(), *get_clock(), 1000, "Rejected invalid TARGET_INFO semantic message");
      return;
    }
    const auto frame = encode_target_info(target_info, sequence_++);
    std_msgs::msg::UInt8MultiArray bytes;
    bytes.data.assign(frame.begin(), frame.end());
    tx_pub_->publish(std::move(bytes));
    ++sent_count_;
    if (sent_count_ == 1U) {
      RCLCPP_INFO(get_logger(), "First 12-byte TARGET_INFO frame published");
    }
  }

  std::string input_topic_;
  std::string tx_topic_;
  uint8_t sequence_{0};
  uint64_t sent_count_{0};
  rclcpp::Publisher<std_msgs::msg::UInt8MultiArray>::SharedPtr tx_pub_;
  rclcpp::Subscription<computer_sensor_interfaces::msg::TargetInfo>::SharedPtr target_sub_;
};

}  // namespace stm32_link_cpp

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<stm32_link_cpp::Stm32TargetEncoderNode>());
  rclcpp::shutdown();
  return 0;
}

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

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <computer_sensor_interfaces/msg/stm32_link_status.hpp>
#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/u_int8_multi_array.hpp>

namespace stm32_link_cpp
{

constexpr uint8_t kHeader = 0xA5;
constexpr uint8_t kVersion = 0x01;
constexpr uint8_t kPingType = 0x01;
constexpr uint8_t kPongType = 0x81;
constexpr std::size_t kFrameSize = 8;
constexpr std::size_t kCrcDataSize = 6;

uint16_t crc16_ccitt(const uint8_t * data, std::size_t length)
{
  uint16_t crc = 0xFFFF;
  for (std::size_t index = 0; index < length; ++index) {
    crc ^= static_cast<uint16_t>(data[index]) << 8U;
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x8000U) != 0U ?
        static_cast<uint16_t>((crc << 1U) ^ 0x1021U) :
        static_cast<uint16_t>(crc << 1U);
    }
  }
  return crc;
}

class Stm32LinkNode final : public rclcpp::Node
{
public:
  Stm32LinkNode()
  : Node("stm32_link")
  {
    rx_topic_ = declare_parameter<std::string>("rx_topic", "/serial/rx");
    tx_topic_ = declare_parameter<std::string>("tx_topic", "/serial/tx");
    status_topic_ = declare_parameter<std::string>("status_topic", "/stm32/link_status");
    ping_period_ms_ = declare_parameter<int>("ping_period_ms", 500);
    timeout_ms_ = declare_parameter<int>("timeout_ms", 1500);
    if (ping_period_ms_ < 10 || timeout_ms_ <= ping_period_ms_) {
      throw std::invalid_argument("ping_period_ms must be >= 10 and timeout_ms must be larger");
    }

    tx_pub_ = create_publisher<std_msgs::msg::UInt8MultiArray>(tx_topic_, 10);
    status_pub_ = create_publisher<computer_sensor_interfaces::msg::Stm32LinkStatus>(
      status_topic_, 10);
    rx_sub_ = create_subscription<std_msgs::msg::UInt8MultiArray>(
      rx_topic_, rclcpp::SensorDataQoS(),
      [this](const std_msgs::msg::UInt8MultiArray::ConstSharedPtr message) {
        receive_bytes(message->data);
      });
    ping_timer_ = create_wall_timer(
      std::chrono::milliseconds(ping_period_ms_), [this]() {send_ping();});
    status_timer_ = create_wall_timer(
      std::chrono::milliseconds(200), [this]() {publish_status();});

    RCLCPP_INFO(
      get_logger(), "STM32 link rx=%s tx=%s status=%s period=%dms timeout=%dms",
      rx_topic_.c_str(), tx_topic_.c_str(), status_topic_.c_str(), ping_period_ms_, timeout_ms_);
  }

private:
  void send_ping()
  {
    ++sequence_;
    std_msgs::msg::UInt8MultiArray message;
    message.data.resize(kFrameSize);
    message.data[0] = kHeader;
    message.data[1] = kVersion;
    message.data[2] = kPingType;
    message.data[3] = static_cast<uint8_t>(sequence_ & 0xFFU);
    message.data[4] = static_cast<uint8_t>(sequence_ >> 8U);
    message.data[5] = 0;
    const uint16_t crc = crc16_ccitt(message.data.data(), kCrcDataSize);
    message.data[6] = static_cast<uint8_t>(crc & 0xFFU);
    message.data[7] = static_cast<uint8_t>(crc >> 8U);
    last_ping_time_ = now();
    last_ping_sequence_ = sequence_;
    ++ping_count_;
    tx_pub_->publish(std::move(message));
  }

  void receive_bytes(const std::vector<uint8_t> & bytes)
  {
    for (const uint8_t byte : bytes) {
      if (frame_index_ == 0) {
        if (byte == kHeader) {
          frame_[frame_index_++] = byte;
        }
        continue;
      }

      frame_[frame_index_++] = byte;
      if (frame_index_ == kFrameSize) {
        parse_frame();
        frame_index_ = byte == kHeader ? 1U : 0U;
        if (frame_index_ == 1U) {
          frame_[0] = byte;
        }
      }
    }
  }

  void parse_frame()
  {
    const uint16_t received_crc =
      static_cast<uint16_t>(frame_[6]) | (static_cast<uint16_t>(frame_[7]) << 8U);
    if (received_crc != crc16_ccitt(frame_.data(), kCrcDataSize)) {
      ++crc_error_count_;
      return;
    }
    if (frame_[1] != kVersion || frame_[2] != kPongType) {
      ++format_error_count_;
      return;
    }

    const uint16_t received_sequence =
      static_cast<uint16_t>(frame_[3]) | (static_cast<uint16_t>(frame_[4]) << 8U);
    if (received_sequence != last_ping_sequence_) {
      ++format_error_count_;
      return;
    }

    const auto received_time = now();
    round_trip_ms_ = static_cast<float>(
      (received_time - last_ping_time_).nanoseconds()) / 1000000.0F;
    last_pong_time_ = received_time;
    last_sequence_ = received_sequence;
    ++pong_count_;
    if (!connected_) {
      RCLCPP_INFO(get_logger(), "STM32 USART3 link established");
    }
    connected_ = true;
  }

  void publish_status()
  {
    if (connected_ && (now() - last_pong_time_).nanoseconds() >
      static_cast<int64_t>(timeout_ms_) * 1000000LL)
    {
      connected_ = false;
      ++timeout_count_;
      RCLCPP_WARN(get_logger(), "STM32 USART3 link timed out");
    }

    computer_sensor_interfaces::msg::Stm32LinkStatus status;
    status.header.stamp = now();
    status.connected = connected_;
    status.last_sequence = last_sequence_;
    status.round_trip_ms = round_trip_ms_;
    status.ping_count = ping_count_;
    status.pong_count = pong_count_;
    status.crc_error_count = crc_error_count_;
    status.format_error_count = format_error_count_;
    status.timeout_count = timeout_count_;
    status_pub_->publish(status);
  }

  std::string rx_topic_;
  std::string tx_topic_;
  std::string status_topic_;
  int ping_period_ms_{500};
  int timeout_ms_{1500};
  std::array<uint8_t, kFrameSize> frame_{};
  std::size_t frame_index_{0};
  uint16_t sequence_{0};
  uint16_t last_ping_sequence_{0};
  uint16_t last_sequence_{0};
  uint64_t ping_count_{0};
  uint64_t pong_count_{0};
  uint64_t crc_error_count_{0};
  uint64_t format_error_count_{0};
  uint64_t timeout_count_{0};
  float round_trip_ms_{0.0F};
  bool connected_{false};
  rclcpp::Time last_ping_time_{0, 0, RCL_ROS_TIME};
  rclcpp::Time last_pong_time_{0, 0, RCL_ROS_TIME};
  rclcpp::Publisher<std_msgs::msg::UInt8MultiArray>::SharedPtr tx_pub_;
  rclcpp::Publisher<computer_sensor_interfaces::msg::Stm32LinkStatus>::SharedPtr status_pub_;
  rclcpp::Subscription<std_msgs::msg::UInt8MultiArray>::SharedPtr rx_sub_;
  rclcpp::TimerBase::SharedPtr ping_timer_;
  rclcpp::TimerBase::SharedPtr status_timer_;
};

}  // namespace stm32_link_cpp

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  try {
    rclcpp::spin(std::make_shared<stm32_link_cpp::Stm32LinkNode>());
  } catch (const std::exception & error) {
    RCLCPP_FATAL(rclcpp::get_logger("stm32_link"), "%s", error.what());
    rclcpp::shutdown();
    return 1;
  }
  rclcpp::shutdown();
  return 0;
}

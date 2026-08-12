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

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>

#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/laser_scan.hpp>

namespace lidar_monitor_cpp
{

class LidarMonitorNode final : public rclcpp::Node
{
public:
  LidarMonitorNode()
  : Node("lidar_monitor")
  {
    scan_topic_ = declare_parameter<std::string>("scan_topic", "/scan");
    stale_timeout_ = declare_parameter<double>("stale_timeout", 1.0);
    log_period_ = declare_parameter<double>("log_period", 2.0);
    if (stale_timeout_ <= 0.0 || log_period_ <= 0.0) {
      throw std::invalid_argument("stale_timeout and log_period must be positive");
    }
    scan_sub_ = create_subscription<sensor_msgs::msg::LaserScan>(
      scan_topic_, rclcpp::SensorDataQoS(),
      std::bind(&LidarMonitorNode::scan_callback, this, std::placeholders::_1));
    timer_ = create_wall_timer(
      std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::duration<double>(
        log_period_)),
      std::bind(&LidarMonitorNode::report, this));
  }

private:
  void scan_callback(const sensor_msgs::msg::LaserScan::ConstSharedPtr msg)
  {
    last_receive_time_ = std::chrono::steady_clock::now();
    have_scan_ = true;
    ++scan_count_;
    valid_count_ = 0;
    minimum_range_ = std::numeric_limits<float>::infinity();
    for (const float range : msg->ranges) {
      if (std::isfinite(range) && range >= msg->range_min && range <= msg->range_max) {
        ++valid_count_;
        minimum_range_ = std::min(minimum_range_, range);
      }
    }
    frame_id_ = msg->header.frame_id;
    ray_count_ = msg->ranges.size();
  }

  void report()
  {
    if (!have_scan_) {
      RCLCPP_WARN(get_logger(), "No LaserScan received on %s", scan_topic_.c_str());
      return;
    }
    const double age = std::chrono::duration<double>(
      std::chrono::steady_clock::now() - last_receive_time_).count();
    if (age > stale_timeout_) {
      RCLCPP_ERROR(
        get_logger(), "LaserScan stale: last message %.3f s ago on %s", age, scan_topic_.c_str());
      return;
    }
    RCLCPP_INFO(
      get_logger(), "scan=%zu frame=%s rays=%zu valid=%zu nearest=%.3f m age=%.3f s",
      scan_count_, frame_id_.c_str(), ray_count_, valid_count_, minimum_range_, age);
  }

  std::string scan_topic_;
  double stale_timeout_{1.0};
  double log_period_{2.0};
  bool have_scan_{false};
  std::size_t scan_count_{0};
  std::size_t ray_count_{0};
  std::size_t valid_count_{0};
  float minimum_range_{std::numeric_limits<float>::infinity()};
  std::string frame_id_;
  std::chrono::steady_clock::time_point last_receive_time_{};
  rclcpp::Subscription<sensor_msgs::msg::LaserScan>::SharedPtr scan_sub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace lidar_monitor_cpp

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<lidar_monitor_cpp::LidarMonitorNode>());
  rclcpp::shutdown();
  return 0;
}

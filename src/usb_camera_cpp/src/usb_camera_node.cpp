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
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/image_encodings.hpp>
#include <sensor_msgs/msg/camera_info.hpp>
#include <sensor_msgs/msg/image.hpp>

namespace usb_camera_cpp
{

class UsbCameraNode final : public rclcpp::Node
{
public:
  UsbCameraNode()
  : Node("usb_camera")
  {
    device_ = declare_parameter<std::string>("device", "/dev/video0");
    frame_id_ = declare_parameter<std::string>("frame_id", "camera_optical_frame");
    width_ = declare_parameter<int>("width", 640);
    height_ = declare_parameter<int>("height", 480);
    fps_ = declare_parameter<double>("fps", 30.0);
    image_topic_ = declare_parameter<std::string>("image_topic", "/camera/image_raw");
    info_topic_ = declare_parameter<std::string>("camera_info_topic", "/camera/camera_info");
    camera_matrix_ = declare_parameter<std::vector<double>>(
      "camera_matrix", std::vector<double>{});
    distortion_ = declare_parameter<std::vector<double>>(
      "distortion", std::vector<double>{});
    if (width_ <= 0 || height_ <= 0 || fps_ <= 0.0) {
      throw std::invalid_argument("width, height and fps must be positive");
    }
    if (!camera_matrix_.empty() && camera_matrix_.size() != 9U) {
      throw std::invalid_argument("camera_matrix must be empty or contain 9 values");
    }

    capture_.open(device_, cv::CAP_V4L2);
    if (!capture_.isOpened()) {
      throw std::runtime_error("Unable to open V4L2 camera " + device_);
    }
    capture_.set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'));
    capture_.set(cv::CAP_PROP_BUFFERSIZE, 1);
    capture_.set(cv::CAP_PROP_FRAME_WIDTH, width_);
    capture_.set(cv::CAP_PROP_FRAME_HEIGHT, height_);
    capture_.set(cv::CAP_PROP_FPS, fps_);

    const auto qos = rclcpp::SensorDataQoS().keep_last(1);
    image_pub_ = create_publisher<sensor_msgs::msg::Image>(image_topic_, qos);
    info_pub_ = create_publisher<sensor_msgs::msg::CameraInfo>(info_topic_, qos);
    timer_ = create_wall_timer(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::duration<double>(1.0 / fps_)),
      std::bind(&UsbCameraNode::capture_frame, this));
    RCLCPP_INFO(
      get_logger(), "Opened %s via OpenCV %s at %dx%d %.1f fps",
      device_.c_str(), CV_VERSION, width_, height_, fps_);
  }

private:
  void capture_frame()
  {
    cv::Mat frame;
    if (!capture_.read(frame) || frame.empty() || frame.type() != CV_8UC3) {
      RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), 2000, "Camera frame read failed");
      return;
    }
    const auto stamp = now();
    sensor_msgs::msg::Image image;
    image.header.stamp = stamp;
    image.header.frame_id = frame_id_;
    image.height = static_cast<std::uint32_t>(frame.rows);
    image.width = static_cast<std::uint32_t>(frame.cols);
    image.encoding = sensor_msgs::image_encodings::BGR8;
    image.step = static_cast<std::uint32_t>(frame.cols * frame.elemSize());
    image.data.assign(frame.datastart, frame.dataend);
    image_pub_->publish(std::move(image));

    if (camera_matrix_.size() == 9U) {
      sensor_msgs::msg::CameraInfo info;
      info.header.stamp = stamp;
      info.header.frame_id = frame_id_;
      info.height = static_cast<std::uint32_t>(frame.rows);
      info.width = static_cast<std::uint32_t>(frame.cols);
      std::copy(camera_matrix_.begin(), camera_matrix_.end(), info.k.begin());
      info.d = distortion_;
      info.distortion_model = "plumb_bob";
      info_pub_->publish(std::move(info));
    }
  }

  std::string device_;
  std::string frame_id_;
  std::string image_topic_;
  std::string info_topic_;
  int width_{640};
  int height_{480};
  double fps_{30.0};
  std::vector<double> camera_matrix_;
  std::vector<double> distortion_;
  cv::VideoCapture capture_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr image_pub_;
  rclcpp::Publisher<sensor_msgs::msg::CameraInfo>::SharedPtr info_pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace usb_camera_cpp

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  try {
    rclcpp::spin(std::make_shared<usb_camera_cpp::UsbCameraNode>());
  } catch (const std::exception & error) {
    RCLCPP_FATAL(rclcpp::get_logger("usb_camera"), "%s", error.what());
    rclcpp::shutdown();
    return 1;
  }
  rclcpp::shutdown();
  return 0;
}

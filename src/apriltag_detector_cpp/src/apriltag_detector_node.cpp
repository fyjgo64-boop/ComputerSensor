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
#include <array>
#include <cmath>
#include <functional>
#include <iomanip>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include <geometry_msgs/msg/point32.hpp>
#include <opencv2/calib3d.hpp>
#include <opencv2/core.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/objdetect/aruco_detector.hpp>
#include <opencv2/objdetect/aruco_dictionary.hpp>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/image_encodings.hpp>
#include <sensor_msgs/msg/camera_info.hpp>
#include <sensor_msgs/msg/image.hpp>

#include "computer_sensor_interfaces/msg/april_tag_detection.hpp"
#include "computer_sensor_interfaces/msg/april_tag_detection_array.hpp"
#include "apriltag_detector_cpp/target_selection.hpp"

namespace apriltag_detector_cpp
{

class AprilTagDetectorNode final : public rclcpp::Node
{
public:
  AprilTagDetectorNode()
  : Node("apriltag_detector"),
    dictionary_(cv::aruco::getPredefinedDictionary(cv::aruco::DICT_APRILTAG_36h11)),
    detector_(dictionary_, make_detector_parameters())
  {
    tag_size_ = declare_parameter<double>("tag_size", 0.12);
    target_ids_ = declare_parameter<std::vector<int64_t>>(
      "target_ids", std::vector<int64_t>{0, 1, 2});
    image_topic_ = declare_parameter<std::string>("image_topic", "/camera/image_raw");
    camera_info_topic_ =
      declare_parameter<std::string>("camera_info_topic", "/camera/camera_info");
    detections_topic_ = declare_parameter<std::string>("detections_topic", "detections");
    annotated_topic_ = declare_parameter<std::string>("annotated_topic", "image_annotated");
    publish_annotated_ = declare_parameter<bool>("publish_annotated", true);
    show_window_ = declare_parameter<bool>("show_window", false);
    max_detection_rate_ = declare_parameter<double>("max_detection_rate", 15.0);

    if (!(tag_size_ > 0.0) || !std::isfinite(tag_size_)) {
      throw std::invalid_argument("tag_size must be a finite value greater than zero");
    }
    if (target_ids_.empty()) {
      throw std::invalid_argument("target_ids must contain at least one AprilTag ID");
    }
    if (!(max_detection_rate_ > 0.0) || !std::isfinite(max_detection_rate_)) {
      throw std::invalid_argument("max_detection_rate must be finite and greater than zero");
    }
    min_detection_period_ = rclcpp::Duration::from_seconds(1.0 / max_detection_rate_);

    const auto qos = rclcpp::SensorDataQoS().keep_last(1);
    detection_pub_ = create_publisher<DetectionArray>(
      detections_topic_, rclcpp::QoS(rclcpp::KeepLast(1)).reliable());
    annotated_pub_ = create_publisher<sensor_msgs::msg::Image>(annotated_topic_, qos);
    camera_info_sub_ = create_subscription<sensor_msgs::msg::CameraInfo>(
      camera_info_topic_, qos,
      std::bind(&AprilTagDetectorNode::camera_info_callback, this, std::placeholders::_1));
    image_sub_ = create_subscription<sensor_msgs::msg::Image>(
      image_topic_, qos,
      std::bind(&AprilTagDetectorNode::image_callback, this, std::placeholders::_1));

    if (show_window_) {
      cv::namedWindow(window_name_, cv::WINDOW_AUTOSIZE);
    }

    RCLCPP_INFO(
      get_logger(),
      "OpenCV %s; dictionary=TAG36H11; tag_size=%.3f m; target_ids=0,1,2; max_rate=%.1f Hz",
      CV_VERSION, tag_size_, max_detection_rate_);
  }

  ~AprilTagDetectorNode() override
  {
    if (show_window_) {
      cv::destroyWindow(window_name_);
    }
  }

private:
  using Detection = computer_sensor_interfaces::msg::AprilTagDetection;
  using DetectionArray = computer_sensor_interfaces::msg::AprilTagDetectionArray;

  static cv::aruco::DetectorParameters make_detector_parameters()
  {
    cv::aruco::DetectorParameters params;
    params.cornerRefinementMethod = cv::aruco::CORNER_REFINE_SUBPIX;
    params.cornerRefinementMaxIterations = 12;
    return params;
  }

  void camera_info_callback(const sensor_msgs::msg::CameraInfo::SharedPtr msg)
  {
    if (msg->k[0] <= 0.0 || msg->k[4] <= 0.0) {
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 5000, "Ignoring invalid CameraInfo intrinsics");
      return;
    }
    camera_matrix_ = (cv::Mat_<double>(3, 3) <<
      msg->k[0], msg->k[1], msg->k[2],
      msg->k[3], msg->k[4], msg->k[5],
      msg->k[6], msg->k[7], msg->k[8]);
    distortion_ = cv::Mat(msg->d, true).reshape(1, 1);
    camera_frame_ = msg->header.frame_id;
    have_calibration_ = true;
  }

  static geometry_msgs::msg::Quaternion rotation_to_quaternion(const cv::Mat & rotation)
  {
    const double trace = rotation.at<double>(0, 0) + rotation.at<double>(1, 1) +
      rotation.at<double>(2, 2);
    const bool x_axis_is_dominant =
      rotation.at<double>(0, 0) > rotation.at<double>(1, 1) &&
      rotation.at<double>(0, 0) > rotation.at<double>(2, 2);
    geometry_msgs::msg::Quaternion q;
    if (trace > 0.0) {
      const double s = std::sqrt(trace + 1.0) * 2.0;
      q.w = 0.25 * s;
      q.x = (rotation.at<double>(2, 1) - rotation.at<double>(1, 2)) / s;
      q.y = (rotation.at<double>(0, 2) - rotation.at<double>(2, 0)) / s;
      q.z = (rotation.at<double>(1, 0) - rotation.at<double>(0, 1)) / s;
    } else if (x_axis_is_dominant) {
      const double s = std::sqrt(1.0 + rotation.at<double>(0, 0) -
        rotation.at<double>(1, 1) - rotation.at<double>(2, 2)) * 2.0;
      q.w = (rotation.at<double>(2, 1) - rotation.at<double>(1, 2)) / s;
      q.x = 0.25 * s;
      q.y = (rotation.at<double>(0, 1) + rotation.at<double>(1, 0)) / s;
      q.z = (rotation.at<double>(0, 2) + rotation.at<double>(2, 0)) / s;
    } else if (rotation.at<double>(1, 1) > rotation.at<double>(2, 2)) {
      const double s = std::sqrt(1.0 + rotation.at<double>(1, 1) -
        rotation.at<double>(0, 0) - rotation.at<double>(2, 2)) * 2.0;
      q.w = (rotation.at<double>(0, 2) - rotation.at<double>(2, 0)) / s;
      q.x = (rotation.at<double>(0, 1) + rotation.at<double>(1, 0)) / s;
      q.y = 0.25 * s;
      q.z = (rotation.at<double>(1, 2) + rotation.at<double>(2, 1)) / s;
    } else {
      const double s = std::sqrt(1.0 + rotation.at<double>(2, 2) -
        rotation.at<double>(0, 0) - rotation.at<double>(1, 1)) * 2.0;
      q.w = (rotation.at<double>(1, 0) - rotation.at<double>(0, 1)) / s;
      q.x = (rotation.at<double>(0, 2) + rotation.at<double>(2, 0)) / s;
      q.y = (rotation.at<double>(1, 2) + rotation.at<double>(2, 1)) / s;
      q.z = 0.25 * s;
    }
    return q;
  }

  std::vector<cv::Point3f> object_points() const
  {
    const float h = static_cast<float>(tag_size_ * 0.5);
    return {{-h, h, 0.0F}, {h, h, 0.0F}, {h, -h, 0.0F}, {-h, -h, 0.0F}};
  }

  bool is_target_id(int id) const
  {
    return std::find(target_ids_.begin(), target_ids_.end(), id) != target_ids_.end();
  }

  static cv::Point2f marker_center(const std::vector<cv::Point2f> & corners)
  {
    cv::Point2f center(0.0F, 0.0F);
    for (const auto & corner : corners) {
      center += corner;
    }
    return center * 0.25F;
  }

  void image_callback(const sensor_msgs::msg::Image::ConstSharedPtr msg)
  {
    const rclcpp::Time received_at = now();
    if (last_detection_time_.nanoseconds() != 0 &&
      (received_at - last_detection_time_) < min_detection_period_)
    {
      return;
    }
    last_detection_time_ = received_at;

    const std::size_t expected_bytes = static_cast<std::size_t>(msg->step) * msg->height;
    if (msg->height == 0 || msg->width == 0 || msg->step == 0 ||
      msg->data.size() < expected_bytes)
    {
      RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), 2000, "Malformed or empty image message");
      return;
    }
    cv::Mat input;
    if (msg->encoding == sensor_msgs::image_encodings::BGR8) {
      input = cv::Mat(
        static_cast<int>(msg->height), static_cast<int>(msg->width), CV_8UC3,
        const_cast<unsigned char *>(msg->data.data()), msg->step);
    } else if (msg->encoding == sensor_msgs::image_encodings::RGB8) {
      const cv::Mat rgb(
        static_cast<int>(msg->height), static_cast<int>(msg->width), CV_8UC3,
        const_cast<unsigned char *>(msg->data.data()), msg->step);
      cv::cvtColor(rgb, input, cv::COLOR_RGB2BGR);
    } else if (msg->encoding == sensor_msgs::image_encodings::MONO8) {
      const cv::Mat mono(
        static_cast<int>(msg->height), static_cast<int>(msg->width), CV_8UC1,
        const_cast<unsigned char *>(msg->data.data()), msg->step);
      cv::cvtColor(mono, input, cv::COLOR_GRAY2BGR);
    } else {
      RCLCPP_ERROR_THROTTLE(
        get_logger(), *get_clock(), 2000, "Unsupported image encoding: %s", msg->encoding.c_str());
      return;
    }

    std::vector<int> ids;
    std::vector<std::vector<cv::Point2f>> corners;
    std::vector<std::vector<cv::Point2f>> rejected;
    detector_.detectMarkers(input, corners, ids, rejected);

    DetectionArray output;
    output.header = msg->header;
    output.selected_id = DetectionArray::NO_SELECTION;
    output.selection_uses_pose = false;
    if (!camera_frame_.empty()) {
      output.header.frame_id = camera_frame_;
    }

    cv::Mat annotated;
    if (publish_annotated_ || show_window_) {
      annotated = input.clone();
      const cv::Point image_center(annotated.cols / 2, annotated.rows / 2);
      cv::drawMarker(
        annotated, image_center, cv::Scalar(255, 0, 255), cv::MARKER_CROSS, 28, 2,
        cv::LINE_AA);
      cv::putText(
        annotated, "IMAGE CENTER", image_center + cv::Point(12, -12),
        cv::FONT_HERSHEY_SIMPLEX, 0.55, cv::Scalar(255, 0, 255), 2, cv::LINE_AA);
    }

    if (!have_calibration_ && !ids.empty()) {
      RCLCPP_WARN_THROTTLE(
        get_logger(), *get_clock(), 5000,
        "Tags detected, but pose is unavailable until CameraInfo is received");
    }

    struct Candidate
    {
      Detection detection;
      TargetRank rank;
      cv::Point2f center;
    };
    std::vector<Candidate> candidates;
    candidates.reserve(ids.size());

    const auto model_points = object_points();
    for (std::size_t i = 0; i < ids.size(); ++i) {
      if (!is_target_id(ids[i])) {
        if (publish_annotated_ || show_window_) {
          cv::aruco::drawDetectedMarkers(
            annotated,
            std::vector<std::vector<cv::Point2f>>{corners[i]},
            std::vector<int>{ids[i]}, cv::Scalar(128, 128, 128));
          cv::putText(
            annotated, "IGNORED", corners[i][0] + cv::Point2f(0.0F, -8.0F),
            cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(128, 128, 128), 1, cv::LINE_AA);
        }
        continue;
      }

      Detection detection;
      detection.id = ids[i];
      detection.reprojection_error = std::numeric_limits<double>::quiet_NaN();
      detection.pose.orientation.w = 1.0;
      for (std::size_t j = 0; j < 4; ++j) {
        detection.corners[j].x = corners[i][j].x;
        detection.corners[j].y = corners[i][j].y;
        detection.corners[j].z = 0.0F;
      }

      const cv::Point2f center = marker_center(corners[i]);
      const cv::Point2f image_center(
        static_cast<float>(input.cols) * 0.5F,
        static_cast<float>(input.rows) * 0.5F);
      const cv::Point2f offset = center - image_center;
      detection.center.x = center.x;
      detection.center.y = center.y;
      detection.image_center.x = image_center.x;
      detection.image_center.y = image_center.y;
      detection.center_offset.x = offset.x;
      detection.center_offset.y = offset.y;
      TargetRank rank;
      rank.id = ids[i];
      rank.image_area_px2 = std::abs(cv::contourArea(corners[i]));

      if (publish_annotated_ || show_window_) {
        std::ostringstream label;
        label << "TAG " << ids[i] << " center=(" << std::fixed << std::setprecision(1) <<
          center.x << "," << center.y << ") d=(" << offset.x << "," << offset.y << ") px";
        cv::aruco::drawDetectedMarkers(
          annotated,
          std::vector<std::vector<cv::Point2f>>{corners[i]},
          std::vector<int>{ids[i]}, cv::Scalar(0, 255, 0));
        cv::line(annotated, image_center, center, cv::Scalar(0, 255, 255), 2, cv::LINE_AA);
        cv::circle(annotated, center, 6, cv::Scalar(0, 0, 255), cv::FILLED, cv::LINE_AA);
        cv::putText(
          annotated, label.str(), center + cv::Point2f(10.0F, -10.0F),
          cv::FONT_HERSHEY_SIMPLEX, 0.5, cv::Scalar(0, 255, 255), 2, cv::LINE_AA);
      }

      if (have_calibration_) {
        cv::Mat rvec;
        cv::Mat tvec;
        const bool solved = cv::solvePnP(
          model_points, corners[i], camera_matrix_, distortion_, rvec, tvec, false,
          cv::SOLVEPNP_IPPE_SQUARE);
        if (solved) {
          cv::Mat rotation;
          cv::Rodrigues(rvec, rotation);
          detection.pose.position.x = tvec.at<double>(0);
          detection.pose.position.y = tvec.at<double>(1);
          detection.pose.position.z = tvec.at<double>(2);
          rank.distance_m = cv::norm(tvec);
          rank.pose_valid = std::isfinite(rank.distance_m) && rank.distance_m > 0.0;
          detection.pose.orientation = rotation_to_quaternion(rotation);

          std::vector<cv::Point2f> projected;
          cv::projectPoints(model_points, rvec, tvec, camera_matrix_, distortion_, projected);
          double squared_error = 0.0;
          for (std::size_t j = 0; j < projected.size(); ++j) {
            const cv::Point2f delta = projected[j] - corners[i][j];
            squared_error += delta.dot(delta);
          }
          detection.reprojection_error = std::sqrt(squared_error / projected.size());
          if (publish_annotated_ || show_window_) {
            cv::drawFrameAxes(
              annotated, camera_matrix_, distortion_, rvec, tvec,
              static_cast<float>(tag_size_ * 0.5));
          }
        }
      }
      candidates.push_back(Candidate{std::move(detection), rank, center});
    }

    std::stable_sort(
      candidates.begin(), candidates.end(),
      [](const Candidate & left, const Candidate & right) {
        return target_is_nearer(left.rank, right.rank);
      });
    if (!candidates.empty()) {
      output.selected_id = candidates.front().detection.id;
      output.selection_uses_pose = candidates.front().rank.pose_valid;
      if (publish_annotated_ || show_window_) {
        const auto & selected = candidates.front();
        cv::circle(annotated, selected.center, 11, cv::Scalar(255, 0, 255), 3, cv::LINE_AA);
        cv::putText(
          annotated, "PUSH FIRST",
          selected.center + cv::Point2f(10.0F, 22.0F),
          cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(255, 0, 255), 2, cv::LINE_AA);
      }
    }
    output.detections.reserve(candidates.size());
    for (auto & candidate : candidates) {
      output.detections.push_back(std::move(candidate.detection));
    }

    detection_pub_->publish(output);
    if (show_window_) {
      cv::imshow(window_name_, annotated);
      if ((cv::waitKey(1) & 0xff) == 'q') {
        RCLCPP_INFO(get_logger(), "q pressed; shutting down AprilTag viewer");
        rclcpp::shutdown();
      }
    }
    if (publish_annotated_ && annotated_pub_->get_subscription_count() > 0U) {
      sensor_msgs::msg::Image annotated_msg;
      annotated_msg.header = msg->header;
      annotated_msg.height = static_cast<uint32_t>(annotated.rows);
      annotated_msg.width = static_cast<uint32_t>(annotated.cols);
      annotated_msg.encoding = sensor_msgs::image_encodings::BGR8;
      annotated_msg.is_bigendian = false;
      annotated_msg.step = static_cast<uint32_t>(annotated.cols * annotated.elemSize());
      const std::size_t bytes = static_cast<std::size_t>(annotated_msg.step) * annotated_msg.height;
      if (annotated.isContinuous()) {
        annotated_msg.data.assign(annotated.data, annotated.data + bytes);
      } else {
        annotated_msg.data.resize(bytes);
        for (int row = 0; row < annotated.rows; ++row) {
          std::copy_n(
            annotated.ptr<unsigned char>(row), annotated_msg.step,
            annotated_msg.data.begin() + static_cast<std::size_t>(row) * annotated_msg.step);
        }
      }
      annotated_pub_->publish(std::move(annotated_msg));
    }
  }

  double tag_size_{0.12};
  double max_detection_rate_{15.0};
  std::vector<int64_t> target_ids_;
  bool publish_annotated_{true};
  bool show_window_{false};
  bool have_calibration_{false};
  rclcpp::Time last_detection_time_{0, 0, RCL_ROS_TIME};
  rclcpp::Duration min_detection_period_{0, 0};
  std::string image_topic_;
  std::string camera_info_topic_;
  std::string detections_topic_;
  std::string annotated_topic_;
  std::string camera_frame_;
  const std::string window_name_{"TAG36H11 IDs 0/1/2 - 120 mm (q to quit)"};
  cv::Mat camera_matrix_;
  cv::Mat distortion_;
  cv::aruco::Dictionary dictionary_;
  cv::aruco::ArucoDetector detector_;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr image_sub_;
  rclcpp::Subscription<sensor_msgs::msg::CameraInfo>::SharedPtr camera_info_sub_;
  rclcpp::Publisher<DetectionArray>::SharedPtr detection_pub_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr annotated_pub_;
};

}  // namespace apriltag_detector_cpp

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<apriltag_detector_cpp::AprilTagDetectorNode>());
  rclcpp::shutdown();
  return 0;
}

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

#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/u_int8_multi_array.hpp>

namespace linux_serial_bridge_cpp
{

class FileDescriptor final
{
public:
  explicit FileDescriptor(int fd = -1)
  : fd_(fd) {}
  ~FileDescriptor() {reset();}
  FileDescriptor(const FileDescriptor &) = delete;
  FileDescriptor & operator=(const FileDescriptor &) = delete;
  FileDescriptor(FileDescriptor && other) noexcept
  : fd_(other.fd_) {other.fd_ = -1;}
  FileDescriptor & operator=(FileDescriptor && other) noexcept
  {
    if (this != &other) {
      reset();
      fd_ = other.fd_;
      other.fd_ = -1;
    }
    return *this;
  }
  int get() const {return fd_;}
  void reset(int fd = -1)
  {
    if (fd_ >= 0) {
      ::close(fd_);
    }
    fd_ = fd;
  }

private:
  int fd_;
};

speed_t baud_to_termios(int baud)
{
  switch (baud) {
    case 1200: return B1200;
    case 2400: return B2400;
    case 4800: return B4800;
    case 9600: return B9600;
    case 19200: return B19200;
    case 38400: return B38400;
    case 57600: return B57600;
    case 115200: return B115200;
    case 230400: return B230400;
    case 460800: return B460800;
    case 500000: return B500000;
    case 576000: return B576000;
    case 921600: return B921600;
    case 1000000: return B1000000;
    default: throw std::invalid_argument("Unsupported standard baud rate: " + std::to_string(baud));
  }
}

class LinuxSerialBridgeNode final : public rclcpp::Node
{
public:
  LinuxSerialBridgeNode()
  : Node("linux_serial_bridge")
  {
    device_ = declare_parameter<std::string>("device", "/dev/ttyAMA0");
    baud_rate_ = declare_parameter<int>("baud_rate", 115200);
    data_bits_ = declare_parameter<int>("data_bits", 8);
    parity_ = declare_parameter<std::string>("parity", "none");
    stop_bits_ = declare_parameter<int>("stop_bits", 1);
    hardware_flow_control_ = declare_parameter<bool>("hardware_flow_control", false);
    read_chunk_size_ = declare_parameter<int>("read_chunk_size", 4096);
    read_topic_ = declare_parameter<std::string>("read_topic", "serial/rx");
    write_topic_ = declare_parameter<std::string>("write_topic", "serial/tx");
    poll_period_ms_ = declare_parameter<int>("poll_period_ms", 2);

    if (read_chunk_size_ < 1 || read_chunk_size_ > 1048576 || poll_period_ms_ < 1) {
      throw std::invalid_argument(
              "read_chunk_size and poll_period_ms must be positive and bounded");
    }
    open_and_configure();

    rx_pub_ = create_publisher<std_msgs::msg::UInt8MultiArray>(
      read_topic_, rclcpp::SensorDataQoS());
    tx_sub_ = create_subscription<std_msgs::msg::UInt8MultiArray>(
      write_topic_, rclcpp::QoS(rclcpp::KeepLast(1)).reliable(),
      [this](const std_msgs::msg::UInt8MultiArray::ConstSharedPtr msg) {write_bytes(msg->data);});
    poll_timer_ = create_wall_timer(
      std::chrono::milliseconds(poll_period_ms_), [this]() {read_available();});

    RCLCPP_INFO(
      get_logger(), "Opened %s at %d baud (%d%s%d), rx=%s tx=%s", device_.c_str(),
      baud_rate_, data_bits_, parity_.c_str(), stop_bits_, read_topic_.c_str(),
      write_topic_.c_str());
  }

private:
  void open_and_configure()
  {
    const int fd = ::open(device_.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
      throw std::runtime_error("open(" + device_ + "): " + std::strerror(errno));
    }
    serial_.reset(fd);

    termios tty{};
    if (tcgetattr(serial_.get(), &tty) != 0) {
      throw std::runtime_error("tcgetattr: " + std::string(std::strerror(errno)));
    }
    cfmakeraw(&tty);
    const speed_t speed = baud_to_termios(baud_rate_);
    if (cfsetispeed(&tty, speed) != 0 || cfsetospeed(&tty, speed) != 0) {
      throw std::runtime_error("cfset speed: " + std::string(std::strerror(errno)));
    }

    tty.c_cflag &= ~CSIZE;
    switch (data_bits_) {
      case 5: tty.c_cflag |= CS5; break;
      case 6: tty.c_cflag |= CS6; break;
      case 7: tty.c_cflag |= CS7; break;
      case 8: tty.c_cflag |= CS8; break;
      default: throw std::invalid_argument("data_bits must be 5, 6, 7, or 8");
    }
    tty.c_cflag |= CLOCAL | CREAD;
    tty.c_cflag &= ~(PARENB | PARODD);
    if (parity_ == "even") {
      tty.c_cflag |= PARENB;
    } else if (parity_ == "odd") {
      tty.c_cflag |= PARENB | PARODD;
    } else if (parity_ != "none") {
      throw std::invalid_argument("parity must be none, even, or odd");
    }
    if (stop_bits_ == 2) {
      tty.c_cflag |= CSTOPB;
    } else if (stop_bits_ == 1) {
      tty.c_cflag &= ~CSTOPB;
    } else {
      throw std::invalid_argument("stop_bits must be 1 or 2");
    }
    if (hardware_flow_control_) {
      tty.c_cflag |= CRTSCTS;
    } else {
      tty.c_cflag &= ~CRTSCTS;
    }
    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 0;

    if (tcsetattr(serial_.get(), TCSANOW, &tty) != 0) {
      throw std::runtime_error("tcsetattr: " + std::string(std::strerror(errno)));
    }
    if (tcflush(serial_.get(), TCIOFLUSH) != 0) {
      throw std::runtime_error("tcflush: " + std::string(std::strerror(errno)));
    }
  }

  void read_available()
  {
    pollfd event{serial_.get(), POLLIN, 0};
    const int ready = ::poll(&event, 1, 0);
    if (ready < 0) {
      if (errno != EINTR) {
        RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), 2000, "poll: %s", std::strerror(errno));
      }
      return;
    }
    if (ready == 0 || (event.revents & POLLIN) == 0) {
      return;
    }

    std_msgs::msg::UInt8MultiArray message;
    message.data.resize(static_cast<std::size_t>(read_chunk_size_));
    const ssize_t bytes = ::read(serial_.get(), message.data.data(), message.data.size());
    if (bytes > 0) {
      message.data.resize(static_cast<std::size_t>(bytes));
      rx_pub_->publish(std::move(message));
    } else if (bytes < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
      RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), 2000, "read: %s", std::strerror(errno));
    }
  }

  void write_bytes(const std::vector<uint8_t> & bytes)
  {
    std::size_t offset = 0;
    while (offset < bytes.size()) {
      pollfd event{serial_.get(), POLLOUT, 0};
      const int ready = ::poll(&event, 1, 100);
      if (ready <= 0) {
        RCLCPP_ERROR(get_logger(), "Serial write timeout or poll failure");
        return;
      }
      if ((event.revents & (POLLERR | POLLHUP | POLLNVAL)) != 0) {
        RCLCPP_ERROR(get_logger(), "Serial device reported poll error: 0x%x", event.revents);
        return;
      }
      const ssize_t count = ::write(serial_.get(), bytes.data() + offset, bytes.size() - offset);
      if (count > 0) {
        offset += static_cast<std::size_t>(count);
      } else if (count == 0) {
        RCLCPP_ERROR(get_logger(), "Serial write made no progress");
        return;
      } else if (count < 0 && errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
        RCLCPP_ERROR(get_logger(), "write: %s", std::strerror(errno));
        return;
      }
    }
  }

  FileDescriptor serial_;
  std::string device_{"/dev/ttyAMA0"};
  int baud_rate_{115200};
  int data_bits_{8};
  std::string parity_;
  int stop_bits_{1};
  bool hardware_flow_control_{false};
  int read_chunk_size_{4096};
  std::string read_topic_;
  std::string write_topic_;
  int poll_period_ms_{2};
  rclcpp::Publisher<std_msgs::msg::UInt8MultiArray>::SharedPtr rx_pub_;
  rclcpp::Subscription<std_msgs::msg::UInt8MultiArray>::SharedPtr tx_sub_;
  rclcpp::TimerBase::SharedPtr poll_timer_;
};

}  // namespace linux_serial_bridge_cpp

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  try {
    rclcpp::spin(std::make_shared<linux_serial_bridge_cpp::LinuxSerialBridgeNode>());
  } catch (const std::exception & error) {
    RCLCPP_FATAL(rclcpp::get_logger("linux_serial_bridge"), "%s", error.what());
    rclcpp::shutdown();
    return 1;
  }
  rclcpp::shutdown();
  return 0;
}

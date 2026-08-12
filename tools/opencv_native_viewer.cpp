// Copyright 2026 ComputerSensor contributors
// SPDX-License-Identifier: Apache-2.0

#include <iostream>
#include <string>

#include <opencv2/core.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/videoio.hpp>

int main(int argc, char ** argv)
{
  const std::string device = argc > 1 ? argv[1] : "/dev/video0";
  cv::VideoCapture capture(device, cv::CAP_V4L2);
  if (!capture.isOpened()) {
    std::cerr << "Cannot open " << device << '\n';
    return 1;
  }
  capture.set(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'));
  capture.set(cv::CAP_PROP_FRAME_WIDTH, 640);
  capture.set(cv::CAP_PROP_FRAME_HEIGHT, 480);
  capture.set(cv::CAP_PROP_FPS, 30);
  const std::string title = "OpenCV 4.10 native - /dev/video0 (q to quit)";
  cv::namedWindow(title, cv::WINDOW_AUTOSIZE);
  while (true) {
    cv::Mat frame;
    if (!capture.read(frame) || frame.empty()) {
      std::cerr << "Camera frame read failed\n";
      break;
    }
    cv::imshow(title, frame);
    if ((cv::waitKey(1) & 0xff) == 'q') {
      break;
    }
  }
  capture.release();
  cv::destroyAllWindows();
  return 0;
}

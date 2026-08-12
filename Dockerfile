FROM ros:kilted-ros-base-noble

ARG OPENCV_VERSION=4.10.0
ARG DEBIAN_FRONTEND=noninteractive

RUN sed -i 's@http://ports.ubuntu.com/ubuntu-ports/@https://mirrors.ustc.edu.cn/ubuntu-ports/@g' \
      /etc/apt/sources.list.d/ubuntu.sources \
 && sed -i 's@http://packages.ros.org/ros2/ubuntu@http://mirrors.ustc.edu.cn/ros2/ubuntu@g' \
      /etc/apt/sources.list.d/ros2.sources \
 && sed -i 's/^Types: deb deb-src$/Types: deb/' /etc/apt/sources.list.d/ros2.sources \
 && apt-get update && apt-get install -y --no-install-recommends \
    build-essential ca-certificates cmake git ninja-build pkg-config \
    python3-colcon-common-extensions python3-rosdep python3-vcstool \
    ros-kilted-ament-lint-auto ros-kilted-ament-lint-common \
    ros-kilted-diagnostic-updater ros-kilted-geometry-msgs \
    ros-kilted-pcl-conversions ros-kilted-sensor-msgs ros-kilted-std-msgs \
    ros-kilted-rviz2 \
    libboost-thread-dev libpcap-dev libpcl-dev \
    libgtk-3-dev libjpeg-dev libpng-dev libtiff-dev libv4l-dev \
 && rm -rf /var/lib/apt/lists/*

RUN git clone --branch "${OPENCV_VERSION}" --depth 1 \
      https://github.com/opencv/opencv.git /tmp/opencv \
 && cmake -S /tmp/opencv -B /tmp/opencv-build -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_INSTALL_PREFIX=/opt/opencv-4.10 \
      -DBUILD_LIST=core,imgproc,calib3d,highgui,objdetect,videoio \
      -DBUILD_TESTS=OFF -DBUILD_PERF_TESTS=OFF -DBUILD_EXAMPLES=OFF \
      -DBUILD_opencv_apps=OFF -DBUILD_JAVA=OFF -DBUILD_opencv_python3=OFF \
      -DWITH_IPP=OFF -DWITH_OPENCL=OFF \
 && cmake --build /tmp/opencv-build --parallel 4 \
 && cmake --install /tmp/opencv-build \
 && rm -rf /tmp/opencv /tmp/opencv-build

ENV OpenCV_DIR=/opt/opencv-4.10/lib/cmake/opencv4
ENV LD_LIBRARY_PATH=/opt/opencv-4.10/lib:${LD_LIBRARY_PATH}
ENV CMAKE_PREFIX_PATH=/opt/opencv-4.10:${CMAKE_PREFIX_PATH}

WORKDIR /workspaces/ComputerSensor
CMD ["bash"]

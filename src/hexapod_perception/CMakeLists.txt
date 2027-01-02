cmake_minimum_required(VERSION 3.16)
project(hexapod_perception)

if(NOT CMAKE_CXX_STANDARD)
  set(CMAKE_CXX_STANDARD 20)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
endif()
# Strict ISO C++20: no GNU extensions, so the code stays portable across
# compilers (-std=c++20 rather than -std=gnu++20).
set(CMAKE_CXX_EXTENSIONS OFF)

# --- Static analysis --------------------------------------------------------
# clang-tidy runs as part of the compilation, never as a git hook: a check that
# needs the full include path belongs where the include path exists. Disable it
# with -DHEXAPOD_ENABLE_CLANG_TIDY=OFF for a quick build.
option(HEXAPOD_ENABLE_CLANG_TIDY "Run clang-tidy while compiling" ON)
if(HEXAPOD_ENABLE_CLANG_TIDY)
  find_program(CLANG_TIDY_EXE NAMES clang-tidy)
  if(CLANG_TIDY_EXE)
    set(CMAKE_CXX_CLANG_TIDY "${CLANG_TIDY_EXE}")
  else()
    message(STATUS "clang-tidy not found: static analysis is disabled")
  endif()
endif()

# One compile_commands.json per package; scripts/merge-compile-commands.sh joins
# them into a single file at the root of the workspace for clangd.
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(hexapod_msgs REQUIRED)
find_package(rclcpp REQUIRED)
find_package(realsense2_camera_msgs REQUIRED)
find_package(sensor_msgs REQUIRED)

# Reading the command line, drawing depth as colour, making a depth picture
# smaller, laying it over the colour picture, finding what is near in it, laying a picture out for ffmpeg and
# feeding a program through a pipe have no ROS in them, so the tests
# check them without a camera and without a graph.
add_library(
  stream_core STATIC
  src/camera_watchdog.cc src/child_process.cc
  src/depth_alignment.cc src/depth_heatmap.cc src/depth_preview.cc
  src/ffmpeg_command.cc src/frame.cc src/obstacles.cc src/rate_check.cc
  src/stream_options.cc)
target_include_directories(stream_core PUBLIC include)

add_executable(hexapod_stream_node src/stream_main.cc src/stream_node.cc)
target_link_libraries(hexapod_stream_node PRIVATE stream_core rclcpp::rclcpp
                                                  ${sensor_msgs_TARGETS})

add_executable(
  hexapod_depth_preview_node src/calibration_reader.cc src/preview_main.cc
                             src/preview_node.cc)
# Only this node sends the obstacles, a message of hexapod_msgs, and reads where
# the lenses sit, one of realsense2_camera_msgs. stream_core stays free of ROS.
target_link_libraries(
  hexapod_depth_preview_node PRIVATE stream_core rclcpp::rclcpp
                                     ${hexapod_msgs_TARGETS}
                                     ${realsense2_camera_msgs_TARGETS}
                                     ${sensor_msgs_TARGETS})

add_executable(hexapod_camera_watchdog_node src/watchdog_main.cc
                                            src/watchdog_node.cc)
target_link_libraries(
  hexapod_camera_watchdog_node PRIVATE stream_core rclcpp::rclcpp
                                       ${sensor_msgs_TARGETS})

install(TARGETS hexapod_stream_node hexapod_depth_preview_node
                hexapod_camera_watchdog_node
        DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY launch config DESTINATION share/${PROJECT_NAME}/)

install(PROGRAMS scripts/check_camera_permissions.sh
                 scripts/test_docker_camera.sh
        DESTINATION share/${PROJECT_NAME}/scripts)

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(
    test_stream test/test_camera_watchdog.cpp test/test_child_process.cpp
    test/test_depth_alignment.cpp test/test_depth_preview.cpp
    test/test_frame.cpp test/test_obstacles.cpp test/test_rate_check.cpp
    test/test_stream_options.cpp)
  if(TARGET test_stream)
    target_link_libraries(test_stream stream_core)
  endif()

  # Which parameters the camera is started with, asked of the launch file. No
  # camera and no node.
  find_package(ament_cmake_pytest REQUIRED)
  ament_add_pytest_test(test_depth_preset test/test_depth_preset.py
                        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

  # The splat made from a recording of the camera. The tools are outside src,
  # where the image has nothing: only the test may look for them, when it runs.
  # With the viewer or hexapod_voxel at hand it asks them too, which takes time.
  ament_add_pytest_test(
    test_splat_from_camera test/test_splat_from_camera.py TIMEOUT 600
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
  # The point cloud of the same recording, and the fixture of the gateway.
  ament_add_pytest_test(
    test_points_from_camera test/test_points_from_camera.py TIMEOUT 300
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

  # What the node reads and publishes and when, on a graph nobody else is on.
  ament_add_gtest(
    test_preview_node test/test_preview_node.cpp src/calibration_reader.cc
    src/preview_node.cc ENV ROS_AUTOMATIC_DISCOVERY_RANGE=OFF
    ROS_DOMAIN_ID=98)
  if(TARGET test_preview_node)
    target_link_libraries(
      test_preview_node stream_core rclcpp::rclcpp ${hexapod_msgs_TARGETS}
      ${realsense2_camera_msgs_TARGETS} ${sensor_msgs_TARGETS})
  endif()

  # Which streams that stop end the watchdog, and which do not.
  ament_add_gtest(
    test_watchdog_node test/test_watchdog_node.cpp src/watchdog_node.cc ENV
    ROS_AUTOMATIC_DISCOVERY_RANGE=OFF ROS_DOMAIN_ID=98)
  if(TARGET test_watchdog_node)
    target_link_libraries(test_watchdog_node stream_core rclcpp::rclcpp
                          ${sensor_msgs_TARGETS})
  endif()
endif()

ament_package()

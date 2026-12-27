cmake_minimum_required(VERSION 3.16)
project(hexapod_dashboard)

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
find_package(foxglove_msgs REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(hexapod_msgs REQUIRED)
find_package(nav_msgs REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(tf2_ros REQUIRED)
find_package(visualization_msgs REQUIRED)

# The names of the joints, the drawing of the overlay, the rates, the track and
# the feet have no ROS in them, so the tests check them in numbers.
add_library(
  dashboard_core STATIC
  src/footholds.cc
  src/hud.cc
  src/model_pose.cc
  src/rate_meter.cc
  src/track.cc)
target_include_directories(dashboard_core PUBLIC include)

add_executable(${PROJECT_NAME}_node src/main.cc src/dashboard_node.cc)
target_link_libraries(
  ${PROJECT_NAME}_node
  PRIVATE dashboard_core
          rclcpp::rclcpp
          tf2_ros::tf2_ros
          ${foxglove_msgs_TARGETS}
          ${geometry_msgs_TARGETS}
          ${hexapod_msgs_TARGETS}
          ${nav_msgs_TARGETS}
          ${sensor_msgs_TARGETS}
          ${std_msgs_TARGETS}
          ${visualization_msgs_TARGETS})

install(TARGETS ${PROJECT_NAME}_node DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY config launch DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(
    test_dashboard
    test/test_footholds.cpp
    test/test_hud.cpp
    test/test_model_pose.cpp
    test/test_rate_meter.cpp
    test/test_track.cpp)
  if(TARGET test_dashboard)
    target_link_libraries(test_dashboard dashboard_core)
  endif()
endif()

ament_package()

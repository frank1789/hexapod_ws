cmake_minimum_required(VERSION 3.16)
project(hexapod_gait)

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
find_package(hexapod_model REQUIRED)
find_package(hexapod_msgs REQUIRED)
find_package(rclcpp REQUIRED)
find_package(std_msgs REQUIRED)

# The walk is plain geometry with no ROS in it, so the tests walk it in numbers.
add_library(
  gait_core STATIC src/body_moves.cc src/body_walk.cc src/gait_engine.cc src/gait_table.cc
                   src/joypad_drive.cc src/planar.cc src/tilt_mode.cc)
target_include_directories(
  gait_core PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
                   $<INSTALL_INTERFACE:include/${PROJECT_NAME}>)

# Apart from gait_core, which hexapod_gateway links for the names and the bounds:
# this needs the kinematics.
add_library(walk_reach STATIC src/walk_reach.cc)
target_link_libraries(walk_reach PUBLIC gait_core hexapod_model::walk_pose)

add_library(gait_node STATIC src/gait_node.cc)
target_link_libraries(
  gait_node
  PUBLIC gait_core rclcpp::rclcpp ${hexapod_msgs_TARGETS} ${std_msgs_TARGETS}
  PRIVATE walk_reach hexapod_model::hexapod_model_config)

add_executable(${PROJECT_NAME}_node src/main.cc)
target_link_libraries(${PROJECT_NAME}_node PRIVATE gait_node)

install(TARGETS ${PROJECT_NAME}_node DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY config launch DESTINATION share/${PROJECT_NAME})

# The names of the gaits and the bounds of the pace and the step, for whoever checks a request
# before it gets here: hexapod_gateway. A copy of them could drift.
install(
  FILES include/hexapod_gait/body_moves.h
        include/hexapod_gait/gait_engine.h
        include/hexapod_gait/gait_table.h
        include/hexapod_gait/joypad_drive.h
        include/hexapod_gait/planar.h
        include/hexapod_gait/step_limits.h
  DESTINATION include/${PROJECT_NAME}/hexapod_gait)
install(
  TARGETS gait_core
  EXPORT export_${PROJECT_NAME}
  ARCHIVE DESTINATION lib)
ament_export_targets(export_${PROJECT_NAME} HAS_LIBRARY_TARGET)

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_gait test/test_body_moves.cpp test/test_gait_engine.cpp
                  test/test_joypad_drive.cpp test/test_tilt_mode.cpp)
  if(TARGET test_gait)
    target_link_libraries(test_gait gait_core)
  endif()

  # From the walk and the body through the angles of the servos and back to the
  # feet, by the URDF and not by legs.lua.
  find_package(hexapod_description REQUIRED)
  find_package(urdf REQUIRED)
  # A loaded machine needs more than the minute a test gets otherwise.
  ament_add_gtest(test_walk_loop test/test_walk_loop.cpp
                  test/test_walk_reach.cpp TIMEOUT 240)
  if(TARGET test_walk_loop)
    target_link_libraries(
      test_walk_loop walk_reach hexapod_model::hexapod_model_config
      rclcpp::rclcpp urdf::urdf)
    target_compile_definitions(
      test_walk_loop
      PRIVATE CONFIGURATION="${CMAKE_CURRENT_SOURCE_DIR}/config/gait.yaml")
  endif()

  # The Maya panel has its own copy of the numbers of the body.
  find_package(ament_cmake_pytest REQUIRED)
  ament_add_pytest_test(test_panel_agrees test/test_panel_agrees.py
                        WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

  # The node with the configuration that is shipped, on a graph nobody else is
  # on. It takes most of a minute, since it waits as the node does.
  ament_add_gtest(test_gait_node test/test_gait_node.cpp TIMEOUT 240 ENV
                  ROS_AUTOMATIC_DISCOVERY_RANGE=OFF ROS_DOMAIN_ID=98)
  if(TARGET test_gait_node)
    target_link_libraries(test_gait_node gait_node)
    target_compile_definitions(
      test_gait_node
      PRIVATE CONFIGURATION="${CMAKE_CURRENT_SOURCE_DIR}/config/gait.yaml")
  endif()
endif()

ament_package()

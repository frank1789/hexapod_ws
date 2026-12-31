cmake_minimum_required(VERSION 3.16)
project(hexapod_logger)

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
find_package(builtin_interfaces REQUIRED)
find_package(hexapod_msgs REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(rcl_interfaces REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(std_msgs REQUIRED)

# The lines, the files, the events and the counting have no ROS in them, so the
# tests give them messages and clocks of their own.
add_library(
  logger_core STATIC
  src/arrivals.cc
  src/jump_meter.cc
  src/line.cc
  src/line_budget.cc
  src/log_files.cc
  src/offer.cc
  src/recent_lines.cc
  src/robot_events.cc
  src/sampler.cc
  src/topic_rules.cc
  src/topic_watch.cc
  src/trouble.cc)
target_include_directories(logger_core PUBLIC include)
target_link_libraries(logger_core PUBLIC nlohmann_json::nlohmann_json)

add_library(logger_node STATIC src/logger_node.cc)
target_link_libraries(
  logger_node
  PUBLIC logger_core
         rclcpp::rclcpp
         ${builtin_interfaces_TARGETS}
         ${hexapod_msgs_TARGETS}
         ${rcl_interfaces_TARGETS}
         ${sensor_msgs_TARGETS}
         ${std_msgs_TARGETS})

add_executable(${PROJECT_NAME}_node src/main.cc)
target_link_libraries(${PROJECT_NAME}_node PRIVATE logger_node)

install(TARGETS ${PROJECT_NAME}_node DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY config launch DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(
    test_logger
    test/test_arrivals.cpp
    test/test_jump_meter.cpp
    test/test_line.cpp
    test/test_line_budget.cpp
    test/test_log_files.cpp
    test/test_offer.cpp
    test/test_recent_lines.cpp
    test/test_robot_events.cpp
    test/test_sampler.cpp
    test/test_topic_rules.cpp
    test/test_topic_watch.cpp
    test/test_trouble.cpp)
  if(TARGET test_logger)
    target_link_libraries(test_logger logger_core)
    # The sample is read by test_robot_log.py as well, and the words of
    # the bridge are looked for in its source.
    target_compile_definitions(
      test_logger
      PRIVATE
        FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/test/fixtures"
        CONFIGURATION="${CMAKE_CURRENT_SOURCE_DIR}/config/logger.yaml"
        BRIDGE_SOURCES="${CMAKE_CURRENT_SOURCE_DIR}/../hexapod_bridge/src"
        WORKSPACE_SOURCES="${CMAKE_CURRENT_SOURCE_DIR}/..")
  endif()

  # Asks the ROS graph what the node offers and reads, on a graph nobody else is
  # on. It waits for silences and periods, a minute altogether, and that is the
  # limit when none is given.
  ament_add_gtest(test_logger_node test/test_logger_node.cpp TIMEOUT 240 ENV
                  ROS_AUTOMATIC_DISCOVERY_RANGE=OFF ROS_DOMAIN_ID=95)
  if(TARGET test_logger_node)
    target_link_libraries(test_logger_node logger_node)
  endif()

  # The script that reads the files. It is outside src, where the image has
  # nothing: only the test may look for it, when it runs.
  find_package(ament_cmake_pytest REQUIRED)
  ament_add_pytest_test(
    test_robot_log test/test_robot_log.py WORKING_DIRECTORY
    ${CMAKE_CURRENT_SOURCE_DIR})
endif()

ament_package()

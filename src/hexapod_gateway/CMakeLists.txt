cmake_minimum_required(VERSION 3.16)
project(hexapod_gateway C CXX)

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
  add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-Wall>
                      $<$<COMPILE_LANGUAGE:CXX>:-Wextra>
                      $<$<COMPILE_LANGUAGE:CXX>:-Wpedantic>)
endif()

find_package(ament_cmake REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(hexapod_gait REQUIRED)
find_package(hexapod_msgs REQUIRED)
find_package(nav_msgs REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(rcl_interfaces REQUIRED)
find_package(rclcpp REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(std_msgs REQUIRED)
find_package(std_srvs REQUIRED)
find_package(Threads REQUIRED)

# --- uWebSockets ------------------------------------------------------------
# HTTP and WebSocket on one port, from vcpkg.json. It was chosen for its size:
# headers and one small C library, which matters because a Raspberry Pi builds
# this too. Neither is packaged by Debian, so a build without vcpkg fetches the
# versions the baseline of vcpkg pins.
find_package(unofficial-uwebsockets CONFIG QUIET)
if(unofficial-uwebsockets_FOUND)
  set(HEXAPOD_UWS_TARGET unofficial::uwebsockets::uwebsockets)
  message(STATUS "uWebSockets found through its CMake config")
else()
  include(FetchContent)
  # Neither has a CMakeLists.txt: SOURCE_SUBDIR names a directory without one,
  # so that they are only downloaded. The submodules are fuzzers and BoringSSL.
  FetchContent_Declare(
    uwebsockets
    GIT_REPOSITORY https://github.com/uNetworking/uWebSockets.git
    GIT_TAG v20.79.0
    GIT_SUBMODULES ""
    SOURCE_SUBDIR none)
  FetchContent_Declare(
    usockets
    GIT_REPOSITORY https://github.com/uNetworking/uSockets.git
    GIT_TAG v0.8.8
    GIT_SUBMODULES ""
    SOURCE_SUBDIR none)
  FetchContent_MakeAvailable(uwebsockets usockets)
  file(GLOB USOCKETS_SOURCES ${usockets_SOURCE_DIR}/src/*.c
       ${usockets_SOURCE_DIR}/src/eventing/*.c)
  add_library(hexapod_uws STATIC ${USOCKETS_SOURCES})
  target_compile_definitions(hexapod_uws PUBLIC LIBUS_NO_SSL UWS_NO_ZLIB)
  # vcpkg installs the headers under uwebsockets/, so they are found there here too.
  file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/uws)
  file(CREATE_LINK ${uwebsockets_SOURCE_DIR}/src
       ${CMAKE_CURRENT_BINARY_DIR}/uws/uwebsockets SYMBOLIC)
  target_include_directories(
    hexapod_uws SYSTEM PUBLIC ${usockets_SOURCE_DIR}/src
                              ${CMAKE_CURRENT_BINARY_DIR}/uws)
  set(HEXAPOD_UWS_TARGET hexapod_uws)
  message(STATUS "uWebSockets fetched into ${uwebsockets_SOURCE_DIR}")
endif()

# The frames, the places they wait in, the files and the server have no ROS in
# them: only message_json.cc knows the message types, as plain structures. The
# names of the gaits, the bounds of their speed and the longest step anybody could
# mean come from hexapod_gait.
add_library(
  gateway_core STATIC
  src/command.cc
  src/message_json.cc
  src/outbox.cc
  src/peer_address.cc
  src/points_file.cc
  src/rate_limit.cc
  src/server.cc
  src/static_site.cc
  src/wire.cc)
target_include_directories(gateway_core PUBLIC include)
target_link_libraries(
  gateway_core
  PUBLIC nlohmann_json::nlohmann_json
         ${geometry_msgs_TARGETS}
         ${hexapod_msgs_TARGETS}
         ${nav_msgs_TARGETS}
         ${rcl_interfaces_TARGETS}
         ${sensor_msgs_TARGETS}
         ${std_msgs_TARGETS}
  PRIVATE hexapod_gait::gait_core ${HEXAPOD_UWS_TARGET} Threads::Threads)

add_library(gateway_node STATIC src/command_relay.cc src/gateway_node.cc)
target_link_libraries(
  gateway_node PUBLIC gateway_core hexapod_gait::gait_core rclcpp::rclcpp
                      ${std_srvs_TARGETS})

add_executable(${PROJECT_NAME}_node src/main.cc)
target_link_libraries(${PROJECT_NAME}_node PRIVATE gateway_node)

install(TARGETS ${PROJECT_NAME}_node DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY config launch DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  # The server is tested through real connections to 127.0.0.1, on a port the
  # system chooses.
  ament_add_gtest(
    test_gateway
    test/test_command.cpp
    test/test_outbox.cpp
    test/test_peer_address.cpp
    test/test_points_file.cpp
    test/test_rate_limit.cpp
    test/test_server.cpp
    test/test_static_site.cpp
    test/test_wire.cpp
    TIMEOUT
    120)
  if(TARGET test_gateway)
    target_link_libraries(test_gateway gateway_core hexapod_gait::gait_core)
    # The same frames test the viewer, see src/hexapod_viewer/test.
    target_compile_definitions(
      test_gateway
      PRIVATE FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/test/fixtures")
  endif()

  # Asks the ROS graph what the node offers, on a graph nobody else is on.
  ament_add_gtest(test_gateway_node test/test_gateway_node.cpp ENV
                  ROS_AUTOMATIC_DISCOVERY_RANGE=OFF ROS_DOMAIN_ID=97)
  if(TARGET test_gateway_node)
    target_link_libraries(test_gateway_node gateway_node)
    target_compile_definitions(
      test_gateway_node
      PRIVATE FIXTURES="${CMAKE_CURRENT_SOURCE_DIR}/test/fixtures")
  endif()
endif()

ament_package()

cmake_minimum_required(VERSION 3.16)
project(hexapod_msgs)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(ament_cmake REQUIRED)
find_package(builtin_interfaces REQUIRED)
find_package(rosidl_default_generators REQUIRED)

# The fields are primitive types, except the time stamps of DashboardLog and
# DashboardObstacles, which are the one interface dependency.
rosidl_generate_interfaces(
  ${PROJECT_NAME}
  msg/ArmTicket.msg
  msg/DashboardLog.msg
  msg/DashboardObstacles.msg
  msg/DashboardStatus.msg
  msg/GaitSettings.msg
  msg/GaitState.msg
  msg/JoypadButton.msg
  msg/JoypadState.msg
  msg/JoypadThumbstick.msg
  msg/JoypadTrigger.msg
  srv/ArmWithTicket.srv
  DEPENDENCIES
  builtin_interfaces)

ament_export_dependencies(rosidl_default_runtime)

if(BUILD_TESTING)
  find_package(ament_cmake_gtest REQUIRED)
  ament_add_gtest(test_messages test/test_messages.cpp)
  if(TARGET test_messages)
    # Link the C++ interfaces this package generates, so the test uses the very
    # headers the consumers include.
    rosidl_get_typesupport_target(cpp_typesupport ${PROJECT_NAME}
                                  rosidl_typesupport_cpp)
    target_link_libraries(test_messages ${cpp_typesupport})
  endif()
endif()

ament_package()

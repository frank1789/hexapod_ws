#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <string>

#include "input_sensor.h"
#include "joypad.h"

int main(int argc, char** argv) {
  rclcpp::init(argc, argv);
  auto node = std::make_shared<Joypad>([](const std::string& name, const rclcpp::Logger& log) {
    return std::make_unique<hexapod::joypad::NamedSensor>(name, [log](const std::string& text, const bool is_problem) {
      if (is_problem) {
        RCLCPP_WARN(log, "%s: the body cannot follow the tilt", text.c_str());
      } else {
        RCLCPP_INFO(log, "%s", text.c_str());
      }
    });
  });
  RCLCPP_INFO(node->get_logger(), "start controller_node, starting from now you can control the hexapod by joypad.");
  rclcpp::spin(node);
  rclcpp::shutdown();
  return 0;
}

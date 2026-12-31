#ifndef JOYPAD_H
#define JOYPAD_H

#include <chrono>
#include <functional>
#include <memory>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/joy.hpp>
#include <string>
#include <unordered_map>

#include "hexapod_msgs/msg/joypad_button.hpp"
#include "hexapod_msgs/msg/joypad_state.hpp"
#include "hexapod_msgs/msg/joypad_thumbstick.hpp"
#include "hexapod_msgs/msg/joypad_trigger.hpp"
#include "joypad_button.h"
#include "joypad_thumbstick.h"
#include "joypad_trigger.h"
#include "motion_sensor.h"
#include "tilt_filter.h"

class Joypad : public rclcpp::Node {
 public:
  /** @brief Makes the motion sensor with a name; what happens to it goes to the logger. */
  using MakeSensor =
      std::function<std::unique_ptr<hexapod::joypad::MotionSensor>(const std::string& name, const rclcpp::Logger& log)>;

  /**
   * @brief Construct the Joypad node, subscribing to /joy and advertising the
   * remapped joypad/{button,thumbstick,trigger,state} topics.
   *
   * The motion sensor of the joypad is another device than the one behind /joy, so the node
   * reads it itself. Its tilt goes out with joypad/state, as long as there is one. Whatever is wrong
   * with the tilt leaves it out and is logged: STOP is a button of this node, which has to run.
   */
  explicit Joypad(const MakeSensor& make_sensor, const rclcpp::NodeOptions& options = rclcpp::NodeOptions());

  /**
   * @brief Destroy the Joypad object
   *
   */
  ~Joypad() override = default;

 private:
  using Clock = std::chrono::steady_clock;

  void controllerCallback(const sensor_msgs::msg::Joy::ConstSharedPtr& msg);
  void startTilt(const MakeSensor& make_sensor);
  void readMotionSensor();

  // Declared largest first so the node carries no avoidable padding.
  ThumbStick L3_thumbstick_;
  ThumbStick R3_thumbstick_;
  std::unordered_map<int, Button> buttons_;
  Trigger L2_triggers_;
  Trigger R2_triggers_;

  std::optional<hexapod::joypad::TiltFilter> tilt_;
  std::unique_ptr<hexapod::joypad::MotionSensor> motion_sensor_;
  Clock::time_point last_sample_{Clock::now()};
  rclcpp::TimerBase::SharedPtr motion_timer_;

  rclcpp::Subscription<sensor_msgs::msg::Joy>::SharedPtr joy_subscriber_;
  rclcpp::Publisher<hexapod_msgs::msg::JoypadTrigger>::SharedPtr trigger_publisher_;
  rclcpp::Publisher<hexapod_msgs::msg::JoypadThumbstick>::SharedPtr thumbstick_publisher_;
  rclcpp::Publisher<hexapod_msgs::msg::JoypadButton>::SharedPtr button_publisher_;
  rclcpp::Publisher<hexapod_msgs::msg::JoypadState>::SharedPtr state_publisher_;
};

#endif  // JOYPAD_H

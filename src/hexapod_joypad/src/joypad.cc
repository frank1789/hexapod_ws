#include "joypad.h"

#include <cstddef>
#include <numbers>
#include <stdexcept>
#include <string>
#include <tuple>

#include "button_table.h"
#include "buttonsmap_ps3joy.h"
#include "buttonsname.h"
#include "joypad_state.h"

namespace {

const std::string kTopicButton{"joypad/button"};
const std::string kTopicThumbstick{"joypad/thumbstick"};
const std::string kTopicTrigger{"joypad/trigger"};
const std::string kTopicState{"joypad/state"};

constexpr int kQueueDepth{10};

/** @brief How often a repeated complaint may be logged, in milliseconds. */
constexpr int kLogThrottleMs{2000};

/** @brief Degrees in half a turn, the numerator of the radian conversion. */
constexpr double kDegreesPerHalfTurn{180.0};

/** @brief Convert an angle from radians to degrees. */
constexpr double radiantToDeg(double angle) { return (angle * kDegreesPerHalfTurn) / std::numbers::pi; }

}  // namespace

Joypad::Joypad() : rclcpp::Node("controller_node"), buttons_(makeButtons()) {
  L3_thumbstick_.setName(thumbstick::kL3);
  R3_thumbstick_.setName(thumbstick::kR3);
  // The right stick read reversed on both axes on the topics: said by the
  // owner of the robot on 27 December 2026. The left stick was right.
  R3_thumbstick_.setReversed(true);
  L2_triggers_.setName(trigger::kL2);
  R2_triggers_.setName(trigger::kR2);
  // Subscribe to the /joy topic for input from joystick
  joy_subscriber_ = create_subscription<sensor_msgs::msg::Joy>(
      "joy", kQueueDepth, [this](const sensor_msgs::msg::Joy::ConstSharedPtr& msg) { controllerCallback(msg); });

  trigger_publisher_ = create_publisher<hexapod_msgs::msg::JoypadTrigger>(kTopicTrigger, kQueueDepth);
  thumbstick_publisher_ = create_publisher<hexapod_msgs::msg::JoypadThumbstick>(kTopicThumbstick, kQueueDepth);
  button_publisher_ = create_publisher<hexapod_msgs::msg::JoypadButton>(kTopicButton, kQueueDepth);
  state_publisher_ = create_publisher<hexapod_msgs::msg::JoypadState>(kTopicState, kQueueDepth);
}

void Joypad::controllerCallback(const sensor_msgs::msg::Joy::ConstSharedPtr& msg) {
  RCLCPP_DEBUG_STREAM(get_logger(), "Joypad::controllerCallback");

  // The driver must expose every axis the remap reads, otherwise the indexing
  // below is out of bounds. Fail loudly instead of publishing garbage.
  constexpr std::size_t kRequiredAxes{6};
  if (msg->axes.size() < kRequiredAxes) {
    RCLCPP_ERROR_STREAM(get_logger(), "joy message carries " << msg->axes.size() << " axes, at least " << kRequiredAxes
                                                             << " are required; ignoring it");
    return;
  }

  for (std::size_t i = 0; i < msg->buttons.size(); ++i) {
    const auto index = static_cast<int>(i);
    buttons_[index].setButton(msg->buttons[i]);
    RCLCPP_DEBUG_STREAM(get_logger(), buttons_[index]);
    if (buttons_[index].getValue() != 0) {
      hexapod_msgs::msg::JoypadButton btn_msg;
      btn_msg.button_name = buttons_[index].getName();
      btn_msg.value = buttons_[index].getValue();
      button_publisher_->publish(btn_msg);
    }
  }
  // init msg variables
  hexapod_msgs::msg::JoypadThumbstick tbs_msg_left;
  hexapod_msgs::msg::JoypadThumbstick tbs_msg_right;
  hexapod_msgs::msg::JoypadTrigger tgr_msg_left;
  hexapod_msgs::msg::JoypadTrigger tgr_msg_right;
  // read/remap raw values from thumbsticks and triggers
  L3_thumbstick_.setAxes(msg->axes[PS3_X_AXIS_L3], msg->axes[PS3_Y_AXIS_L3]);
  R3_thumbstick_.setAxes(msg->axes[PS3_X_AXIS_R3], msg->axes[PS3_Y_AXIS_R3]);
  L2_triggers_.setValue(msg->axes[PS3_TRIGGER_L2]);
  R2_triggers_.setValue(msg->axes[PS3_TRIGGER_R2]);
  // clang-format off
  // send update values left
  tbs_msg_left.thumbstick_name = L3_thumbstick_.getName();
  std::tie(tbs_msg_left.x_axis, tbs_msg_left.y_axis) = L3_thumbstick_.getAxesValues();
  std::tie(tbs_msg_left.vector_magnitute, tbs_msg_left.vector_angle_rad) = L3_thumbstick_.getVectorAxisAngle();
  tbs_msg_left.vector_angle_degree = radiantToDeg(tbs_msg_left.vector_angle_rad);
  // send update values right
  tbs_msg_right.thumbstick_name = R3_thumbstick_.getName();
  std::tie(tbs_msg_right.x_axis, tbs_msg_right.y_axis) = R3_thumbstick_.getAxesValues();
  std::tie(tbs_msg_right.vector_magnitute, tbs_msg_right.vector_angle_rad) = R3_thumbstick_.getVectorAxisAngle();
  tbs_msg_right.vector_angle_degree = radiantToDeg(tbs_msg_right.vector_angle_rad);
  // clang-format on
  // publish
  thumbstick_publisher_->publish(tbs_msg_left);
  thumbstick_publisher_->publish(tbs_msg_right);
  // trigger left and right message
  tgr_msg_left.trigger_name = L2_triggers_.getName();
  tgr_msg_left.value = L2_triggers_.getValue();
  tgr_msg_right.trigger_name = R2_triggers_.getName();
  tgr_msg_right.value = R2_triggers_.getValue();
  // publish triggers
  trigger_publisher_->publish(tgr_msg_left);
  trigger_publisher_->publish(tgr_msg_right);
  // The complete state, which unlike joypad/button also reports releases.
  try {
    state_publisher_->publish(
        makeJoypadState(L3_thumbstick_, R3_thumbstick_, L2_triggers_, R2_triggers_, msg->buttons));
  } catch (const std::invalid_argument& error) {
    RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "joypad/state not published: %s", error.what());
  }
  // print information
  RCLCPP_DEBUG_STREAM(get_logger(), L3_thumbstick_);
  RCLCPP_DEBUG_STREAM(get_logger(), R3_thumbstick_);
  RCLCPP_DEBUG_STREAM(get_logger(), L2_triggers_);
  RCLCPP_DEBUG_STREAM(get_logger(), R2_triggers_);
}

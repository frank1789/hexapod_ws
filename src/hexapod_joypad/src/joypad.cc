#include "joypad.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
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

/** @brief How often the joypad itself measures is not written down anywhere. The tilt is smoothed over more than ten of
 * these. */
constexpr std::chrono::milliseconds kSamplePeriod{10};

/** @brief A sign as whoever wrote it meant it, so that a number too large for an int is refused as well. */
int readSign(rclcpp::Node& node, const std::string& name) {
  const auto sign = node.declare_parameter<std::int64_t>(name, 1);
  if (sign != 1 && sign != -1) {
    throw std::invalid_argument(name + " must be 1 or -1, not " + std::to_string(sign));
  }
  return static_cast<int>(sign);
}

hexapod::joypad::TiltSettings readTiltSettings(rclcpp::Node& node) {
  return {.filter_s = node.declare_parameter<double>("tilt_filter_s", hexapod::joypad::TiltSettings{}.filter_s),
          .roll_sign = readSign(node, "tilt_roll_sign"),
          .pitch_sign = readSign(node, "tilt_pitch_sign"),
          .still_s = node.declare_parameter<double>("tilt_still_s", hexapod::joypad::TiltSettings{}.still_s)};
}

/** @brief Degrees in half a turn, the numerator of the radian conversion. */
constexpr double kDegreesPerHalfTurn{180.0};

/** @brief Convert an angle from radians to degrees. */
constexpr double radiantToDeg(double angle) { return (angle * kDegreesPerHalfTurn) / std::numbers::pi; }

}  // namespace

Joypad::Joypad(const MakeSensor& make_sensor, const rclcpp::NodeOptions& options)
    : rclcpp::Node("controller_node", options), buttons_(makeButtons()) {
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

  try {
    startTilt(make_sensor);
  } catch (const std::exception& error) {
    // Whatever it was, the buttons matter more.
    tilt_.reset();
    motion_sensor_.reset();
    RCLCPP_ERROR(get_logger(), "THE TILT OF THE JOYPAD IS OFF, the buttons work: %s", error.what());
  }
}

void Joypad::startTilt(const MakeSensor& make_sensor) {
  tilt_.emplace(readTiltSettings(*this));
  if (const auto name = declare_parameter<std::string>("motion_sensor_name", ""); !name.empty()) {
    motion_sensor_ = make_sensor(name, get_logger());
    motion_timer_ = create_wall_timer(kSamplePeriod, [this]() { readMotionSensor(); });
  }
}

void Joypad::readMotionSensor() {
  const auto now = Clock::now();
  tilt_->Update(motion_sensor_->Read(), std::chrono::duration<double>{now - last_sample_}.count());
  last_sample_ = now;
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
    auto state = makeJoypadState(L3_thumbstick_, R3_thumbstick_, L2_triggers_, R2_triggers_, msg->buttons);
    if (const auto tilt = tilt_ ? tilt_->tilt() : std::nullopt) {
      state.tilt_known = true;
      state.tilt_roll = tilt->roll;
      state.tilt_pitch = tilt->pitch;
    }
    state_publisher_->publish(state);
  } catch (const std::invalid_argument& error) {
    RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "joypad/state not published: %s", error.what());
  }
  // print information
  RCLCPP_DEBUG_STREAM(get_logger(), L3_thumbstick_);
  RCLCPP_DEBUG_STREAM(get_logger(), R3_thumbstick_);
  RCLCPP_DEBUG_STREAM(get_logger(), L2_triggers_);
  RCLCPP_DEBUG_STREAM(get_logger(), R2_triggers_);
}

/**
 * @file test_joypad_node.cpp
 * @brief The tilt goes out with the state of the joypad while its sensor is there, and not a moment longer.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "joypad.h"

namespace {

using namespace std::chrono_literals;
using hexapod::joypad::Acceleration;
using hexapod::joypad::MotionSensor;
using hexapod_msgs::msg::JoypadState;
using sensor_msgs::msg::Joy;

/** @brief Where the driver of the controller has the button that stops the robot. */
constexpr std::size_t kPlaystation{10};

/** @brief What the made-up sensor measures now. */
std::optional<Acceleration>& Measured() {
  static std::optional<Acceleration> measured;
  return measured;
}

class MadeUp final : public MotionSensor {
 public:
  std::optional<Acceleration> Read() override { return Measured(); }
};

rclcpp::NodeOptions Shipped() {
  return rclcpp::NodeOptions().arguments({"--ros-args", "--params-file", CONFIGURATION});
}

class JoypadNodeTest : public testing::Test {
 protected:
  static void SetUpTestSuite() { rclcpp::init(0, nullptr); }
  static void TearDownTestSuite() { rclcpp::shutdown(); }

  std::shared_ptr<Joypad> Start(const rclcpp::NodeOptions& t_options) {
    return std::make_shared<Joypad>(
        [this](const std::string& t_name, const rclcpp::Logger& /*log*/) {
          asked_for_ = t_name;
          return std::make_unique<MadeUp>();
        },
        t_options);
  }

  /** @brief Press one button or none for a while; the last state of the joypad that came of it. */
  JoypadState Hold(const std::shared_ptr<Joypad>& t_node, const std::chrono::milliseconds t_time,
                   const std::optional<std::size_t> t_button = std::nullopt) {
    std::optional<JoypadState> last;
    const auto subscriber = client_->create_subscription<JoypadState>(
        "/joypad/state", 10, [&last](const JoypadState& t_message) { last = t_message; });
    const auto until = std::chrono::steady_clock::now() + t_time;
    const auto deadline = until + 10s;
    while (std::chrono::steady_clock::now() < until || (!last && std::chrono::steady_clock::now() < deadline)) {
      Joy joy;
      joy.axes.assign(6, 0.0F);
      joy.buttons.assign(17, 0);
      if (t_button) {
        joy.buttons.at(*t_button) = 1;
      }
      joy_->publish(joy);
      rclcpp::spin_some(t_node);
      rclcpp::spin_some(client_);
      std::this_thread::sleep_for(5ms);
    }
    if (!last) {
      ADD_FAILURE() << "the node says nothing";
      return JoypadState{};
    }
    return *last;
  }

  std::string asked_for_;
  rclcpp::Node::SharedPtr client_ = std::make_shared<rclcpp::Node>("client");
  rclcpp::Publisher<Joy>::SharedPtr joy_ = client_->create_publisher<Joy>("/joy", 10);
};

TEST_F(JoypadNodeTest, SendsTheTiltWhileTheSensorIsThere) {
  Measured() = std::nullopt;
  const auto node = Start(Shipped());
  EXPECT_EQ(asked_for_, "Sony PLAYSTATION(R)3 Controller Motion Sensors") << "as the kernel names it";
  EXPECT_FALSE(Hold(node, 100ms).tilt_known);

  Measured() = Acceleration{.x = -0.6, .y = 0.8};  // the left side up
  const JoypadState tilted = Hold(node, 200ms);
  EXPECT_TRUE(tilted.tilt_known);
  EXPECT_NEAR(tilted.tilt_roll, 0.6435, 1e-3);
  EXPECT_NEAR(tilted.tilt_pitch, 0.0, 1e-9);

  Measured() = std::nullopt;
  const JoypadState gone = Hold(node, 200ms);
  EXPECT_FALSE(gone.tilt_known);
  EXPECT_EQ(gone.tilt_roll, 0.0) << "nor the last tilt";
}

TEST_F(JoypadNodeTest, TheSignsAreParameters) {
  Measured() = Acceleration{.x = -0.48, .y = 0.64, .z = 0.6};
  const auto plain = Hold(Start(Shipped()), 200ms);
  ASSERT_GT(plain.tilt_roll, 0.1);
  ASSERT_GT(plain.tilt_pitch, 0.1);
  const auto turned = Hold(
      Start(Shipped().append_parameter_override("tilt_roll_sign", -1).append_parameter_override("tilt_pitch_sign", -1)),
      200ms);
  EXPECT_NEAR(turned.tilt_roll, -plain.tilt_roll, 1e-9);
  EXPECT_NEAR(turned.tilt_pitch, -plain.tilt_pitch, 1e-9);
}

TEST_F(JoypadNodeTest, WithoutANameNoSensorIsLookedFor) {
  Measured() = Acceleration{.y = 1.0};
  const auto node = Start(Shipped().append_parameter_override("motion_sensor_name", ""));
  EXPECT_FALSE(Hold(node, 100ms).tilt_known);
  EXPECT_TRUE(asked_for_.empty());
}

// This node has the button that stops the robot.
TEST_F(JoypadNodeTest, ATiltThatMakesNoSenseIsLeftOutAndTheButtonsWork) {
  Measured() = Acceleration{.x = -0.6, .y = 0.8};
  const std::vector<rclcpp::Parameter> wrong{
      {"tilt_roll_sign", 0},    {"tilt_pitch_sign", std::int64_t{4294967297}},  // 1 once it is cut to an int
      {"tilt_roll_sign", "-1"}, {"tilt_filter_s", 0.0},
      {"tilt_still_s", 0.0},    {"motion_sensor_name", 14}};
  for (const auto& parameter : wrong) {
    std::shared_ptr<Joypad> node;
    ASSERT_NO_THROW(node = Start(Shipped().parameter_overrides({parameter}))) << parameter;
    const JoypadState state = Hold(node, 100ms, kPlaystation);
    EXPECT_TRUE(state.playstation) << parameter;
    EXPECT_FALSE(state.tilt_known) << parameter;
  }
}

TEST_F(JoypadNodeTest, ASensorThatCannotBeMadeLeavesTheButtons) {
  const auto node = std::make_shared<Joypad>(
      [](const std::string& /*name*/, const rclcpp::Logger& /*log*/) -> std::unique_ptr<MotionSensor> {
        throw std::runtime_error("no");
      },
      Shipped());
  EXPECT_TRUE(Hold(node, 100ms, kPlaystation).playstation);
}

TEST_F(JoypadNodeTest, ASensorThatIsFrozenSendsNoTilt) {
  Measured() = Acceleration{.x = -0.6, .y = 0.8};
  const auto node = Start(Shipped().append_parameter_override("tilt_still_s", 0.5));
  EXPECT_TRUE(Hold(node, 200ms).tilt_known);
  EXPECT_FALSE(Hold(node, 700ms).tilt_known);
  Measured() = Acceleration{.x = -0.5, .y = 0.8};
  EXPECT_TRUE(Hold(node, 200ms).tilt_known);
}

}  // namespace

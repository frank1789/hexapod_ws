/**
 * @file test_gait_node.cpp
 * @brief The node with the shipped configuration: what it accepts, and what it says of itself.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>
#include <rcutils/logging.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <functional>
#include <hexapod_msgs/msg/gait_settings.hpp>
#include <hexapod_msgs/msg/gait_state.hpp>
#include <hexapod_msgs/msg/joypad_state.hpp>
#include <limits>
#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <std_msgs/msg/bool.hpp>
#include <std_msgs/msg/string.hpp>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "hexapod_gait/gait_node.h"

namespace {

using namespace std::chrono_literals;
using hexapod::gait::GaitNode;
using hexapod_msgs::msg::GaitSettings;
using hexapod_msgs::msg::GaitState;
using hexapod_msgs::msg::JoypadState;

rclcpp::NodeOptions Shipped() {
  return rclcpp::NodeOptions().arguments({"--ros-args", "--params-file", CONFIGURATION});
}

// The lines of the log that begin so while this exists; for one thread.
class LogLines {
 public:
  explicit LogLines(const std::string& t_begin) : before_(rcutils_logging_get_output_handler()) {
    begin() = t_begin;
    lines().clear();
    rcutils_logging_set_output_handler([](const rcutils_log_location_t* /*location*/, int /*severity*/,
                                          const char* /*name*/, rcutils_time_point_value_t /*time*/,
                                          const char* t_format, va_list* t_arguments) {
      std::array<char, 256> text{};
      vsnprintf(text.data(), text.size(), t_format, *t_arguments);
      if (const std::string line(text.data()); line.starts_with(begin())) {
        lines().push_back(line);
      }
    });
  }
  ~LogLines() { rcutils_logging_set_output_handler(before_); }
  LogLines(const LogLines&) = delete;
  LogLines& operator=(const LogLines&) = delete;
  LogLines(LogLines&&) = delete;
  LogLines& operator=(LogLines&&) = delete;

  static std::vector<std::string>& lines() {
    static std::vector<std::string> lines;
    return lines;
  }

 private:
  static std::string& begin() {
    static std::string begin;
    return begin;
  }

  rcutils_logging_output_handler_t before_;
};

class GaitNodeTest : public testing::Test {
 protected:
  static void SetUpTestSuite() { rclcpp::init(0, nullptr); }
  static void TearDownTestSuite() { rclcpp::shutdown(); }

  // The first state that was made after everything sent before had arrived.
  GaitState Ask(const GaitSettings& t_settings) {
    settings_->publish(t_settings);
    Spin(20);
    return state_;
  }

  void Spin(const int t_states) {
    const int wanted = heard_ + t_states;
    const auto deadline = std::chrono::steady_clock::now() + 10s;
    while (heard_ < wanted && std::chrono::steady_clock::now() < deadline) {
      rclcpp::spin_some(gait_);
      rclcpp::spin_some(client_);
      std::this_thread::sleep_for(2ms);
    }
    ASSERT_GE(heard_, wanted) << "the node says nothing";
  }

  // Sends the joypad as it stands, once for each state heard, for so many states.
  void Hold(const JoypadState& t_joypad, const int t_states) {
    for (int state = 0; state < t_states && !HasFatalFailure(); ++state) {
      if (bridge_speaks_) {
        motion_->publish(armed_);
        if (source_speaks_) {
          pose_source_->publish(source_);
        }
      }
      joypad_->publish(t_joypad);
      Spin(1);
    }
  }

  void SetUp() override {
    Spin(1);
    const auto deadline = std::chrono::steady_clock::now() + 10s;
    while ((settings_->get_subscription_count() == 0 || joypad_->get_subscription_count() == 0 ||
            motion_->get_subscription_count() == 0 || pose_source_->get_subscription_count() == 0) &&
           std::chrono::steady_clock::now() < deadline) {
      std::this_thread::sleep_for(2ms);
    }
  }

  /** @brief What the bridge says: whether it is armed, and whose poses it follows. Repeated by @ref Hold. */
  void Bridge(const bool t_armed, const std::string& t_source) {
    armed_.data = t_armed;
    source_.data = t_source;
    bridge_speaks_ = true;
  }

  static GaitSettings Step(const double t_length, const double t_height) {
    GaitSettings settings;
    settings.step_length = t_length;
    settings.step_height = t_height;
    return settings;
  }

  int heard_{0};
  GaitState state_;
  std::shared_ptr<GaitNode> gait_ = std::make_shared<GaitNode>(Shipped());
  rclcpp::Node::SharedPtr client_ = std::make_shared<rclcpp::Node>("client");
  std_msgs::msg::Bool armed_;
  std_msgs::msg::String source_;
  bool bridge_speaks_{false};
  bool source_speaks_{true};
  rclcpp::Publisher<std_msgs::msg::Bool>::SharedPtr motion_ =
      client_->create_publisher<std_msgs::msg::Bool>("/motion_enabled", 10);
  rclcpp::Publisher<std_msgs::msg::String>::SharedPtr pose_source_ =
      client_->create_publisher<std_msgs::msg::String>("/pose_source", 10);
  rclcpp::Publisher<GaitSettings>::SharedPtr settings_ = client_->create_publisher<GaitSettings>("/gait/settings", 10);
  rclcpp::Publisher<JoypadState>::SharedPtr joypad_ = client_->create_publisher<JoypadState>("/joypad/state", 10);
  rclcpp::Subscription<GaitState>::SharedPtr subscriber_ =
      client_->create_subscription<GaitState>("/gait/state", 10, [this](const GaitState& t_message) {
        state_ = t_message;
        ++heard_;
      });
};

TEST_F(GaitNodeTest, SaysTheStepAndTheRangeOfItsConfiguration) {
  const auto parameter = [this](const std::string& t_name) { return gait_->get_parameter(t_name).as_double(); };
  EXPECT_EQ(state_.step_length, parameter("step_length"));
  EXPECT_EQ(state_.step_height, parameter("step_height"));
  EXPECT_EQ(state_.step_length_min, parameter("step_length_min"));
  EXPECT_EQ(state_.step_length_max, parameter("step_length_max"));
  EXPECT_EQ(state_.step_height_min, parameter("step_height_min"));
  EXPECT_EQ(state_.step_height_max, parameter("step_height_max"));
  EXPECT_LT(state_.step_length_min, state_.step_length_max) << "there is something to choose";
  EXPECT_LT(state_.step_height_min, state_.step_height_max);
}

TEST_F(GaitNodeTest, TakesAStepAndLeavesTheRestAsItIs) {
  const GaitState before = state_;
  const GaitState shorter = Ask(Step(before.step_length_min, 0.0));
  EXPECT_EQ(shorter.step_length, before.step_length_min);
  EXPECT_EQ(shorter.step_height, before.step_height);
  EXPECT_EQ(shorter.speed, before.speed);
  EXPECT_EQ(shorter.selected, before.selected);
  const GaitState higher = Ask(Step(0.0, before.step_height_max));
  EXPECT_EQ(higher.step_length, before.step_length_min) << "0 leaves it as it is";
  EXPECT_EQ(higher.step_height, before.step_height_max);
  GaitSettings speed;
  speed.speed = 0.5;
  const GaitState slower = Ask(speed);
  EXPECT_EQ(slower.speed, 0.5);
  EXPECT_EQ(slower.step_length, before.step_length_min);
  EXPECT_EQ(slower.step_height, before.step_height_max);
  EXPECT_FALSE(slower.walking) << "a step is no order to walk";
}

// What a button that undoes the changes sends, so it must be the configuration and not the walk of now.
TEST_F(GaitNodeTest, RepeatsWhatItBeganWithWhateverWasChangedSince) {
  std::vector<GaitSettings> said;
  const auto listener = client_->create_subscription<GaitSettings>(
      "/gait/defaults", 10, [&said](const GaitSettings& t_message) { said.push_back(t_message); });
  const GaitState before = state_;
  GaitSettings other = Step(before.step_length_min, before.step_height_max);
  other.gait = "wave";
  other.speed = 0.5;
  const GaitState changed = Ask(other);
  ASSERT_EQ(changed.step_length, before.step_length_min);
  ASSERT_EQ(changed.speed, 0.5);
  said.clear();
  Spin(120);  // 2.4 s
  ASSERT_GE(said.size(), 2U) << "for a viewer that comes later";
  ASSERT_LE(said.size(), 4U) << "once a second is enough";
  const GaitSettings& defaults = said.back();
  EXPECT_EQ(defaults.gait, gait_->get_parameter("gait").as_string());
  EXPECT_EQ(defaults.speed, 1.0);
  EXPECT_EQ(defaults.step_length, gait_->get_parameter("step_length").as_double());
  EXPECT_EQ(defaults.step_height, gait_->get_parameter("step_height").as_double());

  const GaitState back = Ask(defaults);
  EXPECT_EQ(back.selected, before.selected);
  EXPECT_EQ(back.speed, before.speed);
  EXPECT_EQ(back.step_length, before.step_length);
  EXPECT_EQ(back.step_height, before.step_height);
}

TEST_F(GaitNodeTest, RefusesAStepOutsideItsRangeAndSaysSo) {
  const GaitState before = state_;
  const LogLines log{"refused"};
  EXPECT_EQ(Ask(Step(before.step_length_max + 0.001, 0.0)).step_length, before.step_length) << "nor clamped";
  EXPECT_EQ(Ask(Step(0.0, before.step_height_min - 0.001)).step_height, before.step_height) << "nor clamped";
  const auto said = [](const std::string& t_what) {
    return std::ranges::any_of(
        LogLines::lines(), [&t_what](const std::string& t_line) { return t_line.find(t_what) != std::string::npos; });
  };
  EXPECT_TRUE(said("step length"));
  EXPECT_TRUE(said("step height"));
  for (const double bad :
       {-0.05, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), 10.0}) {
    const GaitState after = Ask(Step(bad, bad));
    EXPECT_EQ(after.step_length, before.step_length) << bad;
    EXPECT_EQ(after.step_height, before.step_height) << bad;
  }
}

TEST_F(GaitNodeTest, TriangleBringsTheWalkToRestAndKeepsTheWayWalked) {
  JoypadState ahead;
  ahead.left_y = 1.0;
  Hold(JoypadState{}, 5);
  Hold(ahead, 75);
  ASSERT_TRUE(state_.walking);

  JoypadState triangle = ahead;
  triangle.triangle = true;
  Hold(triangle, 5);
  for (int states = 0; state_.walking && states < 500; ++states) {
    Hold(ahead, 1);
  }
  ASSERT_FALSE(state_.walking) << "the stick is still held";
  const auto rest_x = gait_->get_parameter("rest_x").as_double_array();
  for (std::size_t leg = 0; leg < rest_x.size(); ++leg) {
    EXPECT_NEAR(state_.foot_x.at(leg), rest_x.at(leg), 1e-8);
    EXPECT_NEAR(state_.foot_z.at(leg), 0.0, 1e-8);
  }
  const double walked = state_.base_x;
  EXPECT_GT(walked, 0.0) << "the way counted is kept";
  Hold(ahead, 25);
  EXPECT_FALSE(state_.walking);
  EXPECT_EQ(state_.base_x, walked);

  Hold(JoypadState{}, 5);
  Hold(ahead, 75);
  EXPECT_TRUE(state_.walking);
  EXPECT_GT(state_.base_x, walked);
}

TEST_F(GaitNodeTest, SaysWhereTheJoypadPutTheBody) {
  Hold(JoypadState{}, 5);
  EXPECT_EQ(state_.body_z, 0.0);
  JoypadState held;
  held.l2 = 1.0;
  held.r1 = true;
  held.up = true;
  held.right = true;
  Hold(held, 20);
  EXPECT_GT(state_.body_x, 0.01) << "up is ahead";
  EXPECT_LT(state_.body_y, -0.01) << "right is not left";
  EXPECT_LT(state_.body_z, -0.01);
  EXPECT_LT(state_.body_yaw, -0.05);
  EXPECT_EQ(state_.body_roll, 0.0);
  EXPECT_EQ(state_.body_pitch, 0.0);
  EXPECT_FALSE(state_.walking) << "the body moves without a step";

  JoypadState stick;
  stick.right_x = 0.8;
  stick.right_y = 0.6;
  Hold(stick, 10);
  EXPECT_LT(state_.body_roll, -0.01);
  EXPECT_LT(state_.body_pitch, -0.01);

  Hold(JoypadState{}, 5);
  const GaitState kept = state_;
  Hold(JoypadState{}, 20);
  EXPECT_EQ(state_.body_x, kept.body_x);
  EXPECT_EQ(state_.body_y, kept.body_y);
  EXPECT_EQ(state_.body_z, kept.body_z);
  EXPECT_EQ(state_.body_roll, kept.body_roll);
  EXPECT_EQ(state_.body_pitch, kept.body_pitch);
  EXPECT_EQ(state_.body_yaw, kept.body_yaw);

  JoypadState triangle;
  triangle.triangle = true;
  Hold(triangle, 5);
  EXPECT_EQ(state_.body_x, 0.0);
  EXPECT_EQ(state_.body_y, 0.0);
  EXPECT_EQ(state_.body_z, 0.0);

  JoypadState back;
  back.down = true;
  back.left = true;
  Hold(back, 20);
  EXPECT_LT(state_.body_x, -0.01);
  EXPECT_GT(state_.body_y, 0.01);
  Hold(triangle, 5);
  EXPECT_EQ(state_.body_x, 0.0);
  EXPECT_EQ(state_.body_roll, 0.0);
  EXPECT_EQ(state_.body_pitch, 0.0);
  EXPECT_EQ(state_.body_yaw, 0.0);
}

TEST_F(GaitNodeTest, TheBodyStopsWhenTheJoypadFallsSilent) {
  JoypadState held;
  held.l2 = 0.1;
  Hold(held, 5);
  Spin(40);  // 0.8 s without a message, the node waits 0.5
  const double silent = state_.body_z;
  EXPECT_LT(silent, 0.0);
  EXPECT_GT(silent, -0.05);
  Spin(20);
  EXPECT_EQ(state_.body_z, silent);
}

TEST_F(GaitNodeTest, TriangleBringsTheBodyToRestWithTheWalk) {
  JoypadState both;
  both.left_y = 1.0;
  both.l1 = true;
  Hold(JoypadState{}, 5);
  Hold(both, 40);
  ASSERT_TRUE(state_.walking);
  ASSERT_GT(state_.body_yaw, 0.0);
  JoypadState triangle;
  triangle.triangle = true;
  Hold(triangle, 5);
  EXPECT_EQ(state_.body_yaw, 0.0);
  for (int states = 0; state_.walking && states < 500; ++states) {
    Hold(JoypadState{}, 1);
  }
  EXPECT_FALSE(state_.walking);
}

TEST_F(GaitNodeTest, AFrozenWalkGoesOnBeingPublishedAndSaysWhichLeg) {
  JoypadState tilted;
  tilted.right_x = 0.8;
  tilted.right_y = 0.8;
  tilted.l2 = 1.0;
  Hold(JoypadState{}, 5);
  Hold(tilted, 60);
  EXPECT_TRUE(state_.frozen_by.empty()) << "standing, nothing is frozen";
  JoypadState ahead;
  ahead.left_y = 1.0;
  for (int states = 0; state_.frozen_by.empty() && states < 150; ++states) {
    Hold(ahead, 1);
  }
  ASSERT_FALSE(state_.frozen_by.empty());
  EXPECT_TRUE(state_.frozen_by.starts_with("L_") || state_.frozen_by.starts_with("R_")) << state_.frozen_by;
  Hold(ahead, 3);
  const GaitState frozen = state_;
  // Hold counts the messages: a silent node would never get here. A second is twice what stops an armed robot.
  Hold(ahead, 50);
  for (int states = 0; state_.frozen_by.empty() && states < 10; ++states) {
    Hold(ahead, 1);
  }
  EXPECT_EQ(state_.frozen_by, frozen.frozen_by);
  EXPECT_TRUE(state_.walking);
  // A tick of the node that comes early asks for less of a step, and that little may still be within reach: so it
  // may creep up to the end of the reach. A walk would have gone 15 cm.
  constexpr double kCreepM{0.005};
  EXPECT_NEAR(state_.base_x, frozen.base_x, kCreepM);
  for (std::size_t leg = 0; leg < frozen.foot_x.size(); ++leg) {
    EXPECT_NEAR(state_.foot_x.at(leg), frozen.foot_x.at(leg), kCreepM);
    EXPECT_NEAR(state_.foot_z.at(leg), frozen.foot_z.at(leg), kCreepM);
  }
  EXPECT_EQ(state_.body_z, frozen.body_z);

  ahead.triangle = true;
  Hold(ahead, 10);
  EXPECT_TRUE(state_.frozen_by.empty()) << "Triangle recentres the body";
  EXPECT_NEAR(state_.body_z, 0.0, 1e-12);
}

TEST_F(GaitNodeTest, AFrozenWalkComesToStandWhenTheJoypadFallsSilent) {
  JoypadState low;
  low.right_x = 0.8;
  low.right_y = 0.8;
  low.l2 = 1.0;
  Hold(JoypadState{}, 5);
  Hold(low, 60);
  JoypadState ahead;
  ahead.left_y = 1.0;
  for (int states = 0; state_.frozen_by.empty() && states < 150; ++states) {
    Hold(ahead, 1);
  }
  ASSERT_FALSE(state_.frozen_by.empty());
  Spin(200);  // 0.5 s until it counts as silent, 2 for the feet, and the body as far as it must
  EXPECT_FALSE(state_.walking);
  EXPECT_TRUE(state_.frozen_by.empty());
}

/** @brief A joypad whose sensor is heard, held at an angle. */
JoypadState HeldAt(const double t_roll, const double t_pitch) {
  JoypadState joypad;
  joypad.tilt_known = true;
  joypad.tilt_roll = t_roll;
  joypad.tilt_pitch = t_pitch;
  return joypad;
}

TEST_F(GaitNodeTest, SelectMakesTheBodyFollowTheTiltOfTheJoypadAndLeavesTheRest) {
  Bridge(true, "walk");
  JoypadState up;
  up.r2 = 1.0;
  Hold(JoypadState{}, 5);
  Hold(up, 10);
  const double height = state_.body_z;
  ASSERT_GT(height, 0.0);
  JoypadState tilted = HeldAt(0.1, -0.05);
  Hold(tilted, 20);
  EXPECT_FALSE(state_.tilt_from_joypad) << "off until somebody asks for it";
  EXPECT_EQ(state_.body_roll, 0.0);

  JoypadState pressed = tilted;
  pressed.select = true;
  Hold(pressed, 3);
  EXPECT_TRUE(state_.tilt_from_joypad);
  EXPECT_GT(state_.body_roll, 0.0);
  EXPECT_LT(state_.body_roll, 0.095) << "no jump";
  Hold(tilted, 30);
  EXPECT_NEAR(state_.body_roll, 0.1, 1e-9);
  EXPECT_NEAR(state_.body_pitch, -0.05, 1e-9);
  EXPECT_EQ(state_.body_z, height) << "Select does not recentre here";

  Hold(pressed, 3);
  EXPECT_FALSE(state_.tilt_from_joypad);
  Hold(tilted, 30);
  EXPECT_EQ(state_.body_roll, 0.0);
  EXPECT_EQ(state_.body_pitch, 0.0);
  EXPECT_EQ(state_.body_z, height);
}

class TiltOfTheJoypadTest : public GaitNodeTest {
 protected:
  void Press() {
    Hold(tilted_, 3);
    JoypadState pressed = tilted_;
    pressed.select = true;
    Hold(pressed, 3);
    Hold(tilted_, 20);
  }

  void SwitchOn() {
    Bridge(true, "walk");
    Press();
    ASSERT_TRUE(state_.tilt_from_joypad);
    ASSERT_NEAR(state_.body_roll, 0.1, 1e-9);
  }

  void ExpectLevel(const std::string& t_when) const {
    EXPECT_FALSE(state_.tilt_from_joypad) << t_when;
    EXPECT_EQ(state_.body_roll, 0.0) << t_when;
  }

  JoypadState tilted_ = HeldAt(0.1, 0.0);
};

TEST_F(TiltOfTheJoypadTest, AStopEndsItAndANewArmDoesNotBringItBack) {
  SwitchOn();
  {
    const LogLines log{"the body no longer follows"};
    Bridge(false, "walk");
    Hold(tilted_, 30);
    ExpectLevel("stopped");
    ASSERT_EQ(LogLines::lines().size(), 1U);
    EXPECT_TRUE(LogLines::lines()[0].ends_with("the robot was stopped")) << LogLines::lines()[0];
  }
  Press();
  ExpectLevel("pressed while stopped");
  Bridge(true, "walk");
  Hold(tilted_, 20);
  ExpectLevel("armed again");
}

// Select is the button that recentres the rig in the panel. Pressed for that, it must not wait for Maya to fall silent.
TEST_F(TiltOfTheJoypadTest, FollowsNothingWhileMayaIsFollowedNorAfterwards) {
  Bridge(true, "maya");
  Press();
  ExpectLevel("pressed for the rig");
  Bridge(true, "walk");
  Hold(tilted_, 20);
  ExpectLevel("Maya fell silent");

  SwitchOn();
  Bridge(true, "maya");
  Hold(tilted_, 30);
  ExpectLevel("Maya took over");
  Bridge(true, "walk");
  Hold(tilted_, 20);
  ExpectLevel("and fell silent");
}

TEST_F(TiltOfTheJoypadTest, FollowsNothingWithoutABridge) {
  Press();
  ExpectLevel("never heard");
  SwitchOn();
  const LogLines log{"the body no longer follows"};
  bridge_speaks_ = false;
  Hold(tilted_, 60);  // 1.2 s: half a second until it counts as silent, and the way back
  ExpectLevel("fallen silent");
  ASSERT_EQ(LogLines::lines().size(), 1U);
  EXPECT_TRUE(LogLines::lines()[0].ends_with("the bridge was not heard for 500 ms")) << LogLines::lines()[0];
}

TEST_F(TiltOfTheJoypadTest, ABridgeThatSaysOnlyThatItIsArmedIsNotEnough) {
  SwitchOn();
  source_speaks_ = false;
  Hold(tilted_, 60);  // 1.2 s
  ExpectLevel("nobody says whose poses the robot follows");
}

TEST_F(TiltOfTheJoypadTest, EndsWithTheSensorAndWithTheJoypad) {
  SwitchOn();
  Hold(JoypadState{}, 30);
  ExpectLevel("without the sensor");
  SwitchOn();
  Spin(70);  // 1.4 s
  ExpectLevel("without the joypad");
}

TEST_F(GaitNodeTest, DoesNotStartWithABodyThatMakesNoSense) {
  gait_.reset();
  for (const auto& [name, value] : std::vector<std::pair<std::string, double>>{{"body_height_rate", 0.0},
                                                                               {"body_height_min", 0.01},
                                                                               {"body_height_max", -0.01},
                                                                               {"body_yaw_rate_deg_s", -60.0},
                                                                               {"body_yaw_max_deg", -1.0},
                                                                               {"body_tilt_rate_deg_s", 0.0},
                                                                               {"body_tilt_max_deg", -1.0}}) {
    EXPECT_THROW(GaitNode{Shipped().append_parameter_override(name, value)}, std::invalid_argument) << name;
  }
  EXPECT_ANY_THROW(GaitNode{Shipped().append_parameter_override("legs_script", "none.lua")});
}

TEST_F(GaitNodeTest, DoesNotStartWithARangeThatMakesNoSense) {
  gait_.reset();  // two nodes of one name would warn about it
  EXPECT_NO_THROW(GaitNode{Shipped()});
  const std::vector<std::pair<std::string, double>> wrong{
      {"step_length_min", 0.0},   {"step_length_min", state_.step_length + 0.001}, {"step_length_max", 0.01},
      {"step_length_max", 0.201}, {"step_length", state_.step_length_max + 0.001}, {"step_height_min", -0.01},
      {"step_height_max", 0.101}, {"step_height", state_.step_height_min - 0.001}};
  for (const auto& [name, value] : wrong) {
    EXPECT_THROW(GaitNode{Shipped().append_parameter_override(name, value)}, std::invalid_argument) << name << value;
  }
}

}  // namespace

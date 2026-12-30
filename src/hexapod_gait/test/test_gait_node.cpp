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

// What the log refuses while this exists; for one thread.
class RefusalLog {
 public:
  RefusalLog() : before_(rcutils_logging_get_output_handler()) {
    lines().clear();
    rcutils_logging_set_output_handler([](const rcutils_log_location_t* /*location*/, int /*severity*/,
                                          const char* /*name*/, rcutils_time_point_value_t /*time*/,
                                          const char* t_format, va_list* t_arguments) {
      std::array<char, 256> text{};
      vsnprintf(text.data(), text.size(), t_format, *t_arguments);
      if (const std::string line(text.data()); line.starts_with("refused")) {
        lines().push_back(line);
      }
    });
  }
  ~RefusalLog() { rcutils_logging_set_output_handler(before_); }
  RefusalLog(const RefusalLog&) = delete;
  RefusalLog& operator=(const RefusalLog&) = delete;
  RefusalLog(RefusalLog&&) = delete;
  RefusalLog& operator=(RefusalLog&&) = delete;

  static std::vector<std::string>& lines() {
    static std::vector<std::string> lines;
    return lines;
  }

 private:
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
      joypad_->publish(t_joypad);
      Spin(1);
    }
  }

  void SetUp() override {
    Spin(1);
    const auto deadline = std::chrono::steady_clock::now() + 10s;
    while ((settings_->get_subscription_count() == 0 || joypad_->get_subscription_count() == 0) &&
           std::chrono::steady_clock::now() < deadline) {
      std::this_thread::sleep_for(2ms);
    }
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

TEST_F(GaitNodeTest, RefusesAStepOutsideItsRangeAndSaysSo) {
  const GaitState before = state_;
  const RefusalLog log;
  EXPECT_EQ(Ask(Step(before.step_length_max + 0.001, 0.0)).step_length, before.step_length) << "nor clamped";
  EXPECT_EQ(Ask(Step(0.0, before.step_height_min - 0.001)).step_height, before.step_height) << "nor clamped";
  const auto said = [](const std::string& t_what) {
    return std::ranges::any_of(
        RefusalLog::lines(), [&t_what](const std::string& t_line) { return t_line.find(t_what) != std::string::npos; });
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

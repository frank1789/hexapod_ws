/**
 * @file test_messages.cpp
 * @brief Checks that the generated interfaces exist and keep their field names.
 *
 * The value of these tests is the field names: they are the contract between
 * the joypad remapper and everything that consumes it, so a rename has to break
 * something here rather than silently break a subscriber.
 *
 * @copyright Copyright (c) 2021-2026 Francesco Argentieri
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include "hexapod_msgs/msg/dashboard_status.hpp"
#include "hexapod_msgs/msg/gait_settings.hpp"
#include "hexapod_msgs/msg/gait_state.hpp"
#include "hexapod_msgs/msg/joypad_button.hpp"
#include "hexapod_msgs/msg/joypad_state.hpp"
#include "hexapod_msgs/msg/joypad_thumbstick.hpp"
#include "hexapod_msgs/msg/joypad_trigger.hpp"

TEST(JoypadButton, DefaultsAreEmpty) {
  const hexapod_msgs::msg::JoypadButton message;
  EXPECT_TRUE(message.button_name.empty());
  EXPECT_EQ(message.value, 0);
}

TEST(JoypadButton, CarriesNameAndValue) {
  hexapod_msgs::msg::JoypadButton message;
  message.button_name = "Cross";
  message.value = 1;

  EXPECT_EQ(message.button_name, "Cross");
  EXPECT_EQ(message.value, 1);
}

TEST(JoypadState, DefaultsToAnUntouchedJoypad) {
  const hexapod_msgs::msg::JoypadState message;
  EXPECT_DOUBLE_EQ(message.left_x, 0.0);
  EXPECT_DOUBLE_EQ(message.left_y, 0.0);
  EXPECT_DOUBLE_EQ(message.right_x, 0.0);
  EXPECT_DOUBLE_EQ(message.right_y, 0.0);
  EXPECT_DOUBLE_EQ(message.l2, 0.0);
  EXPECT_DOUBLE_EQ(message.r2, 0.0);
  EXPECT_FALSE(message.start);
  EXPECT_FALSE(message.playstation);
  EXPECT_FALSE(message.l3);
  EXPECT_FALSE(message.r3);
}

TEST(JoypadTrigger, CarriesNameAndTravel) {
  hexapod_msgs::msg::JoypadTrigger message;
  message.trigger_name = "L2";
  message.value = 0.5;

  EXPECT_EQ(message.trigger_name, "L2");
  EXPECT_DOUBLE_EQ(message.value, 0.5);
}

TEST(JoypadThumbstick, DefaultsAreZeroed) {
  const hexapod_msgs::msg::JoypadThumbstick message;
  EXPECT_TRUE(message.thumbstick_name.empty());
  EXPECT_DOUBLE_EQ(message.x_axis, 0.0);
  EXPECT_DOUBLE_EQ(message.y_axis, 0.0);
  EXPECT_DOUBLE_EQ(message.vector_magnitute, 0.0);
  EXPECT_DOUBLE_EQ(message.vector_angle_rad, 0.0);
  EXPECT_DOUBLE_EQ(message.vector_angle_degree, 0.0);
}

TEST(JoypadThumbstick, CarriesTheWholeVector) {
  hexapod_msgs::msg::JoypadThumbstick message;
  message.thumbstick_name = "L3";
  message.x_axis = 1.0;
  message.y_axis = 0.0;
  message.vector_magnitute = 1.0;
  message.vector_angle_rad = 0.0;
  message.vector_angle_degree = 0.0;

  EXPECT_EQ(message.thumbstick_name, "L3");
  EXPECT_DOUBLE_EQ(message.x_axis, 1.0);
  EXPECT_DOUBLE_EQ(message.vector_magnitute, 1.0);
}

TEST(GaitState, DefaultsToARobotStandingAtItsStart) {
  const hexapod_msgs::msg::GaitState message;
  EXPECT_TRUE(message.gait.empty());
  EXPECT_TRUE(message.selected.empty());
  EXPECT_FALSE(message.walking);
  EXPECT_DOUBLE_EQ(message.base_x, 0.0);
  EXPECT_DOUBLE_EQ(message.base_y, 0.0);
  EXPECT_DOUBLE_EQ(message.base_yaw, 0.0);
  EXPECT_EQ(message.foot_x.size(), 6U);
  EXPECT_EQ(message.foot_y.size(), 6U);
  EXPECT_EQ(message.foot_z.size(), 6U);
}

TEST(GaitSettings, DefaultsToChangingNothing) {
  const hexapod_msgs::msg::GaitSettings message;
  EXPECT_TRUE(message.gait.empty());
  EXPECT_DOUBLE_EQ(message.speed, 0.0);
}

TEST(DashboardStatus, CarriesAgesRatesAndTheSizeOfThePicture) {
  hexapod_msgs::msg::DashboardStatus message;
  message.joint_command_age_s = -1.0F;
  message.motion_enabled_age_s = 0.1F;
  message.servo_ready_age_s = 0.2F;
  message.gait_state_age_s = 0.3F;
  message.joypad_state_age_s = 0.4F;
  message.camera_age_s = 0.5F;
  message.joint_command_rate_hz = 20.0F;
  message.camera_rate_hz = 30.0F;
  message.camera_width = 640U;
  message.camera_height = 480U;

  EXPECT_FLOAT_EQ(message.joint_command_age_s, -1.0F);
  EXPECT_FLOAT_EQ(message.motion_enabled_age_s, 0.1F);
  EXPECT_FLOAT_EQ(message.servo_ready_age_s, 0.2F);
  EXPECT_FLOAT_EQ(message.gait_state_age_s, 0.3F);
  EXPECT_FLOAT_EQ(message.joypad_state_age_s, 0.4F);
  EXPECT_FLOAT_EQ(message.camera_age_s, 0.5F);
  EXPECT_FLOAT_EQ(message.joint_command_rate_hz, 20.0F);
  EXPECT_FLOAT_EQ(message.camera_rate_hz, 30.0F);
  EXPECT_EQ(message.camera_width, 640U);
  EXPECT_EQ(message.camera_height, 480U);
}

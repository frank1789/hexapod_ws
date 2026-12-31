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

#include "hexapod_msgs/msg/arm_ticket.hpp"
#include "hexapod_msgs/msg/dashboard_log.hpp"
#include "hexapod_msgs/msg/dashboard_obstacles.hpp"
#include "hexapod_msgs/msg/dashboard_status.hpp"
#include "hexapod_msgs/msg/gait_settings.hpp"
#include "hexapod_msgs/msg/gait_state.hpp"
#include "hexapod_msgs/msg/joypad_button.hpp"
#include "hexapod_msgs/msg/joypad_state.hpp"
#include "hexapod_msgs/msg/joypad_thumbstick.hpp"
#include "hexapod_msgs/msg/joypad_trigger.hpp"
#include "hexapod_msgs/srv/arm_with_ticket.hpp"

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
  EXPECT_FALSE(message.tilt_known) << "a level joypad is something a sensor has to say";
  EXPECT_DOUBLE_EQ(message.tilt_roll, 0.0);
  EXPECT_DOUBLE_EQ(message.tilt_pitch, 0.0);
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
  EXPECT_DOUBLE_EQ(message.step_length, 0.0);
  EXPECT_DOUBLE_EQ(message.step_height, 0.0);
  // A range that holds nothing, so that nobody takes it for one the robot gave.
  EXPECT_DOUBLE_EQ(message.step_length_max, 0.0);
  EXPECT_DOUBLE_EQ(message.step_height_max, 0.0);
  EXPECT_DOUBLE_EQ(message.base_x, 0.0);
  EXPECT_DOUBLE_EQ(message.base_y, 0.0);
  EXPECT_DOUBLE_EQ(message.base_yaw, 0.0);
  EXPECT_EQ(message.foot_x.size(), 6U);
  EXPECT_EQ(message.foot_y.size(), 6U);
  EXPECT_EQ(message.foot_z.size(), 6U);
  EXPECT_DOUBLE_EQ(message.body_x, 0.0);
  EXPECT_DOUBLE_EQ(message.body_y, 0.0);
  EXPECT_DOUBLE_EQ(message.body_z, 0.0);
  EXPECT_DOUBLE_EQ(message.body_roll, 0.0);
  EXPECT_DOUBLE_EQ(message.body_pitch, 0.0);
  EXPECT_DOUBLE_EQ(message.body_yaw, 0.0);
  EXPECT_FALSE(message.tilt_from_joypad);
  EXPECT_TRUE(message.frozen_by.empty());
}

TEST(GaitSettings, DefaultsToChangingNothing) {
  const hexapod_msgs::msg::GaitSettings message;
  EXPECT_TRUE(message.gait.empty());
  EXPECT_DOUBLE_EQ(message.speed, 0.0);
  EXPECT_DOUBLE_EQ(message.step_length, 0.0);
  EXPECT_DOUBLE_EQ(message.step_height, 0.0);
}

// What nobody filled in must not arm the robot, nor say that it did.
TEST(ArmTicket, DefaultsToNoTicketAndNotArmed) {
  const hexapod_msgs::msg::ArmTicket message;
  EXPECT_EQ(message.ticket, 0U);
  EXPECT_EQ(message.valid_ms, 0U);
  const hexapod_msgs::srv::ArmWithTicket::Request request;
  EXPECT_EQ(request.ticket, 0U);
  const hexapod_msgs::srv::ArmWithTicket::Response response;
  EXPECT_FALSE(response.success);
  EXPECT_TRUE(response.message.empty());
}

TEST(DashboardObstacles, DefaultsToNothingNear) {
  const hexapod_msgs::msg::DashboardObstacles message;
  EXPECT_EQ(message.stamp.sec, 0);
  EXPECT_EQ(message.stamp.nanosec, 0U);
  EXPECT_EQ(message.image_width, 0U);
  EXPECT_EQ(message.image_height, 0U);
  EXPECT_TRUE(message.x.empty());
  EXPECT_TRUE(message.y.empty());
  EXPECT_TRUE(message.width.empty());
  EXPECT_TRUE(message.height.empty());
  EXPECT_TRUE(message.distance_m.empty());
}

TEST(DashboardObstacles, CarriesTheCellsAndThePictureTheyLieOn) {
  hexapod_msgs::msg::DashboardObstacles message;
  message.stamp.sec = 7;
  message.stamp.nanosec = 8U;
  message.image_width = 424U;
  message.image_height = 240U;
  message.x = {159U, 212U};
  message.y = {80U, 120U};
  message.width = {53U, 54U};
  message.height = {40U, 41U};
  message.distance_m = {0.42F, 0.53F};

  EXPECT_EQ(message.stamp.sec, 7);
  EXPECT_EQ(message.stamp.nanosec, 8U);
  EXPECT_EQ(message.image_width, 424U);
  EXPECT_EQ(message.image_height, 240U);
  EXPECT_EQ(message.x.at(1), 212U);
  EXPECT_EQ(message.y.at(1), 120U);
  EXPECT_EQ(message.width.at(1), 54U);
  EXPECT_EQ(message.height.at(1), 41U);
  EXPECT_FLOAT_EQ(message.distance_m.at(1), 0.53F);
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

TEST(DashboardLog, CarriesItsLinesAsParallelLists) {
  hexapod_msgs::msg::DashboardLog message;
  message.run = "2026-12-30T14:02:00.000Z";
  message.first = 41U;
  message.stamp.resize(1);
  message.level = {30U};
  message.source = {"motion"};
  message.text = {"the robot stopped"};
  message.file = "hexapod.jsonl";
  message.problem = "no space left";

  EXPECT_EQ(message.run, "2026-12-30T14:02:00.000Z");
  EXPECT_EQ(message.first, 41U);
  EXPECT_EQ(message.stamp.at(0).sec, 0);
  EXPECT_EQ(message.level.at(0), 30U);
  EXPECT_EQ(message.source.at(0), "motion");
  EXPECT_EQ(message.text.at(0), "the robot stopped");
  EXPECT_EQ(message.file, "hexapod.jsonl");
  EXPECT_EQ(message.problem, "no space left");
}

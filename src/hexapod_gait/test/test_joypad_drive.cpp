/**
 * @file test_joypad_drive.cpp
 * @brief What the joypad asks of the walk.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>

#include "hexapod_gait/joypad_drive.h"

namespace {

using hexapod::gait::Drive;
using hexapod::gait::JoypadDrive;
using hexapod::gait::PressDetector;

constexpr double kDeadZone{0.25};
constexpr double kCurve{2.0};

TEST(JoypadDrive, EveryControlGoesItsOwnWay) {
  const JoypadDrive joypad{kDeadZone, kCurve};
  EXPECT_DOUBLE_EQ(joypad.Read({.left_y = 1.0}).ahead, 1.0);
  EXPECT_DOUBLE_EQ(joypad.Read({.left_y = -1.0}).ahead, -1.0);
  EXPECT_DOUBLE_EQ(joypad.Read({.left_x = 1.0}).turn, -1.0);  // to the right
  EXPECT_DOUBLE_EQ(joypad.Read({.left_x = -1.0}).turn, 1.0);
  EXPECT_DOUBLE_EQ(joypad.Read({.square = true}).left, 1.0);
  EXPECT_DOUBLE_EQ(joypad.Read({.circle = true}).left, -1.0);
  EXPECT_DOUBLE_EQ(joypad.Read({.square = true, .circle = true}).left, 0.0);
}

TEST(JoypadDrive, ACentredStickAsksForNothing) {
  const JoypadDrive joypad{kDeadZone, kCurve};
  const Drive drive = joypad.Read({.left_x = 0.15, .left_y = 0.19});
  EXPECT_EQ(drive.ahead, 0.0);
  EXPECT_EQ(drive.turn, 0.0);
}

TEST(JoypadDrive, LeaningFurtherIsFasterAlongTheCurve) {
  const JoypadDrive joypad{kDeadZone, kCurve};
  EXPECT_LT(joypad.Read({.left_y = 0.26}).ahead, 0.001);
  EXPECT_NEAR(joypad.Read({.left_y = 0.625}).ahead, 0.25, 1e-9);  // half way past the dead zone, squared
  EXPECT_NEAR(joypad.Read({.left_x = 1.0, .left_y = 1.0}).ahead, 0.7071, 1e-4);
}

TEST(JoypadDrive, AStickThatIsNotANumberAsksForNothing) {
  const JoypadDrive joypad{kDeadZone, kCurve};
  EXPECT_EQ(joypad.Read({.left_y = std::numeric_limits<double>::quiet_NaN()}).ahead, 0.0);
}

TEST(JoypadDrive, RefusesSettingsOutsideTheirRange) {
  EXPECT_THROW((JoypadDrive{1.0, kCurve}), std::invalid_argument);
  EXPECT_THROW((JoypadDrive{-0.1, kCurve}), std::invalid_argument);
  EXPECT_THROW((JoypadDrive{kDeadZone, 0.9}), std::invalid_argument);
  EXPECT_THROW((JoypadDrive{kDeadZone, 5.1}), std::invalid_argument);
}

TEST(PressDetector, CountsAPressOnceHoweverLongItIsHeld) {
  PressDetector button;
  EXPECT_FALSE(button.Update(false));
  EXPECT_TRUE(button.Update(true));
  EXPECT_FALSE(button.Update(true));
  EXPECT_FALSE(button.Update(false));
  EXPECT_TRUE(button.Update(true));
}

TEST(PressDetector, AButtonFirstSeenHeldWasNotPressed) {
  PressDetector button;
  EXPECT_FALSE(button.Update(true));
  button.Update(false);
  button.Forget();
  EXPECT_FALSE(button.Update(true));
}

}  // namespace

/**
 * @file test_joypad_input.cpp
 * @brief Unit tests for the joypad value remapping. No hardware and no ROS
 * graph are involved: these are pure functions of the raw axis values.
 *
 * @copyright Copyright (c) 2021-2026 Francesco Argentieri
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

#include "button_table.h"
#include "joypad_button.h"
#include "joypad_thumbstick.h"
#include "joypad_trigger.h"

namespace {

constexpr double kTolerance{1e-9};

/** @brief An arbitrary off centre stick position. */
constexpr double kRawX{-0.5};
constexpr double kRawY{0.25};

}  // namespace

// --- Button -----------------------------------------------------------------

TEST(Button, DefaultConstructedIsReleased) {
  // Joypad creates buttons through a map lookup, so the default state has to be
  // defined rather than whatever happened to be on the stack.
  const Button button;
  EXPECT_EQ(button.getValue(), 0);
  EXPECT_TRUE(button.getName().empty());
}

TEST(Button, KeepsNameAndState) {
  Button button{"Cross"};
  EXPECT_EQ(button.getName(), "Cross");
  EXPECT_EQ(button.getValue(), 0);

  button.setButton(1);
  EXPECT_EQ(button.getValue(), 1);
}

TEST(Button, StreamsItsState) {
  Button button{"Circle"};
  std::ostringstream released;
  released << button;
  EXPECT_NE(released.str().find("Circle"), std::string::npos);

  button.setButton(1);
  std::ostringstream pressed;
  pressed << button;
  EXPECT_NE(pressed.str().find("pressed"), std::string::npos);
}

// --- Trigger ----------------------------------------------------------------
// The driver reports a trigger as an axis running from 1.0 (released) to -1.0
// (fully pressed). The remap turns that into 0.0 to 1.0.

// The order in which the Linux driver of the controller lists its keys
// (JSIOCGBTNMAP), written out: a name in the wrong place has to fail here.
TEST(Button, EveryIndexOfTheControllerHasItsName) {
  const std::vector<std::string> names{"Cross", "Circle", "Triangle", "Square", "L1",          "R1",
                                       "L2",    "R2",     "Select",   "Start",  "Playstation", "L3",
                                       "R3",    "Up",     "Down",     "Left",   "Right"};
  auto buttons = makeButtons();
  ASSERT_EQ(buttons.size(), names.size());
  for (std::size_t i = 0; i < names.size(); ++i) {
    EXPECT_EQ(buttons.at(static_cast<int>(i)).getName(), names[i]) << "button " << i;
  }
}

TEST(Trigger, ReleasedAxisBecomesZero) {
  Trigger trigger{"L2"};
  trigger.setValue(1.0);
  EXPECT_NEAR(trigger.getValue(), 0.0, kTolerance);
}

TEST(Trigger, FullyPressedAxisBecomesOne) {
  Trigger trigger{"L2"};
  trigger.setValue(-1.0);
  EXPECT_NEAR(trigger.getValue(), 1.0, kTolerance);
}

TEST(Trigger, MidTravelIsHalf) {
  Trigger trigger{"R2"};
  trigger.setValue(0.0);
  EXPECT_NEAR(trigger.getValue(), 0.5, kTolerance);
  EXPECT_EQ(trigger.getName(), "R2");
}

TEST(Trigger, ConstructorNormalisesToo) {
  const Trigger trigger{"L2", -1.0};
  EXPECT_NEAR(trigger.getValue(), 1.0, kTolerance);
}

// --- ThumbStick -------------------------------------------------------------
// The driver reports the x axis positive to the left; the remap inverts it so
// that the values follow the usual Cartesian convention.

TEST(ThumbStick, NeutralStickIsZero) {
  ThumbStick stick{"L3"};
  stick.setAxes(0.0, 0.0);

  const auto [axis_x, axis_y] = stick.getAxesValues();
  EXPECT_NEAR(axis_x, 0.0, kTolerance);
  EXPECT_NEAR(axis_y, 0.0, kTolerance);
  EXPECT_NEAR(stick.getMagnitude(), 0.0, kTolerance);
}

TEST(ThumbStick, InvertsTheRawHorizontalAxis) {
  ThumbStick stick{"L3"};
  stick.setAxes(-1.0, 0.0);  // raw "full right"

  const auto [axis_x, axis_y] = stick.getAxesValues();
  EXPECT_NEAR(axis_x, 1.0, kTolerance);
  EXPECT_NEAR(axis_y, 0.0, kTolerance);
  EXPECT_NEAR(stick.getAngle(), 0.0, kTolerance);
}

TEST(ThumbStick, AReversedStickChangesTheSignOfBothAxes) {
  ThumbStick stick{"R3"};
  stick.setReversed(true);
  stick.setAxes(-1.0, 1.0);  // raw "full right" and "full up"

  const auto [axis_x, axis_y] = stick.getAxesValues();
  EXPECT_NEAR(axis_x, -1.0, kTolerance);
  EXPECT_NEAR(axis_y, -1.0, kTolerance);
}

TEST(ThumbStick, AReversedStickAtRestIsPositiveZero) {
  ThumbStick stick{"R3"};
  stick.setReversed(true);
  stick.setAxes(0.0, 0.0);

  const auto [axis_x, axis_y] = stick.getAxesValues();
  EXPECT_FALSE(std::signbit(axis_x));
  EXPECT_FALSE(std::signbit(axis_y));
}

TEST(ThumbStick, ReversingCanBeTakenBack) {
  ThumbStick stick{"R3"};
  stick.setReversed(true);
  stick.setReversed(false);
  stick.setAxes(-1.0, 1.0);

  const auto [axis_x, axis_y] = stick.getAxesValues();
  EXPECT_NEAR(axis_x, 1.0, kTolerance);
  EXPECT_NEAR(axis_y, 1.0, kTolerance);
}

TEST(ThumbStick, FullLeftPointsAtPi) {
  ThumbStick stick{"L3"};
  stick.setAxes(1.0, 0.0);  // raw "full left"

  const auto [axis_x, axis_y] = stick.getAxesValues();
  EXPECT_NEAR(axis_x, -1.0, kTolerance);
  EXPECT_NEAR(std::abs(stick.getAngle()), std::numbers::pi, kTolerance);
}

TEST(ThumbStick, FullUpPointsAtHalfPi) {
  ThumbStick stick{"L3"};
  stick.setAxes(0.0, 1.0);

  EXPECT_NEAR(stick.getAngle(), std::numbers::pi / 2.0, kTolerance);
  EXPECT_NEAR(stick.getMagnitude(), 1.0, kTolerance);
}

TEST(ThumbStick, DiagonalMagnitudeIsTheHypotenuse) {
  ThumbStick stick{"R3"};
  stick.setAxes(-1.0, 1.0);
  EXPECT_NEAR(stick.getMagnitude(), std::sqrt(2.0), kTolerance);
}

TEST(ThumbStick, NeverReportsNegativeZero) {
  // A negative zero prints as "-0.00000" and compares oddly; the remap folds it
  // to positive zero on purpose.
  ThumbStick stick{"L3"};
  stick.setAxes(-0.0, -0.0);

  const auto [axis_x, axis_y] = stick.getAxesValues();
  EXPECT_FALSE(std::signbit(axis_x));
  EXPECT_FALSE(std::signbit(axis_y));
}

TEST(ThumbStick, RawValuesAreKeptUntouched) {
  ThumbStick stick{"L3"};
  stick.setAxes(kRawX, kRawY);

  const auto [raw_x, raw_y] = stick.getRawAxesValues();
  EXPECT_NEAR(raw_x, kRawX, kTolerance);
  EXPECT_NEAR(raw_y, kRawY, kTolerance);
}

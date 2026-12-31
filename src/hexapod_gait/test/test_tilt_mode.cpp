/**
 * @file test_tilt_mode.cpp
 * @brief When the body follows the tilt of the joypad, and what ends it.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <cstddef>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "hexapod_gait/tilt_mode.h"

namespace {

using hexapod::gait::Tilt;
using hexapod::gait::TiltControls;
using hexapod::gait::TiltMode;

constexpr Tilt kHeld{.roll = 0.1, .pitch = -0.05};
const TiltControls kNothing{.tilt = kHeld};
const TiltControls kSelect{.select = true, .tilt = kHeld};

/** @brief A mode for a robot that is armed and follows the walk. */
TiltMode Ready() {
  TiltMode mode;
  mode.NoteArmed(true);
  mode.NoteFollowed(true);
  return mode;
}

/** @brief A mode a person has switched on, with Select let go again. */
TiltMode SwitchedOn() {
  TiltMode mode = Ready();
  mode.Update(kNothing);
  mode.Update(kSelect);
  mode.Update(kNothing);
  return mode;
}

TEST(TiltMode, IsOffUntilSelectIsPressed) {
  TiltMode mode = Ready();
  EXPECT_FALSE(mode.on());
  mode.Update(kNothing);
  EXPECT_FALSE(mode.on());
  EXPECT_FALSE(mode.tilt());
  EXPECT_TRUE(mode.TakeNews().empty());
}

TEST(TiltMode, EachPressSwitchesItOnce) {
  TiltMode mode = Ready();
  mode.Update(kNothing);
  for (const bool is_on : {true, false, true}) {
    for (int message = 0; message < 5; ++message) {
      mode.Update(kSelect);
      EXPECT_EQ(mode.on(), is_on) << "held, message " << message;
    }
    EXPECT_FALSE(mode.TakeNews().empty());
    EXPECT_TRUE(mode.TakeNews().empty()) << "told once";
    mode.Update(kNothing);
    EXPECT_EQ(mode.on(), is_on) << "a release switches nothing";
  }
}

TEST(TiltMode, GivesTheTiltOfTheNewestMessage) {
  auto mode = SwitchedOn();
  ASSERT_TRUE(mode.on());
  mode.Update({.tilt = Tilt{.roll = -0.2, .pitch = 0.3}});
  ASSERT_TRUE(mode.tilt());
  EXPECT_EQ(mode.tilt()->roll, -0.2);
  EXPECT_EQ(mode.tilt()->pitch, 0.3);
}

TEST(TiltMode, ASelectThatWasHeldBeforeTheJoypadWasHeardIsNoPress) {
  TiltMode mode = Ready();
  mode.Update(kSelect);
  EXPECT_FALSE(mode.on());

  auto lost = SwitchedOn();
  lost.Forget();
  EXPECT_FALSE(lost.on()) << "the joypad fell silent";
  lost.Update(kSelect);
  EXPECT_FALSE(lost.on());
  lost.Update(kNothing);
  EXPECT_FALSE(lost.on()) << "that it is heard again is no press";
}

TEST(TiltMode, WhatEndsItNeedsANewPress) {
  const std::vector<std::pair<std::string, TiltControls>> ends{
      {"Triangle", {.triangle = true, .tilt = kHeld}},
      {"Triangle with Select", {.select = true, .triangle = true, .tilt = kHeld}},
      {"PlayStation", {.playstation = true, .tilt = kHeld}},
      {"no sensor", {}},
      {"no number", {.tilt = Tilt{.roll = std::numeric_limits<double>::quiet_NaN()}}},
      {"no number either", {.tilt = Tilt{.pitch = std::numeric_limits<double>::infinity()}}}};
  for (const auto& [what, controls] : ends) {
    auto mode = SwitchedOn();
    ASSERT_TRUE(mode.on()) << what;
    static_cast<void>(mode.TakeNews());
    mode.Update(controls);
    EXPECT_FALSE(mode.on()) << what;
    EXPECT_FALSE(mode.TakeNews().empty()) << what << " is told";
    mode.Update(kNothing);
    mode.Update(kNothing);
    EXPECT_FALSE(mode.on()) << what << " is over, and it does not come back by itself";
    mode.Update(kSelect);
    EXPECT_TRUE(mode.on()) << what;
  }
}

TEST(TiltMode, DoesNotGoOnWithoutATiltAndSaysSo) {
  TiltMode mode = Ready();
  mode.Update({});
  mode.Update({.select = true});
  EXPECT_FALSE(mode.on());
  EXPECT_FALSE(mode.TakeNews().empty()) << "a press that does nothing has to be explained";
  mode.Update(kSelect);
  EXPECT_FALSE(mode.on()) << "still the same press";
}

/** @brief One of the two things the bridge says. */
using Note = void (TiltMode::*)(bool) noexcept;
const std::vector<std::pair<std::string, Note>> kNotes{{"armed", &TiltMode::NoteArmed},
                                                       {"follows the walk", &TiltMode::NoteFollowed}};

TEST(TiltMode, DoesNotGoOnBeforeTheRobotIsArmedAndFollowsTheWalk) {
  for (std::size_t missing = 0; missing < kNotes.size(); ++missing) {
    const auto& [what, note] = kNotes.at(missing);
    TiltMode mode;
    (mode.*kNotes.at(1 - missing).second)(true);
    mode.Update(kNothing);
    mode.Update(kSelect);
    EXPECT_FALSE(mode.on()) << "not " << what;
    EXPECT_FALSE(mode.TakeNews().empty()) << "a press that does nothing has to be explained";
    (mode.*note)(true);
    EXPECT_FALSE(mode.on()) << what << ": what was pressed before counts for nothing";
    mode.Update(kSelect);
    EXPECT_FALSE(mode.on()) << "nor does holding it";
    mode.Update(kNothing);
    mode.Update(kSelect);
    EXPECT_TRUE(mode.on()) << what;
  }
}

TEST(TiltMode, EndsWhenTheRobotStopsOrMayaTakesOverAndDoesNotComeBack) {
  for (const auto& [what, note] : kNotes) {
    auto mode = SwitchedOn();
    ASSERT_TRUE(mode.on());
    (mode.*note)(true);
    EXPECT_TRUE(mode.on()) << "the bridge repeats it";
    static_cast<void>(mode.TakeNews());
    (mode.*note)(false);
    EXPECT_FALSE(mode.on()) << "no longer " << what;
    EXPECT_FALSE(mode.TakeNews().empty());
    (mode.*note)(false);
    EXPECT_TRUE(mode.TakeNews().empty()) << "told once";
    (mode.*note)(true);
    mode.Update(kNothing);
    EXPECT_FALSE(mode.on()) << what << " again needs a new press";
  }
}

}  // namespace

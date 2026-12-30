/**
 * @file test_joypad_drive.cpp
 * @brief What the joypad asks of the walk.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>

#include "hexapod_gait/joypad_drive.h"

namespace {

using hexapod::gait::Drive;
using hexapod::gait::FootOffset;
using hexapod::gait::GaitEngine;
using hexapod::gait::JoypadDrive;
using hexapod::gait::kGaits;
using hexapod::gait::kLegCount;
using hexapod::gait::PressDetector;
using hexapod::gait::RestReturn;
using hexapod::gait::WalkSettings;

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

// --- Triangle: back to rest ---------------------------------------------------

constexpr double kTick{0.02};
constexpr Drive kCentred{};
constexpr Drive kPushed{.ahead = 1.0, .left = 0.0, .turn = 0.4};

/** @brief The engine as the node drives it, one joypad message to a tick. */
struct Robot {
  explicit Robot(const std::size_t t_gait = 1) { engine.Select(t_gait); }

  void Tick(const Drive& t_stick, const bool t_triangle = false, const bool t_heard = true) {
    if (t_heard) {
      rest.Update(t_triangle);
    }
    engine.Advance(rest.Apply(t_heard ? t_stick : Drive{}, t_heard, engine.walking()), kTick);
  }

  void Run(const double t_seconds, const Drive& t_stick, const bool t_triangle = false) {
    for (int tick = 0; tick < static_cast<int>(std::lround(t_seconds / kTick)); ++tick) {
      Tick(t_stick, t_triangle);
    }
  }

  [[nodiscard]] bool FeetAtRest() const {
    return std::ranges::all_of(
        engine.feet(), [](const FootOffset& t_foot) { return std::hypot(t_foot.x, t_foot.y, t_foot.z) < 1e-8; });
  }

  [[nodiscard]] bool AnyInTheAir() const {
    for (std::size_t leg = 0; leg < kLegCount; ++leg) {
      if (engine.stepping(leg)) {
        return true;
      }
    }
    return false;
  }

  GaitEngine engine{
      WalkSettings{.step_length = 0.06,
                   .step_height = 0.03,
                   .limits = {.length = {.least = 0.02, .most = 0.12}, .height = {.least = 0.01, .most = 0.05}},
                   .swing_time = 1.0,
                   .rests = {{{.x = 0.1386, .y = 0.1389},
                              {.x = 0.0, .y = 0.1718},
                              {.x = -0.1386, .y = 0.1389},
                              {.x = 0.1386, .y = -0.1389},
                              {.x = 0.0, .y = -0.1718},
                              {.x = -0.1386, .y = -0.1389}}}}};
  RestReturn rest;
};

TEST(RestReturn, APressWhileWalkingBringsEveryFootHomeThoughTheStickIsHeld) {
  for (std::size_t gait = 0; gait < kGaits.size(); ++gait) {
    Robot robot{gait};
    robot.Run(5.0, kPushed);
    ASSERT_FALSE(robot.FeetAtRest());
    robot.Tick(kPushed, true);
    robot.Run(8.0, kPushed);
    EXPECT_FALSE(robot.engine.walking()) << kGaits.at(gait).name;
    EXPECT_TRUE(robot.FeetAtRest()) << kGaits.at(gait).name;
  }
}

TEST(RestReturn, AFootInTheAirFinishesItsStepAndNothingJumps) {
  for (std::size_t gait = 0; gait < kGaits.size(); ++gait) {
    Robot robot{gait};
    robot.Run(5.0, kPushed);
    while (!robot.AnyInTheAir()) {
      robot.Tick(kPushed);
    }
    std::array<bool, kLegCount> flying{};
    for (std::size_t leg = 0; leg < kLegCount; ++leg) {
      flying.at(leg) = robot.engine.stepping(leg);
    }
    auto before = robot.engine.feet();
    robot.Tick(kPushed, true);
    for (std::size_t leg = 0; leg < kLegCount; ++leg) {
      if (flying.at(leg) && before.at(leg).z > 0.01) {
        EXPECT_TRUE(robot.engine.stepping(leg)) << "it is not put down where it is";
      }
    }
    for (int tick = 0; tick < 400; ++tick) {
      for (std::size_t leg = 0; leg < kLegCount; ++leg) {
        const FootOffset& was = before.at(leg);
        const FootOffset& now = robot.engine.feet().at(leg);
        EXPECT_LT(std::hypot(now.x - was.x, now.y - was.y, now.z - was.z), 0.012) << kGaits.at(gait).name;
      }
      before = robot.engine.feet();
      robot.Tick(kPushed);
    }
    EXPECT_TRUE(robot.FeetAtRest()) << kGaits.at(gait).name;
  }
}

TEST(RestReturn, TheCountedWayIsThatOfLettingGo) {
  Robot reset;
  Robot let_go;
  reset.Run(5.0, kPushed);
  let_go.Run(5.0, kPushed);
  ASSERT_GT(reset.engine.base().x, 0.0);
  reset.Tick(kPushed, true);
  let_go.Tick(kCentred);
  reset.Run(8.0, kPushed);
  let_go.Run(8.0, kCentred);
  EXPECT_EQ(reset.engine.base().x, let_go.engine.base().x);
  EXPECT_EQ(reset.engine.base().y, let_go.engine.base().y);
  EXPECT_EQ(reset.engine.base().yaw, let_go.engine.base().yaw);
}

TEST(RestReturn, TheSticksCommandAgainOnlyOnceReleasedAtRest) {
  Robot robot;
  robot.Run(5.0, kPushed);
  robot.Tick(kPushed, true);
  robot.Run(0.1, kCentred);  // released while the feet are still on their way
  robot.Run(8.0, kPushed);
  EXPECT_FALSE(robot.engine.walking()) << "that release was too early";
  robot.Tick(kCentred);
  robot.Run(1.0, kPushed);
  EXPECT_TRUE(robot.engine.walking());
}

TEST(RestReturn, HoldingTriangleAsksOnce) {
  Robot robot;
  robot.Run(5.0, kPushed);
  robot.Run(8.0, kPushed, true);
  ASSERT_FALSE(robot.engine.walking());
  robot.Tick(kCentred, true);
  robot.Run(3.0, kPushed, true);
  EXPECT_TRUE(robot.engine.walking()) << "still held is not pressed again";
}

TEST(RestReturn, APressAtRestDoesNothing) {
  Robot robot;
  robot.Tick(kCentred);
  robot.Tick(kCentred, true);
  EXPECT_FALSE(robot.engine.walking());
  EXPECT_EQ(robot.engine.base().x, 0.0);
  EXPECT_TRUE(robot.FeetAtRest());
  robot.Run(1.0, kPushed);
  EXPECT_TRUE(robot.engine.walking()) << "nothing is left waiting";
}

TEST(RestReturn, AJoypadThatFallsSilentHasNotReleasedTheStick) {
  Robot robot;
  robot.Run(5.0, kPushed);
  robot.Tick(kPushed, true);
  for (int tick = 0; tick < 400; ++tick) {
    robot.Tick(kCentred, false, false);
  }
  ASSERT_FALSE(robot.engine.walking());
  robot.Run(1.0, kPushed);
  EXPECT_FALSE(robot.engine.walking());
}

TEST(RestReturn, AButtonHeldWhenTheJoypadComesBackWasNotPressed) {
  Robot robot;
  robot.Run(5.0, kPushed);
  robot.rest.Forget();
  robot.Run(1.0, kPushed, true);
  EXPECT_TRUE(robot.engine.walking());
  EXPECT_FALSE(robot.FeetAtRest());
}

}  // namespace

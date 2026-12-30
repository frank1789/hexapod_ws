/**
 * @file test_body_moves.cpp
 * @brief The body follows the joypad as it does in the Maya panel, and stops where a leg cannot follow.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "hexapod_gait/body_moves.h"
#include "hexapod_gait/body_walk.h"
#include "hexapod_gait/gait_engine.h"
#include "hexapod_gait/joypad_drive.h"

namespace {

using hexapod::gait::BodyControls;
using hexapod::gait::BodyDrive;
using hexapod::gait::BodyMove;
using hexapod::gait::BodyMoves;
using hexapod::gait::BodySettings;
using hexapod::gait::BodyWalk;
using hexapod::gait::Drive;
using hexapod::gait::GaitEngine;
using hexapod::gait::JoypadDrive;
using hexapod::gait::StepSize;
using hexapod::gait::WalkSettings;

constexpr double kDegree{std::numbers::pi / 180.0};
constexpr double kTickS{0.02};
constexpr double kSame{1e-9};
constexpr StepSize kLargest{.length = 0.10, .height = 0.05};

BodySettings Settings() {
  return {.up_rate = 0.09,
          .up = {.least = -0.06, .most = 0.05},
          .yaw_rate = 60.0 * kDegree,
          .yaw_most = 15.0 * kDegree,
          .tilt_rate = 45.0 * kDegree,
          .tilt_most = 10.0 * kDegree};
}

bool Always(const BodyMove& /*t_move*/, const std::optional<StepSize>& /*t_step*/) { return true; }

BodyMoves Body() { return BodyMoves{Settings(), Always, kLargest}; }

/** @brief Hold the controls for some ticks, as the node does. */
void Hold(BodyMoves* t_body, const BodyControls& t_controls, const int t_ticks, const double t_pace = 1.0,
          const std::optional<StepSize>& t_step = std::nullopt) {
  const BodyDrive drive = JoypadDrive{0.25, 2.0}.ReadBody(t_controls);
  for (int tick = 0; tick < t_ticks; ++tick) {
    t_body->Advance(drive, t_pace, kTickS, t_step);
  }
}

void ExpectAt(const BodyMove& t_move, const BodyMove& t_expected, const std::string& t_what) {
  EXPECT_NEAR(t_move.up, t_expected.up, kSame) << t_what;
  EXPECT_NEAR(t_move.roll, t_expected.roll, kSame) << t_what;
  EXPECT_NEAR(t_move.pitch, t_expected.pitch, kSame) << t_what;
  EXPECT_NEAR(t_move.yaw, t_expected.yaw, kSame) << t_what;
}

struct Control {
  std::string name;
  BodyControls held;
  BodyMove after_a_tenth; /**< Of a second, all the way. */
  BodyMove at_the_end;
};

// In the rig: R2 is +translateY, L1 +rotateY, R3.y +rotateZ and R3.x -rotateX.
const std::vector<Control>& Controls() {
  static const std::vector<Control> kControls{
      {"R2 up", {.r2 = 1.0}, {.up = 0.009}, {.up = 0.05}},
      {"L2 down", {.l2 = 1.0}, {.up = -0.009}, {.up = -0.06}},
      {"L1 to the left", {.l1 = true}, {.yaw = 6.0 * kDegree}, {.yaw = 15.0 * kDegree}},
      {"R1 to the right", {.r1 = true}, {.yaw = -6.0 * kDegree}, {.yaw = -15.0 * kDegree}},
      {"R3 y, front up", {.right_y = 1.0}, {.pitch = -4.5 * kDegree}, {.pitch = -10.0 * kDegree}},
      {"R3 -y, front down", {.right_y = -1.0}, {.pitch = 4.5 * kDegree}, {.pitch = 10.0 * kDegree}},
      {"R3 x, right side up", {.right_x = 1.0}, {.roll = -4.5 * kDegree}, {.roll = -10.0 * kDegree}},
      {"R3 -x, left side up", {.right_x = -1.0}, {.roll = 4.5 * kDegree}, {.roll = 10.0 * kDegree}}};
  return kControls;
}

TEST(BodyMoves, EachControlMovesItsOwnAxisItsOwnWay) {
  for (const auto& control : Controls()) {
    auto body = Body();
    Hold(&body, control.held, 5);
    ExpectAt(body.move(), control.after_a_tenth, control.name);
  }
}

TEST(BodyMoves, LettingGoKeepsThePlace) {
  for (const auto& control : Controls()) {
    auto body = Body();
    Hold(&body, control.held, 5);
    Hold(&body, {}, 100);
    ExpectAt(body.move(), control.after_a_tenth, control.name);
  }
}

TEST(BodyMoves, EachMoveEndsAtItsLimit) {
  for (const auto& control : Controls()) {
    auto body = Body();
    Hold(&body, control.held, 200);
    ExpectAt(body.move(), control.at_the_end, control.name);
    EXPECT_FALSE(body.held()) << control.name << ": a limit is no leg out of reach";
  }
}

TEST(BodyMoves, SelectAndTriangleRecentreAtOnceWhateverIsHeld) {
  for (const bool select : {true, false}) {
    auto body = Body();
    const BodyControls all{.right_x = 0.7, .right_y = 0.7, .r2 = 1.0, .l1 = true};
    Hold(&body, all, 10);
    ASSERT_GT(body.move().up, 0.0);
    ASSERT_GT(body.move().yaw, 0.0);
    ASSERT_LT(body.move().pitch, 0.0);
    ASSERT_LT(body.move().roll, 0.0);
    auto recentring = all;
    recentring.select = select;
    recentring.triangle = !select;
    Hold(&body, recentring, 1);
    ExpectAt(body.move(), {}, select ? "Select" : "Triangle");
    Hold(&body, recentring, 20);
    ExpectAt(body.move(), {}, "still held");
    Hold(&body, all, 1);
    EXPECT_GT(body.move().up, 0.0) << "what is still held counts again, as in the panel";
  }
}

TEST(BodyMoves, TheStickHasTheDeadZoneAndTheCurveOfThePanel) {
  auto body = Body();
  Hold(&body, {.right_x = 0.17, .right_y = 0.17}, 50);
  ExpectAt(body.move(), {}, "inside the dead zone");
  Hold(&body, {.right_y = 0.625}, 5);  // half way past the dead zone, squared
  ExpectAt(body.move(), {.pitch = -4.5 * kDegree * 0.25}, "half way");
}

TEST(BodyMoves, ATriggerCountsEvenly) {
  auto body = Body();
  Hold(&body, {.r2 = 0.1}, 5);
  EXPECT_NEAR(body.move().up, 0.0009, kSame) << "no dead zone and no curve";
  Hold(&body, {.l2 = 0.5, .r2 = 0.5}, 5);
  EXPECT_NEAR(body.move().up, 0.0009, kSame) << "both cancel out";
}

TEST(BodyMoves, ThePaceOfTheStepsIsAlsoThatOfTheBody) {
  auto body = Body();
  Hold(&body, {.r2 = 1.0}, 5, 0.5);
  EXPECT_NEAR(body.move().up, 0.0045, kSame);
}

TEST(BodyMoves, AStallIsNoJump) {
  auto body = Body();
  body.Advance({.up = 1.0}, 1.0, 5.0, std::nullopt);
  EXPECT_NEAR(body.move().up, 0.009, kSame);
  body.Advance({.up = 1.0}, 1.0, -5.0, std::nullopt);
  body.Advance({.up = 1.0}, 1.0, std::numeric_limits<double>::quiet_NaN(), std::nullopt);
  EXPECT_NEAR(body.move().up, 0.009, kSame);
}

TEST(BodyMoves, AControlThatIsNoNumberMovesNothing) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  auto body = Body();
  Hold(&body, {.right_x = nan, .right_y = nan, .l2 = nan, .r2 = nan}, 5);
  ExpectAt(body.move(), {}, "no number");
  Hold(&body, {.r2 = 50.0}, 5);
  EXPECT_NEAR(body.move().up, 0.009, kSame) << "more than all the way is all the way";
}

TEST(BodyMoves, AMoveALegCannotFollowIsLeftOutWhole) {
  BodyMoves body{Settings(), [](const BodyMove& t_move, const auto& /*t_step*/) { return t_move.up <= 0.0201; },
                 kLargest};
  Hold(&body, {.r2 = 1.0}, 100);
  EXPECT_LE(body.move().up, 0.0201);
  EXPECT_GT(body.move().up, 0.018) << "it stops before the end, not long before";
  EXPECT_TRUE(body.held());
  const BodyMove before = body.move();
  Hold(&body, {.r2 = 1.0, .l1 = true}, 10);
  ExpectAt(body.move(), before, "the other moves wait as well, as in the panel");
  Hold(&body, {.l1 = true}, 5);
  EXPECT_NEAR(body.move().yaw, 6.0 * kDegree, kSame) << "alone it is free";
  EXPECT_FALSE(body.held());
  Hold(&body, {.l2 = 1.0}, 5);
  EXPECT_LT(body.move().up, before.up) << "and so is the way back";
}

// Up to 4 cm standing; walking the less, the higher and the longer the step: 2.5 cm and 1 cm in the tests below.
bool Stepwise(const BodyMove& t_move, const std::optional<StepSize>& t_step) {
  return t_move.up <= 0.0401 - (t_step ? (0.1 * t_step->length) + (0.4 * t_step->height) : 0.0);
}

TEST(BodyMoves, WalkingItStaysWhereTheStepReaches) {
  constexpr StepSize kSmall{.length = 0.03, .height = 0.03};
  BodyMoves body{Settings(), Stepwise, kLargest};
  Hold(&body, {.r2 = 1.0}, 100, 1.0, kLargest);
  EXPECT_NEAR(body.move().up, 0.01, 0.002);
  EXPECT_TRUE(body.LetsWalk(kLargest));
  Hold(&body, {.r2 = 1.0}, 100, 1.0, kSmall);
  EXPECT_NEAR(body.move().up, 0.025, 0.002) << "with a smaller step it goes further";
  EXPECT_FALSE(body.LetsWalk(kLargest));
  EXPECT_TRUE(body.LetsWalk(kSmall));
  Hold(&body, {.r2 = 1.0}, 100);
  EXPECT_NEAR(body.move().up, 0.04, 0.002) << "and standing further still";
  EXPECT_FALSE(body.LetsWalk(kSmall));
  Hold(&body, {.select = true}, 1);
  EXPECT_TRUE(body.LetsWalk(kLargest));
}

// --- the walk and the body together -------------------------------------------

/** @brief A walk with a small step over a body that @ref Stepwise limits. */
BodyWalk Walk(const double t_length = 0.03, const double t_height = 0.03) {
  WalkSettings settings{.step_length = t_length,
                        .step_height = t_height,
                        .limits = {.length = {.least = 0.02, .most = 0.10}, .height = {.least = 0.02, .most = 0.05}},
                        .swing_time = 0.3333};
  settings.rests = {{{.x = 0.1, .y = 0.1},
                     {.x = 0.0, .y = 0.15},
                     {.x = -0.1, .y = 0.1},
                     {.x = 0.1, .y = -0.1},
                     {.x = 0.0, .y = -0.15},
                     {.x = -0.1, .y = -0.1}}};
  return BodyWalk{GaitEngine{settings}, BodyMoves{Settings(), Stepwise, kLargest}};
}

void Go(BodyWalk* t_walk, const Drive& t_drive, const BodyDrive& t_body, const int t_ticks) {
  for (int tick = 0; tick < t_ticks; ++tick) {
    t_walk->Advance(t_drive, t_body, kTickS);
  }
}

constexpr Drive kAhead{.ahead = 1.0};

TEST(BodyWalk, WalksUnderABodyThatOnlyTheLargestStepWouldNotReach) {
  auto walk = Walk();
  Go(&walk, {}, {.up = 1.0}, 12);
  ASSERT_GT(walk.body().move().up, 0.02);
  ASSERT_FALSE(walk.body().LetsWalk(kLargest));
  Go(&walk, kAhead, {}, 5);
  EXPECT_TRUE(walk.engine().walking());
  EXPECT_FALSE(walk.walk_waits());
}

TEST(BodyWalk, SaysThatTheWalkWaitsAndBeginsOnceTheBodyIsBack) {
  auto walk = Walk();
  Go(&walk, {}, {.up = 1.0}, 100);
  EXPECT_FALSE(walk.walk_waits()) << "nobody asked for a walk";
  Go(&walk, kAhead, {}, 50);
  EXPECT_FALSE(walk.engine().walking());
  EXPECT_TRUE(walk.walk_waits());
  Go(&walk, {}, {}, 1);
  EXPECT_FALSE(walk.walk_waits()) << "let go";
  // The direction is held all the time: the person need not let go of it first.
  Go(&walk, kAhead, {.up = -1.0}, 5);
  EXPECT_TRUE(walk.walk_waits()) << "still too far";
  Go(&walk, kAhead, {.up = -1.0}, 10);
  EXPECT_TRUE(walk.engine().walking());
  EXPECT_FALSE(walk.walk_waits());
}

TEST(BodyWalk, ALargerStepWaitsForTheBodyAndTheWalkGoesOnWithTheOldOne) {
  for (const bool length : {true, false}) {
    auto walk = Walk();
    Go(&walk, kAhead, {.up = 1.0}, 100);
    ASSERT_NEAR(walk.body().move().up, 0.025, 0.002);
    length ? walk.SetStepLength(0.10) : walk.SetStepHeight(0.05);
    Go(&walk, kAhead, {}, 100);
    EXPECT_TRUE(walk.step_waits());
    EXPECT_TRUE(walk.engine().walking());
    EXPECT_EQ(walk.engine().step_in_use().length, 0.03);
    EXPECT_EQ(walk.engine().step_in_use().height, 0.03);
    Go(&walk, kAhead, {.recentre = true}, 1);
    Go(&walk, kAhead, {}, 100);
    EXPECT_FALSE(walk.step_waits());
    EXPECT_EQ(length ? walk.engine().step_length() : walk.engine().step_height(), length ? 0.10 : 0.05);
  }
}

TEST(BodyWalk, StandingALargerStepWaitsTooSoThatItNeverKeepsAWalkFromBeginning) {
  auto walk = Walk();
  Go(&walk, {}, {.up = 1.0}, 12);
  walk.SetStepLength(0.10);
  EXPECT_TRUE(walk.step_waits());
  EXPECT_EQ(walk.engine().step_length(), 0.03);
  Go(&walk, kAhead, {}, 5);
  EXPECT_TRUE(walk.engine().walking());
}

TEST(BodyWalk, ASmallerStepNeverWaitsAndTakesThePlaceOfTheOneThatDoes) {
  auto walk = Walk();
  Go(&walk, {}, {.up = 1.0}, 100);
  walk.SetStepLength(0.10);
  walk.SetStepHeight(0.05);
  ASSERT_TRUE(walk.step_waits());
  walk.SetStepLength(0.02);
  walk.SetStepHeight(0.02);
  EXPECT_FALSE(walk.step_waits());
  EXPECT_EQ(walk.engine().step_length(), 0.02);
  EXPECT_EQ(walk.engine().step_height(), 0.02);
  EXPECT_THROW(walk.SetStepLength(0.11), std::invalid_argument);
  EXPECT_THROW(walk.SetStepHeight(std::numeric_limits<double>::quiet_NaN()), std::invalid_argument);
  EXPECT_FALSE(walk.step_waits()) << "one that is refused waits for nothing";
}

TEST(BodyWalk, TheBodyWaitsUntilNoFootIsLeftWithTheOldStep) {
  auto walk = Walk(0.10, 0.05);
  Go(&walk, kAhead, {.up = 1.0}, 100);
  const double before = walk.body().move().up;
  walk.SetStepLength(0.03);
  walk.SetStepHeight(0.03);
  Go(&walk, kAhead, {.up = 1.0}, 1);
  EXPECT_EQ(walk.body().move().up, before) << "a foot is still in the air with the old one";
  EXPECT_EQ(walk.engine().step_in_use().length, 0.10);
  EXPECT_EQ(walk.engine().step_in_use().height, 0.05);
  Go(&walk, kAhead, {.up = 1.0}, 300);
  EXPECT_NEAR(walk.body().move().up, 0.025, 0.002);
  EXPECT_EQ(walk.engine().step_in_use().length, 0.03);
  EXPECT_EQ(walk.engine().step_in_use().height, 0.03);
}

TEST(BodyMoves, RefusesSettingsThatMakeNoSense) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  const auto with = [](const auto& t_change) {
    auto settings = Settings();
    t_change(&settings);
    return settings;
  };
  EXPECT_NO_THROW((BodyMoves{Settings(), Always, kLargest}));
  for (const auto& wrong :
       {with([](BodySettings* t_s) { t_s->up_rate = 0.0; }), with([](BodySettings* t_s) { t_s->yaw_rate = -1.0; }),
        with([nan](BodySettings* t_s) { t_s->tilt_rate = nan; }), with([](BodySettings* t_s) { t_s->up.least = 0.01; }),
        with([](BodySettings* t_s) { t_s->up.most = -0.01; }), with([nan](BodySettings* t_s) { t_s->up.most = nan; }),
        with([](BodySettings* t_s) { t_s->yaw_most = -0.1; }),
        with([](BodySettings* t_s) { t_s->tilt_most = std::numeric_limits<double>::infinity(); })}) {
    EXPECT_THROW((BodyMoves{wrong, Always, kLargest}), std::invalid_argument);
  }
  EXPECT_THROW((BodyMoves{Settings(), {}, kLargest}), std::invalid_argument);
  EXPECT_THROW(
      (BodyMoves{Settings(), [](const BodyMove&, const std::optional<StepSize>& t_step) { return !t_step; }, kLargest}),
      std::invalid_argument)
      << "a step that does not reach with the body at rest";
}

}  // namespace

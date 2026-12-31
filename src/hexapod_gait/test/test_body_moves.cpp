/**
 * @file test_body_moves.cpp
 * @brief The body follows the joypad as it does in the Maya panel, and stops where a leg cannot follow.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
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
using hexapod::gait::FootOffset;
using hexapod::gait::FootPlaces;
using hexapod::gait::GaitEngine;
using hexapod::gait::JoypadDrive;
using hexapod::gait::Tilt;
using hexapod::gait::WalkSettings;

constexpr double kDegree{std::numbers::pi / 180.0};
constexpr double kTickS{0.02};
constexpr double kSame{1e-9};

BodySettings Settings() {
  return {.shift_rate = 0.12,
          .shift_most = 0.03,
          .up_rate = 0.09,
          .up = {.least = -0.06, .most = 0.05},
          .yaw_rate = 60.0 * kDegree,
          .yaw_most = 15.0 * kDegree,
          .tilt_rate = 45.0 * kDegree,
          .tilt_most = 10.0 * kDegree};
}

/** @brief Which leg is out of reach, or none. */
using Out = std::optional<std::size_t>;

Out Never(const BodyMove& /*t_move*/, const FootPlaces& /*t_feet*/) { return std::nullopt; }

BodyMoves Body() { return BodyMoves{Settings(), Never}; }

/** @brief Hold the controls for some ticks, as the node does. */
void Hold(BodyMoves* t_body, const BodyControls& t_controls, const int t_ticks, const double t_pace = 1.0) {
  const BodyDrive drive = JoypadDrive{0.25, 2.0}.ReadBody(t_controls);
  for (int tick = 0; tick < t_ticks; ++tick) {
    t_body->Advance(drive, t_pace, kTickS, {});
  }
}

void ExpectAt(const BodyMove& t_move, const BodyMove& t_expected, const std::string& t_what) {
  EXPECT_NEAR(t_move.ahead, t_expected.ahead, kSame) << t_what;
  EXPECT_NEAR(t_move.left, t_expected.left, kSame) << t_what;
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

// In the rig: Up is +translateX, Right +translateZ, R2 +translateY, L1 +rotateY, R3.y +rotateZ and R3.x -rotateX.
const std::vector<Control>& Controls() {
  static const std::vector<Control> kControls{
      {"up arrow, ahead", {.arrow_up = true}, {.ahead = 0.012}, {.ahead = 0.03}},
      {"down arrow, back", {.arrow_down = true}, {.ahead = -0.012}, {.ahead = -0.03}},
      {"left arrow, to the left", {.arrow_left = true}, {.left = 0.012}, {.left = 0.03}},
      {"right arrow, to the right", {.arrow_right = true}, {.left = -0.012}, {.left = -0.03}},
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
    EXPECT_FALSE(body.held_by()) << control.name << ": a limit is no leg out of reach";
  }
}

TEST(BodyMoves, TriangleRecentresAtOnceWhateverIsHeld) {
  auto body = Body();
  const BodyControls all{.right_x = 0.7, .right_y = 0.7, .r2 = 1.0, .l1 = true, .arrow_up = true, .arrow_right = true};
  Hold(&body, all, 10);
  ASSERT_GT(body.move().ahead, 0.0);
  ASSERT_LT(body.move().left, 0.0);
  ASSERT_GT(body.move().up, 0.0);
  ASSERT_GT(body.move().yaw, 0.0);
  ASSERT_LT(body.move().pitch, 0.0);
  ASSERT_LT(body.move().roll, 0.0);
  auto recentring = all;
  recentring.triangle = true;
  Hold(&body, recentring, 1);
  ExpectAt(body.move(), {}, "Triangle");
  Hold(&body, recentring, 20);
  ExpectAt(body.move(), {}, "still held");
  Hold(&body, all, 1);
  EXPECT_GT(body.move().up, 0.0) << "what is still held counts again, as in the panel";
}

// --- the tilt of the joypad --------------------------------------------------

/** @brief The most a tilt may change in a tick, at speed 1. */
constexpr double kTiltOfATick{45.0 * kDegree * kTickS};

/** @brief Follow a tilt for some ticks, and expect no jump in any of them. */
void Lean(BodyMoves* t_body, const BodyDrive& t_drive, const int t_ticks, const double t_pace = 1.0) {
  for (int tick = 0; tick < t_ticks; ++tick) {
    const BodyMove before = t_body->move();
    t_body->Advance(t_drive, t_pace, kTickS, {});
    EXPECT_LE(std::abs(t_body->move().roll - before.roll), (t_pace * kTiltOfATick) + kSame) << "tick " << tick;
    EXPECT_LE(std::abs(t_body->move().pitch - before.pitch), (t_pace * kTiltOfATick) + kSame) << "tick " << tick;
  }
}

TEST(BodyMoves, ATiltIsApproachedAtTheSpeedOfTheTilts) {
  for (const double way : {1.0, -1.0}) {
    auto body = Body();
    const BodyDrive drive{.lean = Tilt{.roll = way * 9.0 * kDegree, .pitch = way * -4.5 * kDegree}};
    Lean(&body, drive, 5);
    ExpectAt(body.move(), {.roll = way * 4.5 * kDegree, .pitch = way * -4.5 * kDegree}, "after a tenth of a second");
    Lean(&body, drive, 5);
    ExpectAt(body.move(), {.roll = way * 9.0 * kDegree, .pitch = way * -4.5 * kDegree}, "there");
    Lean(&body, drive, 50);
    ExpectAt(body.move(), {.roll = way * 9.0 * kDegree, .pitch = way * -4.5 * kDegree}, "and it stays there");
  }
  auto slow = Body();
  Lean(&slow, {.lean = Tilt{.roll = 1.0}}, 5, 0.5);
  EXPECT_NEAR(slow.move().roll, 2.25 * kDegree, kSame) << "the pace counts as for R3";
}

TEST(BodyMoves, ATiltEndsAtTheLimitsOfR3) {
  auto body = Body();
  Lean(&body, {.lean = Tilt{.roll = 1.2, .pitch = -1.5}}, 100);
  ExpectAt(body.move(), {.roll = 10.0 * kDegree, .pitch = -10.0 * kDegree}, "at the limits");
  EXPECT_FALSE(body.held_by()) << "a limit is no leg out of reach";
}

TEST(BodyMoves, ALevelJoypadIsALevelBodyWhateverR3HadSet) {
  auto body = Body();
  Hold(&body, {.right_x = 1.0}, 5);
  Lean(&body, {.lean = Tilt{}}, 20);
  ExpectAt(body.move(), {}, "level");
}

TEST(BodyMoves, WithoutATiltTheBodyGoesBackToWhatR3HadSet) {
  auto body = Body();
  Hold(&body, {.right_x = -1.0}, 5);
  Hold(&body, {.right_y = 1.0}, 3);
  const BodyMove before = body.move();
  ExpectAt(before, {.roll = 4.5 * kDegree, .pitch = -2.7 * kDegree}, "what R3 set");
  Lean(&body, {.lean = Tilt{.roll = -8.0 * kDegree, .pitch = 8.0 * kDegree}}, 50);
  ExpectAt(body.move(), {.roll = -8.0 * kDegree, .pitch = 8.0 * kDegree}, "following");
  Lean(&body, {}, 5);
  ExpectAt(body.move(), {.roll = -3.5 * kDegree, .pitch = 3.5 * kDegree}, "on the way back");
  Lean(&body, {}, 50);
  ExpectAt(body.move(), before, "back");
}

TEST(BodyMoves, SwitchedOnAgainOnTheWayBackItStillKnowsWhatR3HadSet) {
  auto body = Body();
  Hold(&body, {.right_x = -1.0}, 5);
  const BodyMove before = body.move();
  Lean(&body, {.lean = Tilt{.roll = -8.0 * kDegree}}, 50);
  Lean(&body, {}, 3);
  Lean(&body, {.lean = Tilt{.roll = -9.0 * kDegree}}, 50);
  Lean(&body, {}, 50);
  ExpectAt(body.move(), before, "back");
}

TEST(BodyMoves, R3CountsForNothingWhileATiltIsFollowed) {
  auto body = Body();
  const Tilt tilt{.roll = 3.0 * kDegree};
  Lean(&body, {.lean = tilt}, 20);
  Lean(&body, {.roll = 1.0, .pitch = 1.0, .lean = tilt}, 20);
  ExpectAt(body.move(), {.roll = 3.0 * kDegree}, "pushed");
  Lean(&body, {.roll = 1.0, .pitch = -1.0, .lean = Tilt{.roll = 9.0 * kDegree}}, 5);
  ExpectAt(body.move(), {.roll = 7.5 * kDegree}, "it does not make the body faster either");
  Lean(&body, {}, 50);
  ExpectAt(body.move(), {}, "nor afterwards");
}

TEST(BodyMoves, R3TakesOverOnTheWayBack) {
  auto body = Body();
  Lean(&body, {.lean = Tilt{.roll = 8.0 * kDegree}}, 50);
  Lean(&body, {}, 2);
  const double roll = body.move().roll;
  Lean(&body, {.pitch = 1.0}, 1);
  EXPECT_NEAR(body.move().roll, roll, kSame);
  EXPECT_NEAR(body.move().pitch, kTiltOfATick, kSame);
  Lean(&body, {}, 50);
  EXPECT_NEAR(body.move().roll, roll, kSame) << "it stays where the person put it";
}

TEST(BodyMoves, TheOtherMovesGoOnBesideATilt) {
  auto body = Body();
  Lean(&body, {.ahead = 1.0, .left = -1.0, .up = 1.0, .yaw = -1.0, .lean = Tilt{.pitch = 0.05}}, 5);
  ExpectAt(body.move(), {.ahead = 0.012, .left = -0.012, .up = 0.009, .pitch = 0.05, .yaw = -6.0 * kDegree},
           "all of them");
  Lean(&body, {}, 50);
  ExpectAt(body.move(), {.ahead = 0.012, .left = -0.012, .up = 0.009, .yaw = -6.0 * kDegree},
           "only the tilt goes back");
}

TEST(BodyMoves, TriangleForgetsWhatR3HadSet) {
  auto body = Body();
  Hold(&body, {.right_x = -1.0}, 5);
  Lean(&body, {.lean = Tilt{.roll = -8.0 * kDegree}}, 50);
  body.Advance({.recentre = true}, 1.0, kTickS, {});
  ExpectAt(body.move(), {}, "at once, as ever");
  Lean(&body, {}, 50);
  ExpectAt(body.move(), {}, "and it does not lean again by itself");
}

TEST(BodyMoves, ATiltThatALegCannotFollowHoldsUpNothingElse) {
  // Tilted to a side the legs are too short higher up.
  BodyMoves body{Settings(), [](const BodyMove& t_move, const auto& /*t_feet*/) {
                   return t_move.up + (0.2 * std::abs(t_move.roll)) <= 0.0201 ? Out{} : Out{2};
                 }};
  Hold(&body, {.r2 = 1.0}, 5);
  const BodyDrive leaning{.lean = Tilt{.roll = 1.0, .pitch = 1.0}};
  Lean(&body, leaning, 100);
  EXPECT_EQ(body.held_by(), 2U);
  const double roll = body.move().roll;
  EXPECT_GT(roll, 1.0 * kDegree);
  EXPECT_LT(roll, 5.0 * kDegree);
  EXPECT_NEAR(body.move().pitch, 10.0 * kDegree, kSame) << "the other tilt has a pose";
  auto lowering = leaning;
  lowering.up = -1.0;
  Lean(&body, lowering, 20);
  EXPECT_LT(body.move().up, 0.0) << "nobody can let go of a tilt, so L2 has to work beside it";
  EXPECT_GT(body.move().roll, roll) << "and the tilt follows as far as it now can";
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

TEST(BodyMoves, OppositeArrowsCancelAndTwoThatDoNotGoAslant) {
  auto body = Body();
  Hold(&body, {.arrow_up = true, .arrow_down = true, .arrow_left = true, .arrow_right = true}, 5);
  ExpectAt(body.move(), {}, "all four");
  Hold(&body, {.arrow_up = true, .arrow_left = true, .arrow_right = true}, 5);
  ExpectAt(body.move(), {.ahead = 0.012}, "left against right, and ahead goes on");
  Hold(&body, {.arrow_down = true, .arrow_left = true}, 5);
  ExpectAt(body.move(), {.left = 0.012}, "each axis at its own full speed, as in the panel");
}

TEST(BodyMoves, AnArrowALegCannotFollowIsRefusedAndTheOtherAxisIsFree) {
  BodyMoves body{Settings(), [](const BodyMove& t_move, const auto& /*t_feet*/) {
                   return t_move.ahead <= 0.0101 ? Out{} : Out{2};
                 }};
  Hold(&body, {.arrow_up = true}, 50);
  const BodyMove stopped = body.move();
  EXPECT_NEAR(stopped.ahead, 0.0096, kSame) << "the last whole tick within reach";
  EXPECT_EQ(body.held_by(), 2U);
  Hold(&body, {.arrow_up = true, .arrow_right = true}, 5);
  ExpectAt(body.move(), stopped, "held together they are one move, left out whole as in the panel");
  Hold(&body, {.arrow_right = true}, 5);
  ExpectAt(body.move(), {.ahead = 0.0096, .left = -0.012}, "to the side it still goes");
  EXPECT_FALSE(body.held_by());
  Hold(&body, {.arrow_down = true}, 2);
  EXPECT_NEAR(body.move().ahead, 0.0048, kSame) << "and back";
}

TEST(BodyMoves, YieldingTakesAPushedBodyBackAtItsOwnSpeed) {
  auto body = Body();
  Hold(&body, {.arrow_up = true, .arrow_right = true}, 10);
  ExpectAt(body.move(), {.ahead = 0.024, .left = -0.024}, "pushed");
  body.Yield(1.0, kTickS, {});
  ExpectAt(body.move(), {.ahead = 0.0216, .left = -0.0216}, "a tick of the arrows");
  for (int tick = 0; tick < 20; ++tick) {
    body.Yield(1.0, kTickS, {});
  }
  ExpectAt(body.move(), {}, "at its rest and not past it");
}

TEST(BodyMoves, ThePaceOfTheStepsIsAlsoThatOfTheBody) {
  auto body = Body();
  Hold(&body, {.r2 = 1.0, .arrow_up = true}, 5, 0.5);
  EXPECT_NEAR(body.move().ahead, 0.006, kSame);
  EXPECT_NEAR(body.move().up, 0.0045, kSame);
}

TEST(BodyMoves, AStallIsNoJump) {
  auto body = Body();
  body.Advance({.up = 1.0}, 1.0, 5.0, {});
  EXPECT_NEAR(body.move().up, 0.009, kSame);
  body.Advance({.up = 1.0}, 1.0, -5.0, {});
  body.Advance({.up = 1.0}, 1.0, std::numeric_limits<double>::quiet_NaN(), {});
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
  BodyMoves body{Settings(),
                 [](const BodyMove& t_move, const auto& /*t_feet*/) { return t_move.up <= 0.0201 ? Out{} : Out{4}; }};
  Hold(&body, {.r2 = 1.0}, 100);
  EXPECT_LE(body.move().up, 0.0201);
  EXPECT_GT(body.move().up, 0.018) << "it stops before the end, not long before";
  EXPECT_EQ(body.held_by(), 4U);
  const BodyMove before = body.move();
  Hold(&body, {.r2 = 1.0, .l1 = true}, 10);
  ExpectAt(body.move(), before, "the other moves wait as well, as in the panel");
  Hold(&body, {.l1 = true}, 5);
  EXPECT_NEAR(body.move().yaw, 6.0 * kDegree, kSame) << "alone it is free";
  EXPECT_FALSE(body.held_by());
  Hold(&body, {.l2 = 1.0}, 5);
  EXPECT_LT(body.move().up, before.up) << "and so is the way back";
}

TEST(BodyMoves, TheWayToTheRestIsNeverRefused) {
  // A place within reach further out than one that is not: the joints of a leg make such pockets.
  bool pocket = false;
  BodyMoves body{Settings(), [&pocket](const BodyMove& t_move, const auto& /*t_feet*/) {
                   return pocket && t_move.up > 0.01 ? Out{0} : Out{};
                 }};
  Hold(&body, {.r2 = 1.0, .l1 = true}, 10);
  ASSERT_NEAR(body.move().up, 0.018, kSame);
  pocket = true;
  Hold(&body, {.r2 = 1.0}, 1);
  EXPECT_NEAR(body.move().up, 0.018, kSame) << "further out it does not go";
  EXPECT_EQ(body.held_by(), 0U);
  const double yaw = body.move().yaw;
  Hold(&body, {.l2 = 1.0}, 1);
  EXPECT_FALSE(body.held_by());
  EXPECT_LE(body.move().up, 0.01);
  EXPECT_GT(body.move().up, 0.0095) << "past the pocket and no further";
  EXPECT_LT(body.move().yaw, yaw) << "closer in every direction";
  EXPECT_GT(body.move().yaw, yaw / 2.0);
  Hold(&body, {.l2 = 1.0}, 1);
  EXPECT_NEAR(body.move().up, 0.008, 0.0005) << "and on from there as ever";
}

// --- the walk and the body together -------------------------------------------

/** @brief Steps of 3 by 3 cm. */
WalkSettings ASmallWalk() {
  WalkSettings settings{.step_length = 0.03,
                        .step_height = 0.03,
                        .limits = {.length = {.least = 0.02, .most = 0.10}, .height = {.least = 0.02, .most = 0.05}},
                        .swing_time = 0.3333};
  settings.rests = {{{.x = 0.1, .y = 0.1},
                     {.x = 0.0, .y = 0.15},
                     {.x = -0.1, .y = 0.1},
                     {.x = 0.1, .y = -0.1},
                     {.x = 0.0, .y = -0.15},
                     {.x = -0.1, .y = -0.1}}};
  return settings;
}

constexpr double kReach{0.03};

/**
 * @brief Legs that a body raised makes short: they do not reach far out on the ground, and do in the air.
 *
 * With the body at rest they reach everything, as those of the robot do.
 */
Out Short(const BodyMove& t_move, const FootPlaces& t_feet) {
  const FootPlaces rests = GaitEngine{ASmallWalk()}.FeetInBase();
  for (std::size_t leg = 0; leg < t_feet.size(); ++leg) {
    const FootOffset& foot = t_feet.at(leg);
    const double out = std::hypot(foot.x - rests.at(leg).x, foot.y - rests.at(leg).y);
    if (t_move.up - foot.z > kReach - (0.4 * out)) {
      return leg;
    }
  }
  return std::nullopt;
}

BodyWalk Walk() { return BodyWalk{GaitEngine{ASmallWalk()}, BodyMoves{Settings(), Short}}; }

void Go(BodyWalk* t_walk, const Drive& t_drive, const BodyDrive& t_body, const int t_ticks) {
  for (int tick = 0; tick < t_ticks; ++tick) {
    t_walk->Advance(t_drive, t_body, kTickS);
  }
}

constexpr Drive kAhead{.ahead = 1.0};

/** @brief A walk that froze under a body lifted by 2.5 cm, with a foot in the air. */
BodyWalk Frozen() {
  auto walk = Walk();
  Go(&walk, {}, {.up = 1.0}, 14);
  for (int tick = 0; tick < 200 && !walk.frozen_by(); ++tick) {
    Go(&walk, kAhead, {}, 1);
  }
  return walk;
}

bool AnyFootInTheAir(const BodyWalk& t_walk) {
  return std::ranges::any_of(t_walk.engine().feet(), [](const FootOffset& t_foot) { return t_foot.z > 0.0; });
}

/** @brief How far the foot that went furthest is from where it was. */
double Furthest(const FootPlaces& t_before, const FootPlaces& t_after) {
  double furthest = 0.0;
  for (std::size_t leg = 0; leg < t_before.size(); ++leg) {
    const auto& [x, y, z] = t_before.at(leg);
    furthest = std::max(furthest, std::hypot(t_after.at(leg).x - x, t_after.at(leg).y - y, t_after.at(leg).z - z));
  }
  return furthest;
}

TEST(BodyWalk, FreezesInTheMiddleOfAStepAndHoldsThePose) {
  auto walk = Frozen();
  ASSERT_TRUE(walk.frozen_by());
  EXPECT_GT(walk.engine().base().x, 0.0) << "it walked until then: nothing is refused in advance";
  EXPECT_TRUE(AnyFootInTheAir(walk));
  const auto feet = walk.engine().FeetInBase();
  const double base = walk.engine().base().x;
  const BodyMove body = walk.body().move();
  Go(&walk, kAhead, {}, 200);
  EXPECT_TRUE(walk.frozen_by());
  EXPECT_TRUE(walk.engine().walking());
  EXPECT_EQ(Furthest(feet, walk.engine().FeetInBase()), 0.0);
  EXPECT_EQ(walk.engine().base().x, base);
  ExpectAt(walk.body().move(), body, "with L3 held the body does not go by itself");
}

TEST(BodyWalk, GoesOnByItselfOnceTheBodyIsBackAndNoFootJumps) {
  auto walk = Frozen();
  const double base = walk.engine().base().x;
  double jump = 0.0;
  for (int tick = 0; tick < 50; ++tick) {
    const auto before = walk.engine().FeetInBase();
    Go(&walk, kAhead, {.up = -1.0}, 1);
    jump = std::max(jump, Furthest(before, walk.engine().FeetInBase()));
  }
  EXPECT_FALSE(walk.frozen_by());
  EXPECT_GT(walk.engine().base().x, base + 0.01);
  auto free = Walk();
  double usual = 0.0;
  for (int tick = 0; tick < 200; ++tick) {
    const auto before = free.engine().FeetInBase();
    Go(&free, kAhead, {}, 1);
    usual = std::max(usual, Furthest(before, free.engine().FeetInBase()));
  }
  EXPECT_LE(jump, 1.2 * usual) << "a foot moves on as fast as in any step";
}

TEST(BodyWalk, GoesOnInAnotherDirection) {
  // Here it is a foot left behind on the ground that does not reach, not one coming down.
  const auto behind = [](const BodyMove& t_move, const FootPlaces& t_feet) {
    const FootPlaces rests = GaitEngine{ASmallWalk()}.FeetInBase();
    for (std::size_t leg = 0; leg < t_feet.size(); ++leg) {
      if (t_move.up > 0.02 && t_feet.at(leg).z == 0.0 && t_feet.at(leg).x < rests.at(leg).x - 0.01) {
        return Out{leg};
      }
    }
    return Out{};
  };
  BodyWalk walk{GaitEngine{ASmallWalk()}, BodyMoves{Settings(), behind}};
  Go(&walk, {}, {.up = 1.0}, 14);
  Go(&walk, kAhead, {}, 100);
  ASSERT_TRUE(walk.frozen_by());
  const double base = walk.engine().base().y;
  Go(&walk, {.left = 1.0}, {}, 100);
  EXPECT_FALSE(walk.frozen_by());
  EXPECT_GT(walk.engine().base().y, base + 0.03) << "sideways it is not left further behind";
}

TEST(BodyWalk, LettingGoLeadsOutWithTheBodyGoingBackOnlyAsFarAsItMust) {
  auto walk = Frozen();
  const double lifted = walk.body().move().up;
  for (int tick = 0; tick < 300 && walk.engine().walking(); ++tick) {
    Go(&walk, {}, {}, 1);
    ASSERT_FALSE(Short(walk.body().move(), walk.engine().FeetInBase()));
  }
  EXPECT_FALSE(walk.engine().walking());
  EXPECT_FALSE(walk.frozen_by());
  EXPECT_LT(walk.body().move().up, lifted) << "a foot in the air could not come down";
  EXPECT_GT(walk.body().move().up, 0.01);
}

TEST(BodyWalk, HeldAControlOfTheBodyKeepsItFromGoingByItself) {
  for (const BodyDrive& held : {BodyDrive{.up = 0.001}, BodyDrive{.ahead = 1.0}, BodyDrive{.left = -1.0}}) {
    auto walk = Frozen();
    const double lifted = walk.body().move().up;
    Go(&walk, {}, held, 50);
    EXPECT_TRUE(walk.frozen_by());
    EXPECT_GE(walk.body().move().up, lifted);
  }
}

TEST(BodyWalk, TriangleLeadsOutAtOnceWithL3Held) {
  auto walk = Frozen();
  const double base = walk.engine().base().x;
  Go(&walk, kAhead, {.recentre = true}, 1);
  EXPECT_FALSE(walk.frozen_by());
  ExpectAt(walk.body().move(), {}, "recentred");
  Go(&walk, kAhead, {}, 100);
  EXPECT_FALSE(walk.frozen_by());
  EXPECT_GT(walk.engine().base().x, base + 0.05);
}

// The tilt of a joypad in the hand is always there. It must not count as something a person holds on to.
TEST(BodyWalk, LettingGoLeadsOutWithATiltBeingFollowed) {
  // As Short, for a body that is tilted and not raised.
  const auto tilted = [](const BodyMove& t_move, const FootPlaces& t_feet) {
    return Short({.up = 0.25 * std::abs(t_move.roll)}, t_feet);
  };
  const BodyDrive leaning{.lean = Tilt{.roll = 6.0 * kDegree}};
  BodyWalk walk{GaitEngine{ASmallWalk()}, BodyMoves{Settings(), tilted}};
  Go(&walk, {}, leaning, 50);
  for (int tick = 0; tick < 200 && !walk.frozen_by(); ++tick) {
    Go(&walk, kAhead, leaning, 1);
  }
  ASSERT_TRUE(walk.frozen_by());
  ASSERT_TRUE(AnyFootInTheAir(walk));
  Go(&walk, kAhead, leaning, 100);
  EXPECT_TRUE(walk.frozen_by()) << "with L3 held it waits";

  double least = walk.body().move().roll;
  for (int tick = 0; tick < 300 && walk.engine().walking(); ++tick) {
    const double before = walk.body().move().roll;
    Go(&walk, {}, leaning, 1);
    least = std::min(least, walk.body().move().roll);
    ASSERT_FALSE(tilted(walk.body().move(), walk.engine().FeetInBase()));
    EXPECT_LE(std::abs(walk.body().move().roll - before), kTiltOfATick + kSame);
  }
  EXPECT_FALSE(walk.engine().walking()) << "the feet are down";
  EXPECT_LT(least, 6.0 * kDegree) << "the body gave way for it";
  Go(&walk, {}, leaning, 50);
  EXPECT_NEAR(walk.body().move().roll, 6.0 * kDegree, kSame) << "over standing feet it follows again";
}

TEST(BodyWalk, AnotherStepIsTakenWhereverTheBodyIs) {
  auto walk = Walk();
  Go(&walk, {}, {.up = 1.0}, 14);
  walk.SetStepLength(0.10);
  walk.SetStepHeight(0.05);
  EXPECT_EQ(walk.engine().step_length(), 0.10);
  EXPECT_EQ(walk.engine().step_height(), 0.05);
  EXPECT_THROW(walk.SetStepLength(0.11), std::invalid_argument);
  EXPECT_THROW(walk.SetStepHeight(std::numeric_limits<double>::quiet_NaN()), std::invalid_argument);
}

TEST(BodyMoves, RefusesSettingsThatMakeNoSense) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  const auto with = [](const auto& t_change) {
    auto settings = Settings();
    t_change(&settings);
    return settings;
  };
  EXPECT_NO_THROW((BodyMoves{Settings(), Never}));
  for (const auto& wrong :
       {with([](BodySettings* t_s) { t_s->shift_rate = 0.0; }),
        with([](BodySettings* t_s) { t_s->shift_most = -0.01; }), with([](BodySettings* t_s) { t_s->up_rate = 0.0; }),
        with([](BodySettings* t_s) { t_s->yaw_rate = -1.0; }), with([nan](BodySettings* t_s) { t_s->tilt_rate = nan; }),
        with([](BodySettings* t_s) { t_s->up.least = 0.01; }), with([](BodySettings* t_s) { t_s->up.most = -0.01; }),
        with([nan](BodySettings* t_s) { t_s->up.most = nan; }), with([](BodySettings* t_s) { t_s->yaw_most = -0.1; }),
        with([](BodySettings* t_s) { t_s->tilt_most = std::numeric_limits<double>::infinity(); })}) {
    EXPECT_THROW((BodyMoves{wrong, Never}), std::invalid_argument);
  }
  EXPECT_THROW((BodyMoves{Settings(), {}}), std::invalid_argument);
}

}  // namespace

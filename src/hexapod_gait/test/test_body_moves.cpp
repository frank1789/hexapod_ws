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
using hexapod::gait::WalkSettings;

constexpr double kDegree{std::numbers::pi / 180.0};
constexpr double kTickS{0.02};
constexpr double kSame{1e-9};

BodySettings Settings() {
  return {.up_rate = 0.09,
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
    EXPECT_FALSE(body.held_by()) << control.name << ": a limit is no leg out of reach";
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
  auto walk = Frozen();
  Go(&walk, {}, {.up = 0.001}, 50);
  EXPECT_TRUE(walk.frozen_by());
  EXPECT_GE(walk.body().move().up, 0.025);
}

TEST(BodyWalk, SelectLeadsOutAtOnceWithL3Held) {
  auto walk = Frozen();
  const double base = walk.engine().base().x;
  Go(&walk, kAhead, {.recentre = true}, 1);
  EXPECT_FALSE(walk.frozen_by());
  ExpectAt(walk.body().move(), {}, "recentred");
  Go(&walk, kAhead, {}, 100);
  EXPECT_FALSE(walk.frozen_by());
  EXPECT_GT(walk.engine().base().x, base + 0.05);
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
       {with([](BodySettings* t_s) { t_s->up_rate = 0.0; }), with([](BodySettings* t_s) { t_s->yaw_rate = -1.0; }),
        with([nan](BodySettings* t_s) { t_s->tilt_rate = nan; }), with([](BodySettings* t_s) { t_s->up.least = 0.01; }),
        with([](BodySettings* t_s) { t_s->up.most = -0.01; }), with([nan](BodySettings* t_s) { t_s->up.most = nan; }),
        with([](BodySettings* t_s) { t_s->yaw_most = -0.1; }),
        with([](BodySettings* t_s) { t_s->tilt_most = std::numeric_limits<double>::infinity(); })}) {
    EXPECT_THROW((BodyMoves{wrong, Never}), std::invalid_argument);
  }
  EXPECT_THROW((BodyMoves{Settings(), {}}), std::invalid_argument);
}

}  // namespace

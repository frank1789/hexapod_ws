/**
 * @file test_walk_reach.cpp
 * @brief No move of the body leaves a leg without a solution, in any step.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>

#include "hexapod_gait/body_moves.h"
#include "hexapod_gait/body_walk.h"
#include "hexapod_gait/gait_engine.h"
#include "hexapod_gait/walk_reach.h"
#include "shipped_walk.h"

namespace {

using hexapod::gait::BodyDrive;
using hexapod::gait::BodyMove;
using hexapod::gait::BodyMoves;
using hexapod::gait::BodyWalk;
using hexapod::gait::Drive;
using hexapod::gait::GaitEngine;
using hexapod::gait::kGaits;
using hexapod::gait::StepSize;
using hexapod::gait::Tilt;
using hexapod::gait::WalkReach;
using hexapod::gait::test::Body;
using hexapod::gait::test::FactoryStep;
using hexapod::gait::test::Feet;
using hexapod::gait::test::ForEveryCombination;
using hexapod::gait::test::ForTheModel;
using hexapod::gait::test::LargestStep;
using hexapod::gait::test::Reach;
using hexapod::gait::test::ShippedBody;
using hexapod::gait::test::Solver;

constexpr double kTickS{0.02};

std::string Say(const BodyMove& t_move) {
  return "ahead " + std::to_string(t_move.ahead) + " left " + std::to_string(t_move.left) + " up " +
         std::to_string(t_move.up) + " roll " + std::to_string(t_move.roll) + " pitch " + std::to_string(t_move.pitch) +
         " yaw " + std::to_string(t_move.yaw);
}

bool HasAPose(const GaitEngine& t_engine, const BodyMove& t_move) {
  static const auto kSolver = Solver();
  return kSolver.Solve(Feet(t_engine), ForTheModel(t_move)).radians.has_value();
}

BodyMove HeldFor(const BodyDrive& t_drive, const int t_ticks, const GaitEngine& t_engine) {
  BodyMoves body = Body();
  for (int tick = 0; tick < t_ticks; ++tick) {
    body.Advance(t_drive, 1.0, kTickS, t_engine.FeetInBase());
  }
  return body.move();
}

TEST(WalkReach, TheLimitsOfThePanelAloneAreTooWideForTheLegs) {
  // Why there is a reach at all. Were this to fail, the box of gait.yaml would do by itself.
  const auto most = ShippedBody();
  const GaitEngine standing{LargestStep()};
  EXPECT_FALSE(
      HasAPose(standing, {.up = most.up.most, .roll = most.tilt_most, .pitch = most.tilt_most, .yaw = most.yaw_most}));
  EXPECT_TRUE(Reach()({.up = most.up.most, .roll = most.tilt_most, .pitch = most.tilt_most, .yaw = most.yaw_most},
                      standing.FeetInBase()));
}

TEST(WalkReach, StandingTheBodyHasTheRangeOfThePanel) {
  const GaitEngine standing{LargestStep()};
  EXPECT_NEAR(HeldFor({.ahead = 1.0}, 100, standing).ahead, ShippedBody().shift_most, 1e-9);
  EXPECT_NEAR(HeldFor({.ahead = -1.0}, 100, standing).ahead, -ShippedBody().shift_most, 1e-9);
  EXPECT_NEAR(HeldFor({.left = 1.0}, 100, standing).left, ShippedBody().shift_most, 1e-9);
  EXPECT_NEAR(HeldFor({.left = -1.0}, 100, standing).left, -ShippedBody().shift_most, 1e-9);
  EXPECT_NEAR(HeldFor({.up = 1.0}, 100, standing).up, ShippedBody().up.most, 1e-9);
  EXPECT_NEAR(HeldFor({.up = -1.0}, 100, standing).up, ShippedBody().up.least, 1e-9);
  ForEveryCombination([&](const BodyDrive& t_drive) {
    for (const int ticks : {20, 40, 100}) {
      const BodyMove place = HeldFor(t_drive, ticks, standing);
      EXPECT_TRUE(HasAPose(standing, place)) << Say(place);
    }
  });
}

TEST(WalkReach, NamesTheLegThatDoesNotReach) {
  auto feet = GaitEngine{LargestStep()}.FeetInBase();
  EXPECT_FALSE(Reach()({}, feet));
  feet.at(3).x += 0.5;
  EXPECT_EQ(Reach()({}, feet), 3U);
}

TEST(WalkReach, RefusesAStepThatDoesNotReachWithTheBodyAtRest) {
  EXPECT_THROW((WalkReach{LargestStep().rests, {.length = 0.30, .height = 0.05}, Solver()}), std::invalid_argument);
}

/**
 * @brief A person who changes their mind: a way to go and, now and then, another gait, another pace, another step.
 */
class Fickle {
 public:
  /** @tparam Walk what walks: the engine, or the engine under a body. */
  template <typename Walk>
  Drive Change(Walk* t_walk, const GaitEngine& t_engine) {
    if (Any() > 0.8) {
      t_walk->Select((t_engine.selected() + 1) % kGaits.size());
    }
    if (Any() > 0.4) {
      t_walk->SetPace(Any() > 0.0 ? Between({.least = GaitEngine::kMinPace, .most = GaitEngine::kMaxPace})
                                  : GaitEngine::kMinPace);
    }
    if (Any() > 0.4) {
      t_walk->SetStepLength(Between(t_engine.limits().length));
    }
    if (Any() > 0.6) {
      t_walk->SetStepHeight(Between(t_engine.limits().height));
    }
    return Any() > 0.0 ? Drive{.ahead = Any(), .left = Any(), .turn = Any()} : Drive{.ahead = Any() > 0.0 ? 1.0 : -1.0};
  }

  /** @brief All the way or not at all, so that the body gets out to where the legs end. */
  BodyDrive MoveBody() {
    const auto held = [this]() { return std::round(1.5 * Any()); };
    return {.ahead = std::clamp(held(), -1.0, 1.0),
            .left = std::clamp(held(), -1.0, 1.0),
            .up = std::clamp(held(), -1.0, 1.0),
            .roll = std::clamp(held(), -1.0, 1.0),
            .pitch = std::clamp(held(), -1.0, 1.0),
            .yaw = std::clamp(held(), -1.0, 1.0),
            .recentre = Any() > 0.95};
  }

 private:
  double Any() { return any_(random_); }
  double Between(const hexapod::gait::Range& t_range) {
    return t_range.least + ((t_range.most - t_range.least) * (Any() + 1.0) / 2.0);
  }

  std::mt19937 random_{7};
  std::uniform_real_distribution<double> any_{-1.0, 1.0};
};

/** @brief How far the feet of a long walk get, as a part of the furthest place the reach asks about. */
double FurthestFoot(const std::size_t t_gait, const int t_ticks_held) {
  GaitEngine engine{LargestStep()};
  engine.Select(t_gait);
  const StepSize largest = engine.limits().Largest();
  Fickle person;
  Drive drive{.ahead = 1.0};
  double furthest = 0.0;
  for (int tick = 0; tick < 20000; ++tick) {
    if (tick % t_ticks_held == 0) {
      drive = person.Change(&engine, engine);
    }
    // Now and then it is held up, as a frozen walk is: the direction goes on without the feet.
    if (tick % 50 < 10) {
      engine.Hold(drive, kTickS);
    } else {
      engine.Advance(drive, kTickS);
    }
    for (const auto& foot : engine.feet()) {
      // Between two of the directions it asks about, the rim is 0.5 % closer.
      const double asked = 0.995 * (foot.z > 0.0 ? WalkReach::kInTheAir : WalkReach::kOnTheGround) * largest.length / 2;
      const double share = std::max(std::hypot(foot.x, foot.y) / asked, foot.z / largest.height);
      if (!std::isfinite(foot.x + foot.y + foot.z)) {
        ADD_FAILURE() << "a foot is nowhere, which std::max would drop";
        return furthest;
      }
      furthest = std::max(furthest, share);
    }
  }
  return furthest;
}

TEST(WalkReach, NoFootOfTheWalkIsOutsideThePlacesItAsksAbout) {
  for (std::size_t gait = 0; gait < kGaits.size(); ++gait) {
    for (const int held : {5, 25, 100}) {
      const double furthest = FurthestFoot(gait, held);
      EXPECT_LE(furthest, 1.0 + 1e-9) << kGaits.at(gait).name << ", held for " << held;
      EXPECT_GT(furthest, 0.8) << "a walk of small steps would prove nothing";
    }
  }
}

double Along(const double t_from, const double t_drive, const double t_most_of_a_tick, const double t_least,
             const double t_most) {
  return std::clamp(t_from + (t_drive * t_most_of_a_tick), t_least, t_most);
}

/** @brief Where `integrate` of the panel would put the body in one tick, before `_write` asks the legs. */
BodyMove ByThePanel(const BodyMove& t_from, const BodyDrive& t_drive, const double t_pace) {
  const auto body = ShippedBody();
  const double passed = t_pace * kTickS;
  if (t_drive.recentre) {
    return {};
  }
  return {.ahead = Along(t_from.ahead, t_drive.ahead, body.shift_rate * passed, -body.shift_most, body.shift_most),
          .left = Along(t_from.left, t_drive.left, body.shift_rate * passed, -body.shift_most, body.shift_most),
          .up = Along(t_from.up, t_drive.up, body.up_rate * passed, body.up.least, body.up.most),
          .roll = Along(t_from.roll, t_drive.roll, body.tilt_rate * passed, -body.tilt_most, body.tilt_most),
          .pitch = Along(t_from.pitch, t_drive.pitch, body.tilt_rate * passed, -body.tilt_most, body.tilt_most),
          .yaw = Along(t_from.yaw, t_drive.yaw, body.yaw_rate * passed, -body.yaw_most, body.yaw_most)};
}

bool IsCloser(const double t_is, const double t_was) {
  return std::abs(t_is) <= std::abs(t_was) && t_is * t_was >= 0.0;
}

bool IsCloser(const BodyMove& t_is, const BodyMove& t_was) {
  return IsCloser(t_is.ahead, t_was.ahead) && IsCloser(t_is.left, t_was.left) && IsCloser(t_is.up, t_was.up) &&
         IsCloser(t_is.roll, t_was.roll) && IsCloser(t_is.pitch, t_was.pitch) && IsCloser(t_is.yaw, t_was.yaw);
}

/** @brief A tick that would take the body past its rest ends there when a leg does not reach the other side. */
BodyMove UpToTheRest(const BodyMove& t_from, const BodyMove& t_to) {
  const auto end = [](const double t_was, const double t_is) { return t_was * t_is < 0.0 ? 0.0 : t_is; };
  return {.ahead = end(t_from.ahead, t_to.ahead),
          .left = end(t_from.left, t_to.left),
          .up = end(t_from.up, t_to.up),
          .roll = end(t_from.roll, t_to.roll),
          .pitch = end(t_from.pitch, t_to.pitch),
          .yaw = end(t_from.yaw, t_to.yaw)};
}

bool AreSame(const BodyMove& t_one, const BodyMove& t_other) {
  return t_one.ahead == t_other.ahead && t_one.left == t_other.left && t_one.up == t_other.up &&
         t_one.roll == t_other.roll && t_one.pitch == t_other.pitch && t_one.yaw == t_other.yaw;
}

/** @brief One tick of the body against the rule of the panel, worked out again. */
void ExpectMovedAsInThePanel(const BodyWalk& t_before, const BodyDrive& t_drive, const BodyMove& t_after) {
  const BodyMove& from = t_before.body().move();
  const BodyMove asked = ByThePanel(from, t_drive, t_before.engine().pace());
  if (HasAPose(t_before.engine(), asked)) {
    EXPECT_NEAR(t_after.ahead, asked.ahead, 1e-12);
    EXPECT_NEAR(t_after.left, asked.left, 1e-12);
    EXPECT_NEAR(t_after.up, asked.up, 1e-12);
    EXPECT_NEAR(t_after.roll, asked.roll, 1e-12);
    EXPECT_NEAR(t_after.pitch, asked.pitch, 1e-12);
    EXPECT_NEAR(t_after.yaw, asked.yaw, 1e-12);
  } else if (IsCloser(UpToTheRest(from, asked), from)) {
    EXPECT_TRUE(IsCloser(t_after, UpToTheRest(from, asked))) << "towards the rest nothing is refused";
  } else {
    EXPECT_TRUE(AreSame(t_after, from)) << "left out whole";
  }
}

/** @brief Every single control that leads towards the rest moves the body, from wherever it is. */
void ExpectAWayBackForEachControl(const BodyWalk& t_walk) {
  const BodyMove& from = t_walk.body().move();
  const auto back = [&](double BodyDrive::* t_control, double BodyMove::* t_axis, const double t_rate) {
    if (from.*t_axis == 0.0) {
      return;
    }
    BodyDrive drive;
    drive.*t_control = from.*t_axis > 0.0 ? -1.0 : 1.0;
    BodyMoves body = t_walk.body();
    body.Advance(drive, 1.0, kTickS, t_walk.engine().FeetInBase());
    // Closer by a whole tick; or at the rest, or past it, with less than a tick left.
    const double left = std::abs(from.*t_axis) - (t_rate * kTickS);
    EXPECT_TRUE(left > 1e-9 ? std::abs(body.move().*t_axis) <= left + 1e-12
                            : body.move().*t_axis * from.*t_axis <= 1e-12)
        << Say(from) << ", then " << Say(body.move());
    EXPECT_TRUE(HasAPose(t_walk.engine(), body.move())) << Say(from);
  };
  const auto body = ShippedBody();
  back(&BodyDrive::ahead, &BodyMove::ahead, body.shift_rate);
  back(&BodyDrive::left, &BodyMove::left, body.shift_rate);
  back(&BodyDrive::up, &BodyMove::up, body.up_rate);
  back(&BodyDrive::roll, &BodyMove::roll, body.tilt_rate);
  back(&BodyDrive::pitch, &BodyMove::pitch, body.tilt_rate);
  back(&BodyDrive::yaw, &BodyMove::yaw, body.yaw_rate);
}

/**
 * @brief Let go in one of three ways; false if a pose is missing or the robot does not come to stand.
 *
 * @param t_recentre whether Triangle is pressed first
 * @param t_drive what L3 still says in that moment
 * @param t_lean the tilt of the joypad, if the body follows it: that goes on
 */
bool LeadsOut(BodyWalk t_walk, const bool t_recentre, const Drive& t_drive,
              const std::optional<Tilt>& t_lean = std::nullopt) {
  // The slowest gait takes 2.5 s to stand and the body 0.7 s to its rest, at speed 1.
  const int most = static_cast<int>(5.0 / (t_walk.engine().pace() * kTickS));
  t_walk.Advance(t_drive, {.recentre = t_recentre, .lean = t_lean}, kTickS);
  for (int tick = 0; tick < most && t_walk.engine().walking(); ++tick) {
    if (!HasAPose(t_walk.engine(), t_walk.body().move())) {
      return false;
    }
    t_walk.Advance({}, {.lean = t_lean}, kTickS);
  }
  return !t_walk.engine().walking() && !t_walk.frozen_by() && HasAPose(t_walk.engine(), t_walk.body().move());
}

/** @brief What came of a long walk. */
struct Counted {
  int frozen{0};
  int walked{0};
  int gone_on{0}; /**< Out of a freeze, with a direction held. */
};

/** @brief The whole of it as the node runs it: sticks, gaits, paces, steps and the body, all thrown about at once. */
Counted WalkFor(const int t_ticks, const int t_ticks_held) {
  Counted counted;
  BodyWalk walk{GaitEngine{FactoryStep()}, Body()};
  Fickle person;
  Drive drive{};
  BodyDrive body{};
  for (int tick = 0; tick < t_ticks && !testing::Test::HasFailure(); ++tick) {
    if (tick % t_ticks_held == 0) {
      drive = person.Change(&walk, walk.engine());
      body = person.MoveBody();
    }
    const Drive wanted = tick % 1000 < 900 ? drive : Drive{};
    const BodyWalk before = walk;
    walk.Advance(wanted, body, kTickS);
    const BodyMove& move = walk.body().move();
    EXPECT_TRUE(HasAPose(walk.engine(), move)) << Say(move) << ", held for " << t_ticks_held;
    if (IsNothing(wanted) && IsNothing(body)) {
      EXPECT_TRUE(IsCloser(move, before.body().move())) << "with everything let go it may give way, no more";
    } else {
      ExpectMovedAsInThePanel(before, body, move);
    }

    GaitEngine next = before.engine();
    next.Advance(wanted, kTickS);
    const BodyMove& under = IsNothing(body) ? before.body().move() : move;  // without what it gave way since
    EXPECT_EQ(walk.frozen_by().has_value(), !HasAPose(next, under)) << "frozen for the next moment, not in advance";
    counted.walked += walk.engine().walking() ? 1 : 0;
    counted.gone_on += before.frozen_by() && !walk.frozen_by() && walk.engine().moving() ? 1 : 0;
    if (tick % 7 == 0) {
      ExpectAWayBackForEachControl(walk);
    }
    if (walk.frozen_by() && counted.frozen++ % 20 == 0) {
      EXPECT_TRUE(LeadsOut(walk, false, {})) << "letting go of everything, from " << Say(move);
      EXPECT_TRUE(LeadsOut(walk, true, wanted)) << "Triangle with L3 held, from " << Say(move);
      EXPECT_TRUE(LeadsOut(walk, true, {})) << "Triangle, from " << Say(move);
    }
  }
  return counted;
}

TEST(WalkReach, WhateverAPersonDoesTheRobotHasAPoseAndAWayOut) {
  for (const int held : {5, 25, 100}) {
    const Counted counted = WalkFor(20000, held);
    ASSERT_FALSE(HasFailure());
    EXPECT_GT(counted.frozen, 200) << "held for " << held << ", nothing ever froze";
    EXPECT_GT(counted.gone_on, 10) << "held for " << held;
    EXPECT_GT(counted.walked, 10000) << "held for " << held;
  }
}

/** @brief A joypad waved about in the hand, further than the body goes and at times faster. */
Tilt Waved(const int t_tick) {
  const double seconds = t_tick * kTickS;
  return {.roll = 0.35 * std::sin(1.9 * seconds) * std::sin(0.13 * seconds),
          .pitch = 0.35 * std::sin(2.7 * seconds) * std::cos(0.11 * seconds)};
}

TEST(WalkReach, FollowingTheTiltOfTheJoypadTheRobotHasAPoseAndAWayOut) {
  const double most = ShippedBody().tilt_most;
  BodyWalk walk{GaitEngine{FactoryStep()}, Body()};
  Fickle person;
  Drive drive{};
  BodyDrive body{};
  int frozen = 0;
  double furthest = 0.0;
  for (int tick = 0; tick < 20000 && !HasFailure(); ++tick) {
    if (tick % 25 == 0) {
      drive = person.Change(&walk, walk.engine());
      body = person.MoveBody();
    }
    body.lean = tick % 5000 < 4000 ? std::optional{Waved(tick)} : std::nullopt;
    walk.Advance(drive, body, kTickS);
    const BodyMove& move = walk.body().move();
    ASSERT_TRUE(HasAPose(walk.engine(), move)) << Say(move);
    ASSERT_LE(std::max(std::abs(move.roll), std::abs(move.pitch)), most + 1e-12);
    furthest = std::max(furthest, std::abs(move.roll));
    if (walk.frozen_by() && frozen++ % 20 == 0) {
      EXPECT_TRUE(LeadsOut(walk, false, {}, body.lean)) << "letting go of everything but the joypad, " << Say(move);
    }
  }
  EXPECT_GT(frozen, 200) << "nothing ever froze";
  EXPECT_GT(furthest, 0.9 * most) << "a body that hardly tilts would prove nothing";
}

/** @brief What a drag of the length did to a walk that was frozen. */
struct Thawed {
  int frozen{0};       /**< Ticks. */
  double jump{0.0};    /**< Of a foot, seen from the base, metres in one tick. */
  double shifted{0.0}; /**< The same, in ticks in which the walk said it was frozen. */
};

Thawed DragTheLength(BodyWalk* t_walk, const Drive& t_drive, const BodyDrive& t_body) {
  Thawed thawed;
  const auto& length = t_walk->engine().limits().length;
  for (int tick = 0; tick < 300; ++tick) {
    const double share = std::abs(std::remainder(tick / 150.0, 2.0));
    t_walk->SetStepLength(length.least + ((length.most - length.least) * share));
    const auto before = t_walk->engine().feet();
    t_walk->Advance(t_drive, tick == 0 ? t_body : BodyDrive{}, kTickS);
    EXPECT_TRUE(HasAPose(t_walk->engine(), t_walk->body().move())) << Say(t_walk->body().move());
    double move = 0.0;
    for (std::size_t leg = 0; leg < before.size(); ++leg) {
      const auto& foot = t_walk->engine().feet().at(leg);
      EXPECT_TRUE(std::isfinite(foot.x + foot.y + foot.z)) << "std::max would drop it";
      move =
          std::max(move, std::hypot(foot.x - before.at(leg).x, foot.y - before.at(leg).y, foot.z - before.at(leg).z));
    }
    thawed.jump = std::max(thawed.jump, move);
    if (t_walk->frozen_by()) {
      ++thawed.frozen;
      thawed.shifted = std::max(thawed.shifted, move);
    }
  }
  return thawed;
}

TEST(WalkReach, AnotherLengthUnderAFrozenWalkThrowsNoFoot) {
  // As NothingJumpsWhenTheLengthChangesInTheMiddleOfAStep has it, for this step and this swing.
  const double fastest = 0.225 / 0.06 * FactoryStep().limits.length.most / FactoryStep().swing_time * kTickS;
  for (std::size_t gait = 0; gait < kGaits.size(); ++gait) {
    for (const BodyDrive& held : {BodyDrive{.up = 1.0, .roll = 1.0}, BodyDrive{.up = 1.0, .pitch = -1.0},
                                  BodyDrive{.up = 1.0, .roll = -1.0, .pitch = 1.0, .yaw = 1.0}}) {
      const std::string label = std::string{kGaits.at(gait).name} + ", ";
      BodyWalk walk{GaitEngine{FactoryStep()}, Body()};
      walk.Select(gait);
      const Drive drive{.ahead = 1.0};
      for (int tick = 0; tick < 400; ++tick) {
        walk.Advance(drive, tick < 200 ? held : BodyDrive{}, kTickS);
      }
      ASSERT_TRUE(walk.frozen_by()) << label << Say(walk.body().move());
      const Thawed frozen = DragTheLength(&walk, drive, {});
      EXPECT_GT(frozen.frozen, 200) << label << "a length alone does not bring a foot back within reach";
      EXPECT_EQ(frozen.shifted, 0.0) << label;
      EXPECT_LT(frozen.jump, fastest) << label;
      // Recentred, it goes on from where it froze, and the slider is still being dragged.
      const auto from = walk.engine().base();
      const Thawed gone_on = DragTheLength(&walk, drive, {.recentre = true});
      EXPECT_EQ(gone_on.frozen, 0) << label;
      EXPECT_LT(gone_on.jump, fastest) << label;
      EXPECT_GT(walk.engine().base().x - from.x, 0.1) << label;
    }
  }
}

// The rule this replaced let the body no further than every step of every direction reached. A lower step may
// reach less far up, which left the body outside, where each move was refused, those towards the rest as well.
TEST(WalkReach, ALowerStepUnderARaisedBodyNeverKeepsTheBodyUp) {
  for (const auto& [length, height] : {std::pair{0.10, 0.03}, std::pair{0.10, 0.02}, std::pair{0.05, 0.02}}) {
    BodyWalk walk{GaitEngine{LargestStep()}, Body()};
    const auto walk_for = [&walk](const BodyDrive& t_body, const int t_ticks) {
      for (int tick = 0; tick < t_ticks; ++tick) {
        walk.Advance({.ahead = 1.0}, t_body, kTickS);
      }
    };
    walk_for({}, 25);
    walk_for({.up = 1.0}, 200);
    walk.SetStepLength(length);
    walk.SetStepHeight(height);
    walk_for({}, 200);
    const double lifted = walk.body().move().up;
    ASSERT_GT(lifted, 0.0302);
    walk_for({.up = -1.0}, 5);
    EXPECT_NEAR(walk.body().move().up, lifted - 0.009, 1e-9) << length << " by " << height;
  }
}

TEST(WalkReach, AWalkBeginsWhereverTheBodyCanStand) {
  // Out of reach of a full step, whichever way: until 30 December 2026 the walk refused to begin.
  for (const BodyDrive& held : {BodyDrive{.up = 1.0}, BodyDrive{.up = -1.0}, BodyDrive{.roll = 1.0, .pitch = 1.0}}) {
    BodyWalk walk{GaitEngine{FactoryStep()}, Body()};
    for (int tick = 0; tick < 100; ++tick) {
      walk.Advance({}, held, kTickS);
    }
    for (int tick = 0; tick < 10; ++tick) {
      walk.Advance({.ahead = 1.0}, {}, kTickS);
    }
    EXPECT_TRUE(walk.engine().walking()) << Say(walk.body().move());
    EXPECT_GT(walk.engine().base().x, 0.0) << Say(walk.body().move());
  }
}

// Why an arrow is asked about at all: pushed this far, some step of each gait is out of reach on the shipped legs.
TEST(WalkReach, UnderABodyPushedToItsLimitAWalkGoesOnOrSaysWhichLegHoldsIt) {
  int frozen = 0;
  for (std::size_t gait = 0; gait < kGaits.size(); ++gait) {
    for (const BodyDrive& pushed :
         {BodyDrive{.ahead = 1.0}, BodyDrive{.ahead = -1.0}, BodyDrive{.left = 1.0}, BodyDrive{.left = -1.0},
          BodyDrive{.ahead = 1.0, .left = 1.0, .up = 1.0}, BodyDrive{.ahead = -1.0, .left = -1.0, .up = -1.0}}) {
      for (const Drive& way : {Drive{.ahead = 1.0}, Drive{.left = 1.0}, Drive{.turn = 1.0}}) {
        BodyWalk walk{GaitEngine{FactoryStep()}, Body()};
        walk.Select(gait);
        for (int tick = 0; tick < 500; ++tick) {
          const auto before = walk.engine().base();
          walk.Advance(way, pushed, kTickS);
          const auto now = walk.engine().base();
          ASSERT_TRUE(HasAPose(walk.engine(), walk.body().move())) << Say(walk.body().move());
          if (walk.frozen_by()) {
            ++frozen;
            ASSERT_EQ(std::hypot(now.x - before.x, now.y - before.y, now.yaw - before.yaw), 0.0);
          }
        }
        if (!walk.frozen_by()) {
          const auto to = walk.engine().base();
          EXPECT_GT(std::hypot(to.x, to.y, to.yaw), 0.2) << kGaits.at(gait).name << ", " << Say(walk.body().move());
        }
        EXPECT_TRUE(LeadsOut(walk, false, {})) << Say(walk.body().move());
      }
    }
  }
  EXPECT_GT(frozen, 0) << "nothing here ever reached the end of a leg";
}

}  // namespace

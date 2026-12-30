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
#include <string>
#include <vector>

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
  return "up " + std::to_string(t_move.up) + " roll " + std::to_string(t_move.roll) + " pitch " +
         std::to_string(t_move.pitch) + " yaw " + std::to_string(t_move.yaw);
}

/** @brief Every place the body gets to by holding controls, from each combination on to another. */
std::vector<BodyMove> PlacesReached(const std::optional<StepSize>& t_step) {
  std::vector<BodyMove> places;
  ForEveryCombination([&](const BodyDrive& t_first) {
    BodyMoves body = Body();
    for (int tick = 0; tick < 60; ++tick) {
      body.Advance(t_first, 1.0, kTickS, t_step);
      if (tick % 20 == 19) {
        places.push_back(body.move());
      }
    }
    // Then each control alone: a move left out whole may still go on in one direction.
    for (const BodyDrive& alone : {BodyDrive{.yaw = 1.0}, BodyDrive{.up = -1.0}, BodyDrive{.pitch = 1.0},
                                   BodyDrive{.roll = -1.0}, BodyDrive{.up = 1.0}}) {
      for (int tick = 0; tick < 60; ++tick) {
        body.Advance(alone, 1.0, kTickS, t_step);
      }
      places.push_back(body.move());
    }
  });
  return places;
}

TEST(WalkReach, TheLimitsOfThePanelAloneAreTooWideForTheLegs) {
  // Why there is a reach at all. Were this to fail, the box of gait.yaml would do by itself.
  const auto body = ShippedBody();
  const auto reach = Reach();
  const auto largest = LargestStep().limits.Largest();
  EXPECT_TRUE(reach({}, largest));
  EXPECT_TRUE(reach({.up = body.up.most}, std::nullopt)) << "standing, the panel's highest body is within reach";
  EXPECT_FALSE(reach({.up = body.up.most}, largest));
  EXPECT_FALSE(reach({.up = body.up.least}, largest));
  EXPECT_FALSE(
      reach({.up = body.up.most, .roll = body.tilt_most, .pitch = body.tilt_most, .yaw = body.yaw_most}, std::nullopt));
}

TEST(WalkReach, ASmallerStepLeavesTheBodyMoreRoom) {
  const auto reach = Reach();
  const StepSize factory{.length = FactoryStep().step_length, .height = FactoryStep().step_height};
  const BodyMove low{.up = -0.045};
  EXPECT_FALSE(reach(low, LargestStep().limits.Largest()));
  EXPECT_TRUE(reach(low, factory)) << "the step in use counts, not the largest that may be asked for";
  const BodyMove tilted{.roll = ShippedBody().tilt_most, .pitch = ShippedBody().tilt_most};
  EXPECT_FALSE(reach(tilted, factory));
  EXPECT_TRUE(reach(tilted, StepSize{.length = 0.04, .height = 0.02}));
}

TEST(WalkReach, StandingEveryPlaceOfTheBodyHasAPose) {
  const auto solver = Solver();
  const auto feet = Feet(GaitEngine{LargestStep()});
  double highest = 0.0;
  double lowest = 0.0;
  for (const BodyMove& place : PlacesReached(std::nullopt)) {
    const auto pose = solver.Solve(feet, ForTheModel(place));
    EXPECT_TRUE(pose.radians) << Say(place) << ": " << pose.problem;
    highest = std::max(highest, place.up);
    lowest = std::min(lowest, place.up);
  }
  EXPECT_NEAR(highest, ShippedBody().up.most, 1e-9) << "the whole height of the panel";
  EXPECT_NEAR(lowest, ShippedBody().up.least, 1e-9);
}

TEST(WalkReach, EveryStepHasAPoseWithTheBodyAnywhereAWalkLetsIt) {
  const auto solver = Solver();
  std::vector<std::vector<hexapod::model::FootArray>> walks;
  for (std::size_t gait = 0; gait < kGaits.size(); ++gait) {
    // Every direction, and thrown from one into the other, which swings the feet widest.
    for (const Drive& drive :
         {Drive{.ahead = 1.0}, Drive{.left = 1.0}, Drive{.turn = 1.0}, Drive{.ahead = 1.0, .left = 0.5, .turn = 0.5}}) {
      GaitEngine engine{LargestStep()};
      engine.Select(gait);
      auto& walk = walks.emplace_back();
      for (int tick = 0; tick < 300; ++tick) {
        const double way = tick < 150 ? 1.0 : -1.0;
        engine.Advance({.ahead = way * drive.ahead, .left = way * drive.left, .turn = way * drive.turn}, kTickS);
        walk.push_back(Feet(engine));
      }
    }
  }
  std::size_t away = 0;
  for (const BodyMove& place : PlacesReached(LargestStep().limits.Largest())) {
    away += std::abs(place.up) > 0.02 || std::abs(place.pitch) > 0.15 || std::abs(place.roll) > 0.15 ? 1 : 0;
    const auto move = ForTheModel(place);
    for (const auto& walk : walks) {
      const auto lost =
          std::ranges::find_if(walk, [&](const auto& t_feet) { return !solver.Solve(t_feet, move).radians; });
      ASSERT_EQ(lost, walk.end()) << Say(place) << ": " << solver.Solve(*lost, move).problem;
    }
  }
  EXPECT_GT(away, 100U) << "a body that hardly moves would pass";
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

  BodyDrive MoveBody() { return {.up = Any(), .roll = Any(), .pitch = Any(), .yaw = Any(), .recentre = Any() > 0.9}; }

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
  Fickle person;
  Drive drive{.ahead = 1.0};
  double furthest = 0.0;
  for (int tick = 0; tick < 20000; ++tick) {
    if (tick % t_ticks_held == 0) {
      drive = person.Change(&engine, engine);
    }
    engine.Advance(drive, kTickS);
    const StepSize used = engine.step_in_use();
    for (const auto& foot : engine.feet()) {
      // Between two of the directions it asks about, the rim is 0.5 % closer.
      const double asked = 0.995 * (foot.z > 0.0 ? WalkReach::kInTheAir : WalkReach::kOnTheGround) * used.length / 2.0;
      furthest = std::max({furthest, std::hypot(foot.x, foot.y) / asked, foot.z / used.height});
    }
  }
  return furthest;
}

TEST(WalkReach, NoFootOfTheWalkIsOutsideThePlacesItAsksAbout) {
  for (std::size_t gait = 0; gait < kGaits.size(); ++gait) {
    for (const int held : {5, 25, 100}) {
      const double furthest = FurthestFoot(gait, held);
      EXPECT_LE(furthest, 1.0 + 1e-9) << kGaits.at(gait).name << ", held for " << held;
      EXPECT_GT(furthest, 0.9) << "a walk of small steps would prove nothing";
    }
  }
}

TEST(WalkReach, WhateverAPersonDoesTheRobotHasAPose) {
  // The whole of it as the node runs it: sticks, gaits, paces, steps and the body, all thrown about at once.
  const auto solver = Solver();
  std::size_t waited = 0;
  std::size_t walked = 0;
  for (const int held : {5, 25, 100}) {
    BodyWalk walk{GaitEngine{FactoryStep()}, Body()};
    Fickle person;
    Drive drive{};
    BodyDrive body{};
    for (int tick = 0; tick < 20000; ++tick) {
      if (tick % held == 0) {
        drive = person.Change(&walk, walk.engine());
        body = person.MoveBody();
      }
      walk.Advance(tick % 1000 < 900 ? drive : Drive{}, body, kTickS);
      waited += walk.walk_waits() || walk.step_waits() ? 1 : 0;
      walked += walk.engine().walking() ? 1 : 0;
      const auto pose = solver.Solve(Feet(walk.engine()), ForTheModel(walk.body().move()));
      ASSERT_TRUE(pose.radians) << Say(walk.body().move()) << ", held for " << held << ": " << pose.problem;
    }
  }
  EXPECT_GT(waited, 500U) << "nothing ever waited for the body";
  EXPECT_GT(walked, 20000U);
}

}  // namespace

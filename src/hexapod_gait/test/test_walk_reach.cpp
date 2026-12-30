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
#include <random>
#include <string>
#include <vector>

#include "hexapod_gait/body_moves.h"
#include "hexapod_gait/gait_engine.h"
#include "hexapod_gait/walk_reach.h"
#include "shipped_walk.h"

namespace {

using hexapod::gait::BodyDrive;
using hexapod::gait::BodyMove;
using hexapod::gait::BodyMoves;
using hexapod::gait::Drive;
using hexapod::gait::GaitEngine;
using hexapod::gait::kGaits;
using hexapod::gait::WalkReach;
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
std::vector<BodyMove> PlacesReached(const bool t_walking) {
  std::vector<BodyMove> places;
  ForEveryCombination([&](const BodyDrive& t_first) {
    BodyMoves body{ShippedBody(), Reach()};
    for (int tick = 0; tick < 60; ++tick) {
      body.Advance(t_first, 1.0, kTickS, t_walking);
      if (tick % 20 == 19) {
        places.push_back(body.move());
      }
    }
    // Then each control alone: a move left out whole may still go on in one direction.
    for (const BodyDrive& alone : {BodyDrive{.yaw = 1.0}, BodyDrive{.up = -1.0}, BodyDrive{.pitch = 1.0},
                                   BodyDrive{.roll = -1.0}, BodyDrive{.up = 1.0}}) {
      for (int tick = 0; tick < 60; ++tick) {
        body.Advance(alone, 1.0, kTickS, t_walking);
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
  EXPECT_TRUE(reach({}, true));
  EXPECT_TRUE(reach({.up = body.up.most}, false)) << "standing, the panel's highest body is within reach";
  EXPECT_FALSE(reach({.up = body.up.most}, true));
  EXPECT_FALSE(reach({.up = body.up.least}, true));
  EXPECT_FALSE(
      reach({.up = body.up.most, .roll = body.tilt_most, .pitch = body.tilt_most, .yaw = body.yaw_most}, false));
}

TEST(WalkReach, StandingEveryPlaceOfTheBodyHasAPose) {
  const auto solver = Solver();
  const auto feet = Feet(GaitEngine{LargestStep()});
  double highest = 0.0;
  double lowest = 0.0;
  for (const BodyMove& place : PlacesReached(false)) {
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
  for (const BodyMove& place : PlacesReached(true)) {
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

/** @brief A person who changes their mind: a way to go and, now and then, another gait. */
class Fickle {
 public:
  void Change(GaitEngine* t_engine, Drive* t_drive) {
    *t_drive =
        Any() > 0.0 ? Drive{.ahead = Any(), .left = Any(), .turn = Any()} : Drive{.ahead = Any() > 0.0 ? 1.0 : -1.0};
    if (Any() > 0.8) {
      t_engine->Select((t_engine->selected() + 1) % kGaits.size());
    }
  }

 private:
  double Any() { return any_(random_); }

  std::mt19937 random_{7};
  std::uniform_real_distribution<double> any_{-1.0, 1.0};
};

/** @brief How far the feet of a long walk get, as a part of the furthest place the reach asks about. */
double FurthestFoot(const std::size_t t_gait, const int t_ticks_held) {
  const auto settings = LargestStep();
  const double half = settings.limits.length.most / 2.0;
  GaitEngine engine{settings};
  engine.Select(t_gait);
  Fickle person;
  Drive drive{.ahead = 1.0};
  double furthest = 0.0;
  for (int tick = 0; tick < 20000; ++tick) {
    if (tick % t_ticks_held == 0) {
      person.Change(&engine, &drive);
    }
    engine.Advance(drive, kTickS);
    for (const auto& foot : engine.feet()) {
      // Between two of the directions it asks about, the rim is 0.5 % closer.
      const double asked = 0.995 * (foot.z > 0.0 ? WalkReach::kInTheAir : WalkReach::kOnTheGround) * half;
      furthest = std::max({furthest, std::hypot(foot.x, foot.y) / asked, foot.z / settings.limits.height.most});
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

}  // namespace

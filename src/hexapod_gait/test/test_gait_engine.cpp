/**
 * @file test_gait_engine.cpp
 * @brief The walking cycle, walked in numbers.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "hexapod_gait/gait_engine.h"

namespace {

using hexapod::gait::Compose;
using hexapod::gait::Drive;
using hexapod::gait::FootOffset;
using hexapod::gait::GaitEngine;
using hexapod::gait::kGaits;
using hexapod::gait::kLegCount;
using hexapod::gait::Pose2;
using hexapod::gait::Vector2;
using hexapod::gait::WalkSettings;

constexpr double kTick{0.02};
constexpr std::size_t kTripod{0};
constexpr std::size_t kRipple{1};
constexpr std::size_t kWave{2};
constexpr std::array<std::size_t, 3> kEveryGait{kTripod, kRipple, kWave};
/** @brief The legs in the order met going round the robot, anticlockwise. */
constexpr std::array<std::size_t, kLegCount> kAround{0, 1, 2, 5, 4, 3};

const std::vector<Drive> kWays{
    {.ahead = 1.0}, {.ahead = -1.0}, {.left = 1.0},   {.left = -1.0},
    {.turn = 1.0},  {.turn = -1.0},  {.ahead = 0.03}, {.ahead = 1.0, .left = 0.0, .turn = 0.6}};

WalkSettings Settings() {
  return {.step_length = 0.06,
          .step_height = 0.03,
          .swing_time = 1.0,
          .rests = {{{.x = 0.1386, .y = 0.1389},
                     {.x = 0.0, .y = 0.1718},
                     {.x = -0.1386, .y = 0.1389},
                     {.x = 0.1386, .y = -0.1389},
                     {.x = 0.0, .y = -0.1718},
                     {.x = -0.1386, .y = -0.1389}}}};
}

double Distance(const FootOffset& t_a, const FootOffset& t_b) {
  return std::hypot(t_a.x - t_b.x, t_a.y - t_b.y, t_a.z - t_b.z);
}

/** @brief The engine, and what a person beside the robot would measure. */
class Walker {
 public:
  explicit Walker(const std::size_t t_gait, const double t_pace = 1.0) : engine{Settings()} {
    engine.Select(t_gait);
    engine.SetPace(t_pace);
  }

  void Run(const double t_seconds, const Drive& t_drive) {
    const auto ticks = static_cast<int>(std::lround(t_seconds / kTick));
    for (int tick = 0; tick < ticks; ++tick) {
      engine.Advance(t_drive, kTick);
    }
  }

  [[nodiscard]] std::array<FootOffset, kLegCount> World() const {
    std::array<FootOffset, kLegCount> feet{};
    for (std::size_t leg = 0; leg < kLegCount; ++leg) {
      const FootOffset foot = engine.FootInBase(leg);
      const Pose2 place = Compose(engine.base(), {.x = foot.x, .y = foot.y});
      feet.at(leg) = {.x = place.x, .y = place.y, .z = foot.z};
    }
    return feet;
  }

  [[nodiscard]] std::set<std::size_t> InTheAir() const {
    std::set<std::size_t> legs;
    for (std::size_t leg = 0; leg < kLegCount; ++leg) {
      if (engine.stepping(leg)) {
        legs.insert(leg);
      }
    }
    return legs;
  }

  /** @brief How far the furthest foot is from its rest, over the ground. */
  [[nodiscard]] double Reach() const {
    double reach = 0.0;
    for (const FootOffset& foot : engine.feet()) {
      reach = std::max(reach, std::hypot(foot.x, foot.y));
    }
    return reach;
  }

  /** @brief The longest way a foot went since `t_before`, seen from the base. */
  [[nodiscard]] double LongestMove(const std::array<FootOffset, kLegCount>& t_before) const {
    double longest = 0.0;
    for (std::size_t leg = 0; leg < kLegCount; ++leg) {
      longest = std::max(longest, Distance(t_before.at(leg), engine.feet().at(leg)));
    }
    return longest;
  }

  /** @brief From the centre of the base to the nearest edge between the feet on the ground. */
  [[nodiscard]] double Margin() const {
    std::vector<FootOffset> down;
    for (const std::size_t leg : kAround) {
      if (!engine.stepping(leg)) {
        down.push_back(engine.FootInBase(leg));
      }
    }
    double margin = std::numeric_limits<double>::infinity();
    for (std::size_t index = 0; index < down.size(); ++index) {
      const FootOffset& foot = down.at(index);
      const FootOffset& next = down.at((index + 1) % down.size());
      margin = std::min(margin, ((foot.x * next.y) - (foot.y * next.x)) / std::hypot(next.x - foot.x, next.y - foot.y));
    }
    return margin;
  }

  GaitEngine engine;
};

std::string Name(const std::size_t t_gait) { return std::string{kGaits.at(t_gait).name}; }

// --- the gaits ---------------------------------------------------------------

TEST(GaitTable, AreFoundByNameAndGoRound) {
  EXPECT_EQ(hexapod::gait::FindGait("tripod"), kTripod);
  EXPECT_EQ(hexapod::gait::FindGait("ripple"), kRipple);
  EXPECT_EQ(hexapod::gait::FindGait("wave"), kWave);
  EXPECT_FALSE(hexapod::gait::FindGait("gallop").has_value());
  EXPECT_EQ(hexapod::gait::FollowingGait(kTripod), kRipple);
  EXPECT_EQ(hexapod::gait::FollowingGait(kRipple), kWave);
  EXPECT_EQ(hexapod::gait::FollowingGait(kWave), kTripod);
}

TEST(GaitTable, AWalkWithNoGaitNamedStartsInRipple) {
  EXPECT_EQ(hexapod::gait::FindGait(hexapod::gait::kDefaultGait), kRipple);
}

TEST(GaitTable, TripodLiftsTheEndsOfOneSideWithTheMiddleOfTheOther) {
  const auto& lifts = kGaits.at(kTripod).lifts;
  EXPECT_EQ(lifts, (std::array<double, kLegCount>{0.5, 0.0, 0.5, 0.0, 0.5, 0.0}));
}

TEST(GaitTable, RippleAndWaveStepFromBackToFrontWithTheSidesHalfACycleApart) {
  const auto later = [](const double t_a, const double t_b) { return std::fmod(t_b - t_a + 1.0, 1.0); };
  for (const std::size_t gait : {kRipple, kWave}) {
    const auto& [name, swing, lifts] = kGaits.at(gait);
    for (const std::size_t front : {std::size_t{0}, std::size_t{3}}) {
      EXPECT_NEAR(later(lifts.at(front + 2), lifts.at(front + 1)), swing, 1e-9) << name;
      EXPECT_NEAR(later(lifts.at(front + 1), lifts.at(front)), swing, 1e-9) << name;
    }
    for (std::size_t leg = 0; leg < 3; ++leg) {
      EXPECT_NEAR(later(lifts.at(leg), lifts.at(leg + 3)), 0.5, 1e-9) << name;
    }
  }
}

TEST(GaitEngine, KeepsEnoughFeetDownAndTheBodyInsideThem) {
  constexpr std::array<std::size_t, 3> kLeastDown{3, 4, 5};
  constexpr std::array<double, 3> kLeastMargin{0.040, 0.040, 0.045};
  for (const std::size_t gait : kEveryGait) {
    for (const Drive& way : kWays) {
      Walker walker{gait};
      std::size_t least = kLegCount;
      double margin = std::numeric_limits<double>::infinity();
      for (int tick = 0; tick < 1000; ++tick) {
        walker.engine.Advance(way, kTick);
        least = std::min(least, kLegCount - walker.InTheAir().size());
        margin = std::min(margin, walker.Margin());
      }
      EXPECT_EQ(least, kLeastDown.at(gait)) << Name(gait);
      EXPECT_GT(margin, kLeastMargin.at(gait)) << Name(gait);
    }
  }
}

TEST(GaitEngine, TripodStandsOnSixFeetForAFifthOfTheTime) {
  Walker walker{kTripod};
  walker.Run(5.0, {.ahead = 1.0});
  int standing = 0;
  for (int tick = 0; tick < 500; ++tick) {
    walker.engine.Advance({.ahead = 1.0}, kTick);
    standing += walker.InTheAir().empty() ? 1 : 0;
  }
  EXPECT_NEAR(standing / 500.0, 0.2, 0.03);
}

// --- walking -----------------------------------------------------------------

TEST(GaitEngine, StandsWhileNothingIsAsked) {
  Walker walker{kTripod};
  walker.Run(1.0, {});
  EXPECT_FALSE(walker.engine.walking());
  EXPECT_EQ(walker.engine.base().x, 0.0);
  EXPECT_EQ(walker.Reach(), 0.0);
}

TEST(GaitEngine, EachGaitHasItsSpeed) {
  constexpr std::array<double, 3> kSpeeds{0.040, 0.030, 0.012};
  for (const std::size_t gait : kEveryGait) {
    Walker walker{gait};
    walker.Run(16.0, {.ahead = 1.0});
    const double start = walker.engine.base().x;
    walker.Run(8.0, {.ahead = 1.0});
    EXPECT_NEAR((walker.engine.base().x - start) / 8.0, kSpeeds.at(gait), 0.0012) << Name(gait);
    EXPECT_NEAR(walker.engine.base().y, 0.0, 1e-9);
    EXPECT_NEAR(walker.engine.base().yaw, 0.0, 1e-9);
  }
}

TEST(GaitEngine, EveryDirectionGoesItsOwnWay) {
  for (const std::size_t gait : kEveryGait) {
    for (const double sign : {1.0, -1.0}) {
      Walker ahead{gait};
      ahead.Run(8.0, {.ahead = sign});
      EXPECT_GT(ahead.engine.base().x * sign, 0.03);
      EXPECT_NEAR(ahead.engine.base().y, 0.0, 1e-9);
      EXPECT_NEAR(ahead.engine.base().yaw, 0.0, 1e-9);

      Walker sideways{gait};
      sideways.Run(8.0, {.left = sign});
      EXPECT_NEAR(sideways.engine.base().x, 0.0, 1e-9);
      EXPECT_GT(sideways.engine.base().y * sign, 0.03);

      Walker turning{gait};
      turning.Run(8.0, {.turn = sign});
      EXPECT_NEAR(turning.engine.base().x, 0.0, 1e-9);
      EXPECT_NEAR(turning.engine.base().y, 0.0, 1e-9);
      EXPECT_GT(turning.engine.base().yaw * sign, 0.15);
    }
  }
}

TEST(GaitEngine, WalksWhereItIsHeading) {
  Walker walker{kTripod};
  while (walker.engine.base().yaw < std::numbers::pi / 2.0) {
    walker.engine.Advance({.turn = 1.0}, kTick);
  }
  walker.Run(4.0, {});
  const Pose2 start = walker.engine.base();
  walker.Run(5.0, {.ahead = 1.0});
  // Turned to the left by about a right angle: ahead is now +y.
  EXPECT_GT(walker.engine.base().y - start.y, 0.1);
  EXPECT_LT(std::abs(walker.engine.base().x - start.x), 0.05);
}

TEST(GaitEngine, DirectionsTogetherAreNotFasterForAnyFoot) {
  for (const std::size_t gait : kEveryGait) {
    std::array<double, 2> fastest{};
    const std::array<Drive, 2> ways{{{.ahead = 1.0}, {.ahead = 1.0, .left = 1.0, .turn = 1.0}}};
    for (std::size_t way = 0; way < ways.size(); ++way) {
      Walker walker{gait};
      walker.Run(12.0, ways.at(way));
      for (int tick = 0; tick < 300; ++tick) {
        const auto before = walker.engine.feet();
        walker.engine.Advance(ways.at(way), kTick);
        fastest.at(way) = std::max(fastest.at(way), walker.LongestMove(before));
      }
    }
    EXPECT_LT(fastest[1], fastest[0] * 1.15) << Name(gait);
  }
}

// --- the feet ----------------------------------------------------------------

TEST(GaitEngine, AFootOnTheGroundNeverSlides) {
  for (const std::size_t gait : kEveryGait) {
    for (const Drive& way : kWays) {
      Walker walker{gait};
      double slide = 0.0;
      for (int tick = 0; tick < 1000; ++tick) {
        const auto before = walker.World();
        const auto was = walker.InTheAir();
        walker.engine.Advance(way, kTick);
        const auto after = walker.World();
        for (std::size_t leg = 0; leg < kLegCount; ++leg) {
          if (!was.contains(leg) && !walker.engine.stepping(leg)) {
            slide = std::max(slide, Distance(before.at(leg), after.at(leg)));
          }
        }
      }
      EXPECT_LT(slide, 1e-9) << Name(gait);
    }
  }
}

/** @brief How the feet meet the ground over many steps. */
struct Contact {
  double drag{0.0};    /**< Metres gone over the ground while almost on it, all steps together. */
  double fastest{0.0}; /**< Metres a second over the ground, touching it. */
  int steps{0};
};

Contact WatchTheGround(Walker* t_walker, const Drive& t_way) {
  constexpr double kFine{0.004};
  Contact contact;
  for (int tick = 0; tick < 5000; ++tick) {
    const auto before = t_walker->World();
    const auto was = t_walker->InTheAir();
    t_walker->engine.Advance(t_way, kFine);
    const auto after = t_walker->World();
    for (std::size_t leg = 0; leg < kLegCount; ++leg) {
      contact.steps += was.contains(leg) && !t_walker->engine.stepping(leg) ? 1 : 0;
      const double slide = std::hypot(after.at(leg).x - before.at(leg).x, after.at(leg).y - before.at(leg).y);
      const double height = std::max(before.at(leg).z, after.at(leg).z);
      contact.drag += height < 0.003 ? slide : 0.0;
      contact.fastest = height < 0.0001 ? std::max(contact.fastest, slide / kFine) : contact.fastest;
    }
  }
  return contact;
}

TEST(GaitEngine, AFootLeavesAndMeetsTheGroundWithoutDragging) {
  // The cycle this one replaced dragged each foot 16 mm in every step, below 3 mm of height.
  const std::vector<Drive> ways{{.ahead = 1.0}, {.turn = 1.0}, {.left = -1.0}};
  for (const std::size_t gait : kEveryGait) {
    for (const Drive& way : ways) {
      Walker walker{gait};
      walker.Run(14.0, way);
      const Contact contact = WatchTheGround(&walker, way);
      ASSERT_GT(contact.steps, 0);
      EXPECT_LT(contact.drag / contact.steps, 0.004) << Name(gait);
      EXPECT_LT(contact.fastest, 0.012) << Name(gait);
    }
  }
}

TEST(GaitEngine, StepsAreAsHighAsAskedAndNoFootGoesThroughTheGround) {
  for (const std::size_t gait : kEveryGait) {
    Walker walker{gait};
    double highest = 0.0;
    double lowest = 0.0;
    for (int tick = 0; tick < 1000; ++tick) {
      walker.engine.Advance({.ahead = 1.0, .left = 0.0, .turn = 0.5}, kTick);
      for (const FootOffset& foot : walker.engine.feet()) {
        highest = std::max(highest, foot.z);
        lowest = std::min(lowest, foot.z);
      }
    }
    EXPECT_EQ(lowest, 0.0);
    EXPECT_NEAR(highest, 0.03, 0.001);
  }
}

TEST(GaitEngine, NoFootJumpsOrLeavesItsStepWhenTheStickJumpsAbout) {
  const std::vector<Drive> sticks{{.ahead = 1.0}, {.ahead = -1.0, .left = 0.0, .turn = 1.0},
                                  {.turn = -1.0}, {.ahead = 1.0, .left = 0.0, .turn = 1.0},
                                  {.ahead = 0.1}, {},
                                  {.left = 1.0},  {.ahead = 1.0, .left = -1.0, .turn = -1.0}};
  for (const std::size_t gait : kEveryGait) {
    for (const double pace : {GaitEngine::kMinPace, 1.0, GaitEngine::kMaxPace}) {
      for (const int hold : {7, 17, 41}) {
        Walker walker{gait, pace};
        double reach = 0.0;
        double fastest = 0.0;
        for (int tick = 0; tick < 3000; ++tick) {
          const auto before = walker.engine.feet();
          walker.engine.Advance(sticks.at(static_cast<std::size_t>(tick / hold) % sticks.size()), kTick);
          reach = std::max(reach, walker.Reach());
          fastest = std::max(fastest, walker.LongestMove(before) / kTick);
        }
        EXPECT_LT(reach, 0.037) << Name(gait) << " pace " << pace;
        EXPECT_LT(fastest, 0.225 * std::max(pace, 1.0)) << Name(gait) << " pace " << pace;
      }
    }
  }
}

// --- starting, stopping, changing ----------------------------------------------

TEST(GaitEngine, StartsAndTurnsBackGradually) {
  for (const std::size_t gait : kEveryGait) {
    Walker walker{gait};
    double before = 0.0;
    double hardest = 0.0;
    double backwards = 0.0;
    double speed = 0.0;
    for (int tick = 0; tick < 1000; ++tick) {
      const double start = walker.engine.base().x;
      walker.engine.Advance({.ahead = tick < 700 ? 1.0 : -1.0}, kTick);
      speed = (walker.engine.base().x - start) / kTick;
      hardest = std::max(hardest, speed - before);
      backwards = tick < 700 ? std::min(backwards, speed) : backwards;
      before = speed;
    }
    EXPECT_LT(hardest, 0.010) << Name(gait);
    EXPECT_EQ(backwards, 0.0) << Name(gait);
    EXPECT_LT(speed, 0.0) << Name(gait);
  }
}

TEST(GaitEngine, LettingGoPutsEveryFootDownAtRest) {
  for (const std::size_t gait : kEveryGait) {
    for (const double seconds : {0.1, 0.5, 1.3, 2.7, 9.1}) {
      Walker walker{gait};
      walker.Run(seconds, {.ahead = 1.0, .left = 0.0, .turn = 0.4});
      walker.Run(1.1, {});
      const Pose2 stopped = walker.engine.base();
      walker.Run(7.0, {});
      EXPECT_FALSE(walker.engine.walking()) << Name(gait) << " after " << seconds;
      EXPECT_EQ(walker.engine.base().x, stopped.x);
      EXPECT_EQ(walker.engine.base().yaw, stopped.yaw);
      for (const FootOffset& foot : walker.engine.feet()) {
        EXPECT_LT(std::hypot(foot.x, foot.y, foot.z), 1e-8);
      }
    }
  }
}

TEST(GaitEngine, ThePaceChangesTheSpeedAndNotTheLengthOfTheSteps) {
  std::vector<double> ways;
  for (const double pace : {0.5, 1.0, 2.0}) {
    Walker walker{kTripod, pace};
    walker.Run(8.0 / pace, {.ahead = 1.0});
    const double start = walker.engine.base().x;
    double longest = 0.0;
    for (int tick = 0; tick < 500; ++tick) {
      walker.engine.Advance({.ahead = 1.0}, kTick);
      longest = std::max(longest, walker.Reach());
    }
    ways.push_back(walker.engine.base().x - start);
    EXPECT_NEAR(longest, 0.032, 0.003);
  }
  EXPECT_NEAR(ways[0], ways[1] / 2.0, 0.01);
  EXPECT_NEAR(ways[2], ways[1] * 2.0, 0.01);
}

TEST(GaitEngine, TheWayWalkedDoesNotDependOnTheTicks) {
  std::vector<double> ends;
  for (const double tick : {0.01, 0.05}) {
    GaitEngine engine{Settings()};
    const auto ticks = static_cast<int>(std::lround(8.0 / tick));
    for (int count = 0; count < ticks; ++count) {
      engine.Advance({.ahead = 1.0}, tick);
    }
    ends.push_back(engine.base().x);
  }
  EXPECT_NEAR(ends[0], ends[1], 0.003);
}

TEST(GaitEngine, AStallDoesNotBecomeALongJump) {
  Walker walker{kTripod};
  walker.Run(5.0, {.ahead = 1.0});
  const double start = walker.engine.base().x;
  walker.engine.Advance({.ahead = 1.0}, 30.0);
  EXPECT_LE(walker.engine.base().x - start, 0.0041);
}

TEST(GaitEngine, ANewGaitWaitsForTheFeetInTheAirAndThenWalksOn) {
  for (const std::size_t old_gait : kEveryGait) {
    for (const std::size_t new_gait : kEveryGait) {
      for (const double seconds : {3.0, 3.3, 4.1, 5.6}) {
        if (old_gait == new_gait) {
          continue;
        }
        const std::string label = Name(old_gait) + " to " + Name(new_gait);
        Walker walker{old_gait};
        walker.Run(seconds, {.ahead = 1.0});
        walker.engine.Select(new_gait);
        double margin = 1.0;
        double reach = 0.0;
        double fastest = 0.0;
        bool lifted = false;
        for (int tick = 0; tick < 1500; ++tick) {
          const auto before = walker.engine.feet();
          const auto was = walker.InTheAir();
          walker.engine.Advance({.ahead = 1.0}, kTick);
          if (walker.engine.current() == old_gait) {
            const auto now = walker.InTheAir();
            lifted = lifted || !std::ranges::includes(was, now);
          }
          margin = std::min(margin, walker.Margin());
          reach = std::max(reach, walker.Reach());
          fastest = std::max(fastest, walker.LongestMove(before) / kTick);
        }
        EXPECT_FALSE(lifted) << label;
        EXPECT_EQ(walker.engine.current(), new_gait) << label;
        EXPECT_GT(margin, 0.035) << label;
        EXPECT_LT(reach, 0.037) << label;
        EXPECT_LT(fastest, 0.225) << label;
        const double start = walker.engine.base().x;
        walker.Run(6.0, {.ahead = 1.0});
        EXPECT_GT(walker.engine.base().x - start, 0.05) << label;
      }
    }
  }
}

TEST(GaitEngine, ChangingTheGaitWhileStandingMovesNothing) {
  Walker walker{kTripod};
  walker.engine.Select(kWave);
  walker.Run(1.0, {});
  EXPECT_EQ(walker.engine.current(), kWave);
  EXPECT_FALSE(walker.engine.walking());
  EXPECT_EQ(walker.Reach(), 0.0);
}

// --- what it refuses ---------------------------------------------------------

TEST(GaitEngine, RefusesSettingsItCannotWalkWith) {
  for (const double bad : {0.0, -0.01, std::numeric_limits<double>::quiet_NaN()}) {
    WalkSettings length = Settings();
    length.step_length = bad;
    EXPECT_THROW(GaitEngine{length}, std::invalid_argument);
    WalkSettings height = Settings();
    height.step_height = bad;
    EXPECT_THROW(GaitEngine{height}, std::invalid_argument);
    WalkSettings time = Settings();
    time.swing_time = bad;
    EXPECT_THROW(GaitEngine{time}, std::invalid_argument);
  }
  WalkSettings centred = Settings();
  centred.rests.at(4) = Vector2{};
  EXPECT_THROW(GaitEngine{centred}, std::invalid_argument);
}

TEST(GaitEngine, RefusesAPaceOrAGaitItDoesNotHave) {
  GaitEngine engine{Settings()};
  for (const double pace : {0.0, 0.04, 2.1, std::numeric_limits<double>::quiet_NaN()}) {
    EXPECT_THROW(engine.SetPace(pace), std::invalid_argument);
  }
  EXPECT_THROW(engine.Select(kGaits.size()), std::out_of_range);
  EXPECT_EQ(engine.pace(), 1.0);
  EXPECT_EQ(engine.selected(), kTripod);
}

TEST(GaitEngine, ADirectionThatIsNotANumberIsNoDirection) {
  GaitEngine engine{Settings()};
  engine.Advance({.ahead = std::numeric_limits<double>::quiet_NaN()}, kTick);
  EXPECT_FALSE(engine.walking());
  engine.Advance({.ahead = 1.0}, std::numeric_limits<double>::quiet_NaN());
  EXPECT_TRUE(std::isfinite(engine.base().x));
}

}  // namespace

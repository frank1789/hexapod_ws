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
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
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
          .limits = {.length = {.least = 0.02, .most = 0.12}, .height = {.least = 0.01, .most = 0.05}},
          .swing_time = 1.0,
          .rests = {{{.x = 0.1386, .y = 0.1389},
                     {.x = 0.0, .y = 0.1718},
                     {.x = -0.1386, .y = 0.1389},
                     {.x = 0.1386, .y = -0.1389},
                     {.x = 0.0, .y = -0.1718},
                     {.x = -0.1386, .y = -0.1389}}}};
}

/** @brief The step and its range in config/gait.yaml, where everything happens three times as fast. */
WalkSettings Shipped() {
  WalkSettings settings = Settings();
  settings.step_length = 0.10;
  settings.limits = {.length = {.least = 0.02, .most = 0.10}, .height = {.least = 0.02, .most = 0.05}};
  settings.swing_time = 0.3333;
  return settings;
}

double Distance(const FootOffset& t_a, const FootOffset& t_b) {
  return std::hypot(t_a.x - t_b.x, t_a.y - t_b.y, t_a.z - t_b.z);
}

/**
 * @brief The larger of two, and a value that is no number stays: `std::max(seen, value)` drops it.
 *
 * Every comparison with it is false, so the bound that looks at it afterwards fails.
 */
double Most(const double t_seen, const double t_value) {
  return std::isnan(t_seen) || std::isnan(t_value) ? std::numeric_limits<double>::quiet_NaN()
                                                   : std::max(t_seen, t_value);
}

/** @copydoc Most */
double Least(const double t_seen, const double t_value) {
  return std::isnan(t_seen) || std::isnan(t_value) ? std::numeric_limits<double>::quiet_NaN()
                                                   : std::min(t_seen, t_value);
}

/** @brief The engine, and what a person beside the robot would measure. */
class Walker {
 public:
  explicit Walker(const std::size_t t_gait, const double t_pace = 1.0, const WalkSettings& t_settings = Settings())
      : engine{t_settings} {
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

  [[nodiscard]] double Highest() const {
    double highest = 0.0;
    for (const FootOffset& foot : engine.feet()) {
      highest = Most(highest, foot.z);
    }
    return highest;
  }

  /** @brief Whether the base and every foot are somewhere. */
  [[nodiscard]] bool IsFinite() const {
    const Pose2& base = engine.base();
    return std::isfinite(base.x) && std::isfinite(base.y) && std::isfinite(base.yaw) &&
           std::ranges::all_of(engine.feet(), [](const FootOffset& t_foot) {
             return std::isfinite(t_foot.x) && std::isfinite(t_foot.y) && std::isfinite(t_foot.z);
           });
  }

  /** @brief How far the furthest foot is from its rest, over the ground. */
  [[nodiscard]] double Reach() const {
    double reach = 0.0;
    for (const FootOffset& foot : engine.feet()) {
      reach = Most(reach, std::hypot(foot.x, foot.y));
    }
    return reach;
  }

  /** @brief The longest way a foot went since `t_before`, seen from the base. */
  [[nodiscard]] double LongestMove(const std::array<FootOffset, kLegCount>& t_before) const {
    double longest = 0.0;
    for (std::size_t leg = 0; leg < kLegCount; ++leg) {
      longest = Most(longest, Distance(t_before.at(leg), engine.feet().at(leg)));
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
      margin = Least(margin, ((foot.x * next.y) - (foot.y * next.x)) / std::hypot(next.x - foot.x, next.y - foot.y));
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
        margin = Least(margin, walker.Margin());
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
        fastest.at(way) = Most(fastest.at(way), walker.LongestMove(before));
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
            slide = Most(slide, Distance(before.at(leg), after.at(leg)));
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
    if (!t_walker->IsFinite()) {
      ADD_FAILURE() << "a foot or the base is nowhere";
      return contact;
    }
    const auto after = t_walker->World();
    for (std::size_t leg = 0; leg < kLegCount; ++leg) {
      contact.steps += was.contains(leg) && !t_walker->engine.stepping(leg) ? 1 : 0;
      const double slide = std::hypot(after.at(leg).x - before.at(leg).x, after.at(leg).y - before.at(leg).y);
      const double height = std::max(before.at(leg).z, after.at(leg).z);
      contact.drag += height < 0.003 ? slide : 0.0;
      contact.fastest = height < 0.0001 ? Most(contact.fastest, slide / kFine) : contact.fastest;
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
        highest = Most(highest, foot.z);
        lowest = Least(lowest, foot.z);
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
          reach = Most(reach, walker.Reach());
          fastest = Most(fastest, walker.LongestMove(before) / kTick);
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
      hardest = Most(hardest, speed - before);
      backwards = tick < 700 ? Least(backwards, speed) : backwards;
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
      longest = Most(longest, walker.Reach());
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
          margin = Least(margin, walker.Margin());
          reach = Most(reach, walker.Reach());
          fastest = Most(fastest, walker.LongestMove(before) / kTick);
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

// --- another step ----------------------------------------------------------------

constexpr double kLong{0.12};
constexpr double kShort{0.02};
constexpr double kLow{0.01};
constexpr double kHigh{0.05};
/** @brief How fast the base goes with steps of 0.06, as EachGaitHasItsSpeed has it, and a little more. */
constexpr std::array<double, 3> kTopSpeeds{0.0402, 0.0302, 0.0122};

/** @brief What must hold whatever the step does: no foot jumps or slides, and the base neither. */
struct Smoothness {
  double reach{0.0};   /**< Furthest a foot was from its rest, over the ground. */
  double fastest{0.0}; /**< Of a foot, seen from the base, metres a second. */
  double slide{0.0};   /**< Furthest a standing foot went in the world in one tick. */
  double hurry{0.0};   /**< Of the base, metres a second: a jump would be far above any speed. */
  double lowest{0.0};
  double highest{0.0};
};

template <typename Change>
Smoothness Watch(Walker* t_walker, const Drive& t_way, const int t_ticks, const Change& t_change) {
  Smoothness seen;
  for (int tick = 0; tick < t_ticks; ++tick) {
    t_change(tick);
    const auto feet = t_walker->engine.feet();
    const auto world = t_walker->World();
    const auto was = t_walker->InTheAir();
    const Pose2 base = t_walker->engine.base();
    t_walker->engine.Advance(t_way, kTick);
    const auto now = t_walker->World();
    for (std::size_t leg = 0; leg < kLegCount; ++leg) {
      if (!was.contains(leg) && !t_walker->engine.stepping(leg)) {
        seen.slide = Most(seen.slide, Distance(world.at(leg), now.at(leg)));
      }
      seen.lowest = Least(seen.lowest, now.at(leg).z);
      seen.highest = Most(seen.highest, now.at(leg).z);
    }
    seen.hurry =
        Most(seen.hurry, std::hypot(t_walker->engine.base().x - base.x, t_walker->engine.base().y - base.y) / kTick);
    seen.reach = Most(seen.reach, t_walker->Reach());
    seen.fastest = Most(seen.fastest, t_walker->LongestMove(feet) / kTick);
  }
  return seen;
}

/** @brief The length of the steps as somebody beside the robot measures it: from the furthest reach. */
double MeasuredLength(Walker* t_walker, const Drive& t_way) {
  return 2.0 * Watch(t_walker, t_way, 600, [](int /*tick*/) {}).reach;
}

TEST(GaitStep, ANewLengthCountsAtOnceAndIsWalkedWithSoonAfter) {
  for (const std::size_t gait : kEveryGait) {
    for (const double length : {kShort, kLong}) {
      for (const double seconds : {3.0, 3.3, 4.1, 5.6}) {
        const std::string label = Name(gait) + " to " + std::to_string(length) + " after " + std::to_string(seconds);
        Walker walker{gait};
        walker.Run(seconds, {.ahead = 1.0});
        walker.engine.SetStepLength(length);
        EXPECT_EQ(walker.engine.step_length(), length) << label;
        // One round of the legs, and the time of a step for the base to get there.
        const double round = Settings().swing_time / kGaits.at(gait).swing;
        walker.Run(round + Settings().swing_time, {.ahead = 1.0});
        const double from = walker.engine.base().x;
        walker.Run(1.0, {.ahead = 1.0});
        EXPECT_NEAR(walker.engine.base().x - from, length / (round * (1.0 - kGaits.at(gait).swing)), 0.0002) << label;
        walker.Run(round, {.ahead = 1.0});
        EXPECT_NEAR(MeasuredLength(&walker, {.ahead = 1.0}), length, 0.12 * length) << label;
      }
    }
  }
}

TEST(GaitStep, NothingJumpsWhenTheLengthChangesInTheMiddleOfAStep) {
  for (const std::size_t gait : kEveryGait) {
    for (const Drive& way : kWays) {
      for (const double length : {kShort, kLong}) {
        for (const int moment : {0, 7, 13, 29, 41}) {
          const std::string label = Name(gait) + " to " + std::to_string(length) + " at " + std::to_string(moment);
          Walker walker{gait};
          walker.Run(12.0, way);
          const auto seen = Watch(&walker, way, 900, [&](const int t_tick) {
            if (t_tick == moment) {
              walker.engine.SetStepLength(length);
            }
          });
          // As NoFootJumpsOrLeavesItsStepWhenTheStickJumpsAbout has it for a step of 0.06.
          const double longest = std::max(length, 0.06);
          EXPECT_LT(seen.reach, 0.037 / 0.06 * longest) << label;
          EXPECT_LT(seen.fastest, 0.225 / 0.06 * longest) << label;
          EXPECT_LT(seen.slide, 1e-9) << label;
          EXPECT_EQ(seen.lowest, 0.0) << label;
          EXPECT_LT(seen.hurry, kTopSpeeds.at(gait) / 0.06 * longest) << label;
        }
      }
    }
  }
}

/** @brief How much the speed of the base changed from one tick to the next, at worst, in m/s. */
struct Lurch {
  double faster{0.0};
  double slower{0.0};
};

/**
 * @brief Walk on through a change of the length, and measure what the base does to the speed.
 *
 * A turn is measured at the foot furthest out, so that the bound of the way holds for it, too.
 */
Lurch LurchOf(Walker* t_walker, const Drive& t_way, const double t_length) {
  constexpr double kWidest{0.1963};
  const auto speeds = [&] {
    const Pose2 before = t_walker->engine.base();
    t_walker->engine.Advance(t_way, kTick);
    const Pose2 after = t_walker->engine.base();
    return std::array{std::hypot(after.x - before.x, after.y - before.y) / kTick,
                      std::abs(after.yaw - before.yaw) * kWidest / kTick};
  };
  Lurch lurch;
  auto last = speeds();
  t_walker->engine.SetStepLength(t_length);
  for (int tick = 0; tick < 500; ++tick) {
    const auto now = speeds();
    for (std::size_t kind = 0; kind < now.size(); ++kind) {
      lurch.faster = Most(lurch.faster, now.at(kind) - last.at(kind));
      lurch.slower = Most(lurch.slower, last.at(kind) - now.at(kind));
    }
    last = now;
  }
  return lurch;
}

// From nothing to the speed of the longest step takes the time of a step at least, and the way back too.
TEST(GaitStep, ANewLengthNeverMakesTheBaseLurch) {
  for (const WalkSettings& settings : {Settings(), Shipped()}) {
    const auto& [least, most] = settings.limits.length;
    for (const std::size_t gait : kEveryGait) {
      const double swing = kGaits.at(gait).swing;
      const double top_per_length = swing / (1.0 - swing) / settings.swing_time;
      for (const Drive& way : kWays) {
        for (const auto& [from, to] : {std::pair{least, most}, {most, least}, {most * 0.9, most}, {most, most * 0.9}}) {
          Lurch worst;
          for (int moment = 0; moment < 100; moment += 3) {
            WalkSettings begun = settings;
            begun.step_length = from;
            Walker walker{gait, 1.0, begun};
            walker.Run(12.0 + (moment * kTick), way);
            const Lurch lurch = LurchOf(&walker, way, to);
            worst.faster = Most(worst.faster, lurch.faster);
            worst.slower = Most(worst.slower, lurch.slower);
            EXPECT_EQ(walker.engine.step_length(), to);
          }
          // The speed goes in steps, which end where a foot lifts or lands and not with the tick: a quarter more.
          // A turn is a little uneven by itself, with nothing changed.
          const double ramps = way.turn == 0.0 ? 1.3 : 2.5;
          const double bound = ramps * most * top_per_length * kTick / settings.swing_time;
          const std::string label = Name(gait) + " from " + std::to_string(from) + " to " + std::to_string(to) +
                                    ", swing " + std::to_string(settings.swing_time) + ", way " +
                                    std::to_string(way.ahead) + " " + std::to_string(way.left) + " " +
                                    std::to_string(way.turn);
          EXPECT_LT(worst.faster, bound) << label;
          EXPECT_LT(worst.slower, bound) << label;
        }
      }
    }
  }
}

TEST(GaitStep, ALengthChosenAtRestStartsLikeAnyOther) {
  for (const std::size_t gait : kEveryGait) {
    for (const double length : {0.02, 0.05}) {
      WalkSettings begun = Shipped();
      begun.step_length = length;
      Walker always{gait, 1.0, begun};
      Walker changed{gait, 1.0, Shipped()};
      changed.engine.SetStepLength(length);
      for (int tick = 0; tick < 200; ++tick) {
        always.engine.Advance({.ahead = 1.0, .left = 0.0, .turn = 0.6}, kTick);
        changed.engine.Advance({.ahead = 1.0, .left = 0.0, .turn = 0.6}, kTick);
        ASSERT_EQ(changed.engine.base().x, always.engine.base().x) << Name(gait);
        ASSERT_EQ(changed.engine.base().yaw, always.engine.base().yaw) << Name(gait);
      }
    }
  }
}

TEST(GaitStep, AFootInTheAirKeepsItsHeightAndTheNextOneTakesTheNew) {
  for (const std::size_t gait : kEveryGait) {
    for (const double height : {kLow, kHigh}) {
      Walker walker{gait};
      Walker unchanged{gait};
      walker.Run(6.0, {.ahead = 1.0});
      unchanged.Run(6.0, {.ahead = 1.0});
      // Half way up, where another height would show most.
      while (walker.Highest() < 0.028) {
        walker.engine.Advance({.ahead = 1.0}, kTick);
        unchanged.engine.Advance({.ahead = 1.0}, kTick);
      }
      const auto begun = walker.InTheAir();
      walker.engine.SetStepHeight(height);
      EXPECT_EQ(walker.engine.step_height(), height);
      std::set<std::size_t> down;
      double fastest = 0.0;
      for (int tick = 0; tick < 600; ++tick) {
        const auto before = walker.engine.feet();
        walker.engine.Advance({.ahead = 1.0}, kTick);
        unchanged.engine.Advance({.ahead = 1.0}, kTick);
        fastest = Most(fastest, walker.LongestMove(before) / kTick);
        for (const std::size_t leg : begun) {
          if (!walker.engine.stepping(leg)) {
            down.insert(leg);
          } else if (!down.contains(leg)) {
            EXPECT_EQ(walker.engine.feet().at(leg).z, unchanged.engine.feet().at(leg).z) << Name(gait);
          }
        }
      }
      EXPECT_EQ(down, begun);
      EXPECT_LT(fastest, 0.24) << Name(gait);
      EXPECT_EQ(walker.engine.base().x, unchanged.engine.base().x) << "a height does not make the walk wait";
      const auto after = Watch(&walker, {.ahead = 1.0}, 600, [](int /*tick*/) {});
      EXPECT_NEAR(after.highest, height, 0.0015) << Name(gait);
    }
  }
}

TEST(GaitStep, AtRestANewStepCountsAtOnceAndMovesNothing) {
  for (const std::size_t gait : kEveryGait) {
    Walker walker{gait};
    walker.engine.SetStepLength(kLong);
    walker.engine.SetStepHeight(kHigh);
    EXPECT_EQ(walker.engine.step_length(), kLong);
    EXPECT_EQ(walker.engine.step_height(), kHigh);
    walker.Run(1.0, {});
    EXPECT_FALSE(walker.engine.walking());
    EXPECT_EQ(walker.Reach(), 0.0);
    EXPECT_EQ(walker.engine.base().x, 0.0);
    walker.Run(20.0, {.ahead = 1.0});
    EXPECT_NEAR(MeasuredLength(&walker, {.ahead = 1.0}), kLong, 0.12 * kLong) << Name(gait);
  }
}

TEST(GaitStep, ANewLengthWhileTurningTurnsByLongerStepsAndStaysInPlace) {
  for (const std::size_t gait : kEveryGait) {
    Walker walker{gait};
    walker.Run(12.0, {.turn = 1.0});
    const double before = walker.engine.base().yaw;
    walker.Run(12.0, {.turn = 1.0});
    const double turned = walker.engine.base().yaw - before;
    walker.engine.SetStepLength(kLong);
    walker.Run(12.0, {.turn = 1.0});
    const double start = walker.engine.base().yaw;
    walker.Run(12.0, {.turn = 1.0});
    EXPECT_NEAR((walker.engine.base().yaw - start) / turned, 2.0, 0.1) << Name(gait);
    EXPECT_NEAR(walker.engine.base().x, 0.0, 1e-9);
    EXPECT_NEAR(walker.engine.base().y, 0.0, 1e-9);
  }
}

TEST(GaitStep, TheLastOfManyChangesCountsAndNoneOfThemJumps) {
  constexpr std::array<double, 5> kLengths{kLong, kShort, 0.06, 0.1, kShort};
  for (const std::size_t gait : kEveryGait) {
    for (const int hold : {1, 5, 17, 60}) {
      const std::string label = Name(gait) + ", every " + std::to_string(hold) + " ticks";
      Walker walker{gait};
      walker.Run(6.0, {.ahead = 1.0});
      const auto seen = Watch(&walker, {.ahead = 1.0}, 1500, [&](const int t_tick) {
        if (t_tick % hold == 0 && t_tick < 1000) {
          const auto turn = static_cast<std::size_t>(t_tick / hold) % kLengths.size();
          walker.engine.SetStepLength(kLengths.at(turn));
          walker.engine.SetStepHeight(turn % 2 == 0 ? kLow : kHigh);
        } else if (t_tick == 1000) {
          walker.engine.SetStepLength(0.1);
        }
      });
      EXPECT_LT(seen.reach, 0.037 * 2.0) << label;
      EXPECT_LT(seen.fastest, 0.45) << label;
      EXPECT_LT(seen.slide, 1e-9) << label;
      EXPECT_LT(seen.hurry, kTopSpeeds.at(gait) * 2.0) << label;
      EXPECT_EQ(walker.engine.step_length(), 0.1) << label;
      walker.Run(20.0, {.ahead = 1.0});
      EXPECT_NEAR(MeasuredLength(&walker, {.ahead = 1.0}), 0.1, 0.012) << label;
      walker.Run(8.0, {});
      EXPECT_FALSE(walker.engine.walking()) << label;
      EXPECT_LT(walker.Reach(), 1e-8) << label;
    }
  }
}

// A sender repeats itself until it sees what it asked for.
TEST(GaitStep, TheSameStepAgainChangesNothing) {
  for (const std::size_t gait : kEveryGait) {
    Walker told{gait};
    Walker left_alone{gait};
    for (int tick = 0; tick < 500; ++tick) {
      told.engine.SetStepLength(0.06);
      told.engine.SetStepHeight(0.03);
      told.engine.Advance({.ahead = 1.0}, kTick);
      left_alone.engine.Advance({.ahead = 1.0}, kTick);
      ASSERT_EQ(told.engine.base().x, left_alone.engine.base().x) << Name(gait) << " tick " << tick;
      ASSERT_EQ(told.LongestMove(left_alone.engine.feet()), 0.0) << Name(gait) << " tick " << tick;
    }
  }
}

// The lifts that were left out in between must not leave a leg behind.
TEST(GaitStep, AChangeThatIsTakenBackWalksOn) {
  for (const std::size_t gait : kEveryGait) {
    Walker walker{gait};
    walker.Run(6.1, {.ahead = 1.0});
    const auto seen = Watch(&walker, {.ahead = 1.0}, 600, [&walker](const int t_tick) {
      if (t_tick < 2) {
        walker.engine.SetStepLength(t_tick == 0 ? kLong : 0.06);
      }
    });
    EXPECT_LT(seen.reach, 0.037) << Name(gait);
    // For one tick it was on its way to the speed of the longer steps, as fast as it may.
    EXPECT_LT(seen.hurry, kTopSpeeds.at(gait) * (1.0 + (kLong * kTick / 0.06))) << Name(gait);
    EXPECT_EQ(walker.engine.step_length(), 0.06);
  }
}

TEST(GaitStep, ANewLengthDoesNotHurryANewGait) {
  Walker walker{kRipple};
  walker.Run(6.0, {.ahead = 1.0});
  walker.engine.SetStepLength(kLong);
  walker.engine.Select(kTripod);
  EXPECT_EQ(walker.engine.step_length(), kLong);
  auto was = walker.InTheAir();
  const auto seen = Watch(&walker, {.ahead = 1.0}, 600, [&walker, &was](int /*tick*/) {
    if (walker.engine.current() == kRipple) {
      EXPECT_TRUE(std::ranges::includes(was, walker.InTheAir())) << "it lifts a foot of the old gait";
      was = walker.InTheAir();
    }
  });
  EXPECT_EQ(walker.engine.current(), kTripod);
  EXPECT_LT(seen.reach, 0.037 * 2.0);
  EXPECT_LT(seen.fastest, 0.45);
  EXPECT_LT(seen.slide, 1e-9);
}

TEST(GaitStep, LettingGoRightAfterAChangePutsEveryFootDown) {
  for (const std::size_t gait : kEveryGait) {
    for (const double length : {kShort, kLong}) {
      Walker walker{gait};
      walker.Run(5.3, {.ahead = 1.0});
      walker.engine.SetStepLength(length);
      walker.Run(9.0, {});
      EXPECT_FALSE(walker.engine.walking()) << Name(gait);
      EXPECT_LT(walker.Reach(), 1e-8) << Name(gait);
      EXPECT_EQ(walker.engine.step_length(), length);
    }
  }
}

TEST(GaitStep, OutsideTheLimitsIsRefusedAndNotClamped) {
  GaitEngine engine{Settings()};
  const double nan = std::numeric_limits<double>::quiet_NaN();
  const double infinite = std::numeric_limits<double>::infinity();
  for (const double bad : {0.0, -0.06, 0.0199, 0.1201, 6.0, nan, infinite, -infinite}) {
    EXPECT_THROW(engine.SetStepLength(bad), std::invalid_argument) << bad;
    EXPECT_EQ(engine.step_length(), 0.06);
  }
  for (const double bad : {0.0, -0.03, 0.0099, 0.0501, 3.0, nan, infinite, -infinite}) {
    EXPECT_THROW(engine.SetStepHeight(bad), std::invalid_argument) << bad;
    EXPECT_EQ(engine.step_height(), 0.03);
  }
  for (const double good : {kShort, kLong}) {
    engine.SetStepLength(good);
    EXPECT_EQ(engine.step_length(), good) << "the ends are allowed";
  }
  for (const double good : {kLow, kHigh}) {
    engine.SetStepHeight(good);
    EXPECT_EQ(engine.step_height(), good) << "the ends are allowed";
  }
}

TEST(GaitStep, RefusesLimitsItCannotKeepTo) {
  using hexapod::gait::Range;
  const auto refused = [](const Range& t_length, const Range& t_height) {
    WalkSettings settings = Settings();
    settings.limits = {.length = t_length, .height = t_height};
    try {
      const GaitEngine engine{settings};
    } catch (const std::invalid_argument&) {
      return true;
    }
    return false;
  };
  const Range length = Settings().limits.length;
  const Range height = Settings().limits.height;
  const double nan = std::numeric_limits<double>::quiet_NaN();
  EXPECT_FALSE(refused(length, height));
  EXPECT_FALSE(refused({.least = 0.06, .most = 0.06}, {.least = 0.03, .most = 0.03})) << "one step only";
  EXPECT_FALSE(refused({.least = 0.02, .most = hexapod::gait::kLongestStep}, height));
  for (const Range& bad :
       {Range{}, Range{.least = 0.0, .most = 0.1}, Range{.least = -0.1, .most = 0.1}, Range{.least = 0.1, .most = 0.02},
        Range{.least = 0.02, .most = 0.21}, Range{.least = nan, .most = 0.1}, Range{.least = 0.02, .most = nan},
        Range{.least = 0.07, .most = 0.1}, Range{.least = 0.02, .most = 0.05}}) {
    EXPECT_TRUE(refused(bad, height)) << bad.least << " to " << bad.most;
  }
  for (const Range& bad : {Range{}, Range{.least = 0.05, .most = 0.01}, Range{.least = 0.01, .most = 0.11},
                           Range{.least = 0.04, .most = 0.05}, Range{.least = 0.01, .most = 0.02}}) {
    EXPECT_TRUE(refused(length, bad)) << bad.least << " to " << bad.most;
  }
}

// --- another pace while it runs -------------------------------------------------

TEST(GaitPace, AFootGoesTheSameWayWhateverThePaceIsAndWhereverItChanges) {
  for (std::size_t gait = 0; gait < kGaits.size(); ++gait) {
    // Ticks chosen so that each walk has had the same time of its own, the pace included.
    Walker steady{gait, 1.0, Shipped()};
    Walker changing{gait, 1.0, Shipped()};
    const Drive drive{.ahead = 1.0, .turn = 0.3};
    // At full speed first: while it rises, the way depends a little on how the time is cut into calls.
    steady.Run(2.0, drive);
    changing.Run(2.0, drive);
    for (int step = 0; step < 400; ++step) {
      steady.engine.Advance(drive, kTick);
      const double pace = std::array{0.5, 2.0, 0.05, 1.0}.at(static_cast<std::size_t>(step / 7 % 4));
      changing.engine.SetPace(pace);
      const int ticks = pace < 1.0 ? static_cast<int>(std::lround(1.0 / pace)) : 1;
      for (int tick = 0; tick < ticks; ++tick) {
        changing.engine.Advance(drive, kTick / pace / ticks);
      }
      for (std::size_t leg = 0; leg < kLegCount; ++leg) {
        ASSERT_LT(Distance(steady.engine.feet().at(leg), changing.engine.feet().at(leg)), 1e-6)
            << Name(gait) << ", leg " << leg << ", step " << step;
      }
    }
  }
}

TEST(GaitPace, SlowerInTheMiddleOfAWalkThrowsNoFoot) {
  for (std::size_t gait = 0; gait < kGaits.size(); ++gait) {
    for (const auto& [from, to] : std::vector<std::pair<double, double>>{{1.0, 0.5}, {2.0, 0.5}, {2.0, 0.05}}) {
      for (int moment = 0; moment < 40; ++moment) {
        Walker walker{gait, from, Shipped()};
        walker.Run(2.0 + (moment * kTick), {.ahead = 1.0});
        walker.engine.SetPace(to);
        for (int tick = 0; tick < 200; ++tick) {
          walker.engine.Advance({.ahead = 1.0}, kTick);
          ASSERT_LT(walker.Reach(), 0.063) << Name(gait) << " from " << from << " to " << to << " at " << moment;
        }
      }
    }
  }
}

// --- a slider that is dragged ----------------------------------------------------

/** @brief The place of a slider that goes from its least to its most and back in so many changes. */
double Dragged(const hexapod::gait::Range& t_range, const int t_change, const int t_changes) {
  const double share = 1.0 - std::abs((2.0 * t_change / t_changes) - 1.0);
  return t_range.least + ((t_range.most - t_range.least) * share);
}

/** @brief Which sliders are dragged at once. */
struct Hand {
  std::string name;
  bool length{false};
  bool height{false};
  bool speed{false};
};

constexpr hexapod::gait::Range kPaces{.least = GaitEngine::kMinPace, .most = GaitEngine::kMaxPace};

/** @brief Drag over the whole range and back, with a change every 120 ms: the viewer sends one every 125 at the most.
 */
Smoothness DragAcross(Walker* t_walker, const Drive& t_way, const Hand& t_hand,
                      const hexapod::gait::StepLimits& t_limits) {
  constexpr int kTicksApart{6};
  constexpr int kChanges{40};
  const auto move = [&](const int t_tick) {
    if (t_tick % kTicksApart != 0) {
      return;
    }
    const int change = t_tick / kTicksApart;
    if (t_hand.length) {
      t_walker->engine.SetStepLength(Dragged(t_limits.length, change, kChanges));
    }
    if (t_hand.height) {
      t_walker->engine.SetStepHeight(Dragged(t_limits.height, change, kChanges));
    }
    if (t_hand.speed) {
      t_walker->engine.SetPace(Dragged(kPaces, change, kChanges));
    }
  };
  return Watch(t_walker, t_way, (kTicksApart * kChanges) + 1, move);
}

/** @brief Let go at the least of what was dragged: that is walked with a second later, and it walks on. */
void ExpectTheLastValue(Walker* t_walker, const Drive& t_way, const Hand& t_hand, const std::string& t_label) {
  const WalkSettings shipped = Shipped();
  if (t_hand.speed) {
    EXPECT_EQ(t_walker->engine.pace(), kPaces.least) << t_label;
    // At the slowest pace a step takes twenty times as long.
    t_walker->engine.SetPace(1.0);
  }
  t_walker->Run(1.0, t_way);
  EXPECT_EQ(t_walker->engine.step_length(), t_hand.length ? shipped.limits.length.least : shipped.step_length)
      << t_label;
  const auto place = [t_walker] {
    const Pose2 base = t_walker->engine.base();
    return base.x + base.y + base.yaw;
  };
  const double from = place();
  t_walker->Run(3.0, t_way);
  EXPECT_NE(place(), from) << t_label << ": it walks on";
}

TEST(GaitDrag, AcrossTheWholeRangeNoFootJumpsAndTheLastValueIsWalkedWith) {
  const std::vector<Hand> hands{{.name = "length", .length = true},
                                {.name = "height", .height = true},
                                {.name = "speed", .speed = true},
                                {.name = "all three", .length = true, .height = true, .speed = true}};
  const WalkSettings shipped = Shipped();
  for (const std::size_t gait : kEveryGait) {
    for (const Hand& hand : hands) {
      for (const Drive& way : kWays) {
        const std::string label = Name(gait) + ", " + hand.name + ", way " + std::to_string(way.ahead) + " " +
                                  std::to_string(way.left) + " " + std::to_string(way.turn);
        Walker walker{gait, 1.0, shipped};
        walker.Run(3.1, way);
        const auto seen = DragAcross(&walker, way, hand, shipped.limits);
        // The bounds of NothingJumpsWhenTheLengthChangesInTheMiddleOfAStep, for these steps and this pace.
        const double length = shipped.step_length;
        const double hurry = (hand.speed ? kPaces.most : 1.0) / shipped.swing_time;
        EXPECT_LT(seen.reach, 0.037 / 0.06 * length) << label;
        EXPECT_LT(seen.fastest, 0.225 / 0.06 * length * hurry) << label;
        EXPECT_LT(seen.slide, 1e-9) << label;
        EXPECT_EQ(seen.lowest, 0.0) << label;
        EXPECT_LE(seen.highest, shipped.limits.height.most + 1e-9) << label;
        EXPECT_LT(seen.hurry, kTopSpeeds.at(gait) / 0.06 * length * hurry) << label;
        ExpectTheLastValue(&walker, way, hand, label);
      }
    }
  }
}

/** @brief Ways to ask for another length again and again, each a length for a moment in seconds. */
struct Wish {
  std::string name;
  double (*length)(const hexapod::gait::Range& t_range, double t_seconds);
  double share{0.75}; /**< Of the way the lengths asked for would give: what the base has to go at least. */
};

const std::vector<Wish> kWishes{
    {.name = "up and down",
     .length = [](const hexapod::gait::Range& t_range,
                  const double t_seconds) { return Dragged(t_range, static_cast<int>(t_seconds / 0.12) % 26, 26); }},
    {.name = "up, and again",
     .length = [](const hexapod::gait::Range& t_range,
                  const double t_seconds) { return Dragged(t_range, static_cast<int>(t_seconds / 0.12) % 26, 52); }},
    {.name = "down, and again",
     .length =
         [](const hexapod::gait::Range& t_range, const double t_seconds) {
           return Dragged(t_range, 26 + (static_cast<int>(t_seconds / 0.12) % 26), 52);
         }},
    // Nobody drags like this, but ten commands a second are let through.
    {.name = "from end to end",
     .length =
         [](const hexapod::gait::Range& t_range, const double t_seconds) {
           return static_cast<int>(t_seconds / 0.1) % 2 == 0 ? t_range.least : t_range.most;
         },
     .share = 0.65}};

std::string Label(const std::size_t t_gait, const Drive& t_way, const std::string& t_what) {
  return Name(t_gait) + ", " + t_what + ", way " + std::to_string(t_way.ahead) + " " + std::to_string(t_way.left) +
         " " + std::to_string(t_way.turn);
}

/** @brief A walk at full speed with this length, in the middle of its steps. */
Walker WalkingWith(const std::size_t t_gait, const Drive& t_way, const double t_length) {
  WalkSettings settings = Shipped();
  settings.step_length = t_length;
  Walker walker{t_gait, 1.0, settings};
  walker.Run(6.1, t_way);
  return walker;
}

/** @brief How far the base goes in one tick, a turn counted at the foot furthest out. */
double Progress(Walker* t_walker, const Drive& t_way) {
  constexpr double kWidest{0.1963};
  const Pose2 before = t_walker->engine.base();
  t_walker->engine.Advance(t_way, kTick);
  const Pose2 after = t_walker->engine.base();
  return std::hypot(after.x - before.x, after.y - before.y) + (std::abs(after.yaw - before.yaw) * kWidest);
}

// The owner drags the slider and wants the walk to follow. Two bounds: at no moment is it slower than a walk with
// the least length of the range, and over the drag it goes most of the way the lengths asked for would give.
TEST(GaitDrag, TheBaseGoesOnWalkingAndFollowsTheLength) {
  constexpr int kTicks{470};  // three times up and down
  for (const std::size_t gait : kEveryGait) {
    for (const Drive& way : kWays) {
      Walker shortest = WalkingWith(gait, way, Shipped().limits.length.least);
      double least = std::numeric_limits<double>::infinity();
      double way_of_the_shortest = 0.0;
      for (int tick = 0; tick < kTicks; ++tick) {
        const double progress = Progress(&shortest, way);
        least = Least(least, progress);
        way_of_the_shortest += progress;
      }
      for (const auto& [name, length, share] : kWishes) {
        const std::string label = Label(gait, way, name);
        Walker walker = WalkingWith(gait, way, Shipped().step_length);
        double slowest = std::numeric_limits<double>::infinity();
        double gone = 0.0;
        double asked = 0.0;
        for (int tick = 0; tick < kTicks; ++tick) {
          const double now = length(Shipped().limits.length, tick * kTick);
          walker.engine.SetStepLength(now);
          const double progress = Progress(&walker, way);
          slowest = Least(slowest, progress);
          gone += progress;
          asked += now / Shipped().limits.length.least * way_of_the_shortest / kTicks;
        }
        EXPECT_GT(slowest, 0.99 * least) << label;
        EXPECT_GT(gone, share * asked) << label;
        EXPECT_LT(gone, 1.1 * asked) << label;
      }
    }
  }
}

/** @brief Every foot that lands in a walk: where, from its rest, and with which length it had lifted. */
template <typename Visitor>
void ForEveryLanding(Walker* t_walker, const Drive& t_way, const Wish* t_wish, const Visitor& t_visit) {
  constexpr double kFine{0.002};
  std::array<std::optional<double>, kLegCount> lifted_with{};
  for (int tick = 0; tick < 3000; ++tick) {
    if (t_wish != nullptr) {
      t_walker->engine.SetStepLength(t_wish->length(t_walker->engine.limits().length, tick * kFine));
    }
    const auto was = t_walker->InTheAir();
    t_walker->engine.Advance(t_way, kFine);
    for (std::size_t leg = 0; leg < kLegCount; ++leg) {
      if (t_walker->engine.stepping(leg) && !was.contains(leg)) {
        lifted_with.at(leg) = t_walker->engine.step_length();
      } else if (!t_walker->engine.stepping(leg) && was.contains(leg) && lifted_with.at(leg)) {
        t_visit(leg, t_walker->engine.feet().at(leg), *lifted_with.at(leg));
      }
    }
  }
}

TEST(GaitDrag, AFootLandsWhereItWasGoingWhenItLifted) {
  const double longest = Shipped().step_length;
  for (const std::size_t gait : kEveryGait) {
    for (const Drive& way : kWays) {
      // Where each leg comes down, seen from the base, in a walk whose length nobody changes.
      std::array<FootOffset, kLegCount> places{};
      Walker steady = WalkingWith(gait, way, longest);
      ForEveryLanding(&steady, way, nullptr,
                      [&places](const std::size_t t_leg, const FootOffset& t_foot, const double /*length*/) {
                        places.at(t_leg) = t_foot;
                      });
      for (const Wish& wish : kWishes) {
        Walker walker = WalkingWith(gait, way, longest);
        double furthest_off = 0.0;
        int landings = 0;
        ForEveryLanding(
            &walker, way, &wish, [&](const std::size_t t_leg, const FootOffset& t_foot, const double t_length) {
              const FootOffset& place = places.at(t_leg);
              const double share = t_length / longest;
              furthest_off =
                  Most(furthest_off, Distance(t_foot, {.x = place.x * share, .y = place.y * share, .z = 0.0}));
              ++landings;
            });
        EXPECT_GT(landings, 6) << Label(gait, way, wish.name);
        // What the ground runs under a foot in the rest of the tick it lands in.
        EXPECT_LT(furthest_off, 0.0006) << Label(gait, way, wish.name);
      }
    }
  }
}

TEST(GaitDrag, HoweverTheLengthIsAskedForNoFootSlidesOrJumpsAndTheBaseDoesNotLurch) {
  const WalkSettings shipped = Shipped();
  const double most = shipped.limits.length.most;
  for (const std::size_t gait : kEveryGait) {
    const double swing = kGaits.at(gait).swing;
    const double most_a_tick = most * swing / (1.0 - swing) / shipped.swing_time * kTick / shipped.swing_time;
    for (const Drive& way : kWays) {
      for (const auto& [name, length, share] : kWishes) {
        const std::string label = Label(gait, way, name);
        Walker walker = WalkingWith(gait, way, shipped.step_length);
        const auto seen = Watch(&walker, way, 900, [&, ask = length](const int t_tick) {
          walker.engine.SetStepLength(ask(shipped.limits.length, t_tick * kTick));
        });
        EXPECT_LT(seen.slide, 1e-9) << label;
        EXPECT_LT(seen.reach, 0.063) << label;
        EXPECT_LT(seen.fastest, 0.225 / 0.06 * most / shipped.swing_time) << label;

        Walker again = WalkingWith(gait, way, shipped.step_length);
        double last = Progress(&again, way);
        double lurch = 0.0;
        double margin = std::numeric_limits<double>::infinity();
        for (int tick = 0; tick < 900; ++tick) {
          again.engine.SetStepLength(length(shipped.limits.length, tick * kTick));
          const double progress = Progress(&again, way);
          lurch = Most(lurch, std::abs(progress - last) / kTick);
          last = progress;
          margin = Least(margin, again.Margin());
        }
        // From one tick to the next, as ANewLengthNeverMakesTheBaseLurch has it for a straight way.
        EXPECT_LT(lurch, (way.turn == 0.0 ? 1.3 : 1.5) * most_a_tick) << label;
        // With steps of different lengths the feet stand less evenly. Found for these ways and drags, not a limit of
        // the walk: a wider search in doc/gait.md found less.
        EXPECT_GT(margin, 0.025) << label;
      }
    }
  }
}

TEST(GaitDrag, ThePaceChangesWhenAFootIsSomewhereAndNeverWhere) {
  for (const std::size_t gait : kEveryGait) {
    for (const Wish& wish : kWishes) {
      Walker usual = WalkingWith(gait, {.ahead = 1.0, .turn = 0.3}, Shipped().step_length);
      Walker slow = usual;
      slow.engine.SetPace(0.5);
      for (int tick = 0; tick < 500; ++tick) {
        const double length = wish.length(Shipped().limits.length, tick * kTick);
        usual.engine.SetStepLength(length);
        slow.engine.SetStepLength(length);
        usual.engine.Advance({.ahead = 1.0, .turn = 0.3}, kTick);
        slow.engine.Advance({.ahead = 1.0, .turn = 0.3}, 2.0 * kTick);
        ASSERT_LT(slow.LongestMove(usual.engine.feet()), 1e-9) << Name(gait) << ", " << wish.name << ", " << tick;
        ASSERT_NEAR(slow.engine.base().x, usual.engine.base().x, 1e-9) << Name(gait) << ", " << wish.name;
      }
    }
  }
}

TEST(GaitDrag, AStickThrownAboutMeanwhileNeitherSlidesAFootNorKeepsTheBase) {
  const std::vector<Drive> sticks{{.ahead = 1.0}, {.ahead = -1.0},
                                  {.left = 1.0},  {.turn = -1.0},
                                  {.ahead = 0.1}, {},
                                  {.turn = 1.0},  {.ahead = 1.0, .left = -1.0}};
  for (const std::size_t gait : kEveryGait) {
    for (const Wish& wish : kWishes) {
      for (const int hold : {3, 7, 17, 41}) {
        const std::string label = Name(gait) + ", " + wish.name + ", held for " + std::to_string(hold);
        Walker walker = WalkingWith(gait, {.ahead = 1.0}, Shipped().step_length);
        for (int tick = 0; tick < 3000; ++tick) {
          walker.engine.SetStepLength(wish.length(Shipped().limits.length, tick * kTick));
          const auto before = walker.engine.feet();
          const auto seen =
              Watch(&walker, sticks.at(static_cast<std::size_t>(tick / hold) % sticks.size()), 1, [](int /*tick*/) {});
          ASSERT_LT(seen.slide, 1e-9) << label << ", tick " << tick;
          ASSERT_LT(seen.reach, 0.063) << label << ", tick " << tick;
          ASSERT_LT(walker.LongestMove(before) / kTick, 0.225 / 0.06 * 0.10 / Shipped().swing_time) << label;
        }
        walker.engine.SetStepLength(Shipped().limits.length.least);
        walker.Run(3.0, {.ahead = 1.0});
        const Pose2 from = walker.engine.base();
        walker.Run(1.0, {.ahead = 1.0});
        const Pose2& end = walker.engine.base();
        const double usual = Shipped().limits.length.least / 0.06 * kTopSpeeds.at(gait) / Shipped().swing_time;
        EXPECT_NEAR(std::hypot(end.x - from.x, end.y - from.y), usual, 0.02 * usual) << label;
      }
    }
  }
}

/** @brief Throw the length from end to end every `t_flip` ticks, and go to the next gait every `t_hold`. */
void DragWithNewGaits(Walker* t_walker, const Drive& t_way, const int t_flip, const int t_hold) {
  const auto& [least, most] = t_walker->engine.limits().length;
  for (int tick = 0; tick < 1200; ++tick) {
    t_walker->engine.SetStepLength(tick / t_flip % 2 == 0 ? least : most);
    if (tick % t_hold == 0) {
      t_walker->engine.Select(hexapod::gait::FollowingGait(t_walker->engine.selected()));
    }
    const auto seen = Watch(t_walker, t_way, 1, [](int /*tick*/) {});
    ASSERT_TRUE(t_walker->IsFinite()) << "tick " << tick;
    ASSERT_LT(seen.slide, 1e-9) << "tick " << tick;
    ASSERT_LT(seen.reach, 0.063) << "tick " << tick;
  }
}

TEST(GaitDrag, WithNewGaitsMeanwhileEveryFootIsSomewhereAndNoneSlides) {
  // A new gait lets a standing foot run out of its reach, which leaves the base no length to go by.
  for (const std::size_t gait : kEveryGait) {
    for (const Drive& way : kWays) {
      for (const int flip : {7, 13, 25}) {
        for (const int hold : {31, 47, 63}) {
          SCOPED_TRACE(Label(gait, way, "from end to end every " + std::to_string(flip) + " ticks") +
                       ", another gait every " + std::to_string(hold));
          Walker walker = WalkingWith(gait, way, Shipped().step_length);
          DragWithNewGaits(&walker, way, flip, hold);
        }
      }
    }
  }
}

TEST(Watching, AValueThatIsNoNumberIsNotDropped) {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  for (const auto& [seen, value] : {std::pair{0.1, nan}, std::pair{nan, 0.1}}) {
    EXPECT_FALSE(Most(seen, value) < 1.0);
    EXPECT_FALSE(Least(seen, value) > 0.0);
  }
  EXPECT_EQ(Most(0.1, 0.2), 0.2);
  EXPECT_EQ(Least(0.1, 0.2), 0.1);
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

/**
 * @file test_motion_limiter.cpp
 * @brief Unit tests for the planner that decides which motor moves, and how far.
 * Time is passed in, so nothing here waits and nothing touches the I2C bus.
 *
 * @copyright Copyright (c) 2021-2026 Francesco Argentieri
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <chrono>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <stdexcept>
#include <vector>

#include "motion_limiter.h"

namespace {

using hexapod::MotionLimiter;
using std::chrono::milliseconds;

constexpr double kSpeed{30.0};
constexpr double kTolerance{1e-9};
constexpr milliseconds kHoming{50};

/** @brief A limiter whose joints already stand at the given angles, with its own clock. */
struct Bench {
  explicit Bench(const std::vector<double>& t_start, const double t_speed = kSpeed)
      : limiter{t_start, t_speed, kHoming}, position{t_start} {
    for (std::size_t joint = 0; joint < t_start.size(); ++joint) {
      limiter.SetCommanded(joint, t_start[joint]);
    }
    Tick(milliseconds{0});
  }

  /** @brief Advance the clock, then let at most one motor move. */
  bool Tick(const milliseconds t_interval) {
    now += t_interval;
    const auto step = limiter.Next(now);
    if (!step.has_value()) {
      return false;
    }
    largest_step = std::max(largest_step, std::abs(step->angle - position.at(step->joint)));
    position.at(step->joint) = step->angle;
    ++writes[step->joint];
    return true;
  }

  MotionLimiter limiter;
  std::vector<double> position;
  std::map<std::size_t, int> writes;
  MotionLimiter::TimePoint now{std::chrono::hours{1}};
  double largest_step{0.0};
};

}  // namespace

TEST(MotionLimiter, RefusesASpeedThatIsNotPositiveAndFinite) {
  EXPECT_THROW((MotionLimiter{{90.0}, 0.0, kHoming}), std::invalid_argument);
  EXPECT_THROW((MotionLimiter{{90.0}, -1.0, kHoming}), std::invalid_argument);
  EXPECT_THROW((MotionLimiter{{90.0}, std::numeric_limits<double>::infinity(), kHoming}), std::invalid_argument);
  EXPECT_THROW((MotionLimiter{{90.0}, std::nan(""), kHoming}), std::invalid_argument);
}

TEST(MotionLimiter, StaysStillWithoutANewTarget) {
  Bench bench{{90.0, 45.0}};
  for (int tick = 0; tick < 20; ++tick) {
    EXPECT_FALSE(bench.Tick(milliseconds{50}));
  }
}

TEST(MotionLimiter, KeepsTheConfiguredSpeedWhenTicksAreShort) {
  Bench bench{{0.0}};
  bench.limiter.SetTarget(0, 180.0);
  for (int tick = 0; tick < 200; ++tick) {
    bench.Tick(milliseconds{5});
  }
  // One second at 30 degrees per second.
  EXPECT_NEAR(bench.position[0], 30.0, 0.2);
}

TEST(MotionLimiter, NoStepExceedsATenthOfASecondOfTravel) {
  Bench bench{std::vector<double>(18, 0.0)};
  for (std::size_t joint = 0; joint < 18; ++joint) {
    bench.limiter.SetTarget(joint, 180.0);
  }
  // A pass lasts 900 ms, far more than the 100 ms that may be counted.
  for (int tick = 0; tick < 200; ++tick) {
    bench.Tick(milliseconds{50});
  }
  EXPECT_NEAR(bench.largest_step, 3.0, kTolerance);
}

TEST(MotionLimiter, ALongPauseDoesNotProduceAJump) {
  Bench bench{{0.0}};
  bench.limiter.SetTarget(0, 180.0);
  bench.Tick(milliseconds{10000});
  EXPECT_LE(bench.largest_step, 3.0 + kTolerance);
}

TEST(MotionLimiter, JointsArriveTogetherAndExactly) {
  Bench bench{{0.0, 90.0, 50.0}};
  bench.limiter.SetTarget(0, 60.0);
  bench.limiter.SetTarget(1, 60.0);
  bench.limiter.SetTarget(2, 65.0);

  while (bench.Tick(milliseconds{10})) {
    // After every whole pass the three joints have covered the same share.
    if (bench.writes[0] == bench.writes[1] && bench.writes[1] == bench.writes[2]) {
      const auto share = bench.position[0] / 60.0;
      EXPECT_NEAR((90.0 - bench.position[1]) / 30.0, share, kTolerance);
      EXPECT_NEAR((bench.position[2] - 50.0) / 15.0, share, kTolerance);
    }
  }
  EXPECT_DOUBLE_EQ(bench.position[0], 60.0);
  EXPECT_DOUBLE_EQ(bench.position[1], 60.0);
  EXPECT_DOUBLE_EQ(bench.position[2], 65.0);
}

TEST(MotionLimiter, OnlyWritesTheJointsThatMove) {
  Bench bench{{90.0, 90.0, 90.0}};
  bench.limiter.SetTarget(1, 100.0);
  while (bench.Tick(milliseconds{20})) {
  }
  EXPECT_EQ(bench.writes.count(0), 0U);
  EXPECT_GT(bench.writes[1], 0);
  EXPECT_EQ(bench.writes.count(2), 0U);
}

TEST(MotionLimiter, ANewTargetIsTakenUpByTheNextPass) {
  Bench bench{{90.0}};
  bench.limiter.SetTarget(0, 180.0);
  for (int tick = 0; tick < 10; ++tick) {
    bench.Tick(milliseconds{20});
  }
  EXPECT_GT(bench.position[0], 90.0);
  bench.limiter.SetTarget(0, 80.0);
  while (bench.Tick(milliseconds{20})) {
  }
  EXPECT_DOUBLE_EQ(bench.position[0], 80.0);
}

TEST(MotionLimiter, HoldAbandonsThePassAndForgetsTheTarget) {
  Bench bench{{0.0, 0.0, 0.0}};
  for (std::size_t joint = 0; joint < 3; ++joint) {
    bench.limiter.SetTarget(joint, 90.0);
  }
  ASSERT_TRUE(bench.Tick(milliseconds{50}));  // one motor of three has moved
  const auto held = bench.position;
  bench.limiter.Hold();
  for (int tick = 0; tick < 50; ++tick) {
    EXPECT_FALSE(bench.Tick(milliseconds{50}));
  }
  EXPECT_EQ(bench.position, held);
}

TEST(MotionLimiter, MovingAgainAfterAHoldStartsFromWhereItStopped) {
  Bench bench{{0.0}};
  bench.limiter.SetTarget(0, 90.0);
  for (int tick = 0; tick < 10; ++tick) {
    bench.Tick(milliseconds{50});
  }
  const auto held = bench.position[0];
  bench.limiter.Hold();
  bench.now += std::chrono::minutes{5};
  bench.limiter.SetTarget(0, 90.0);
  EXPECT_FALSE(bench.Tick(milliseconds{50}));  // starts the clock, moves nothing
  EXPECT_TRUE(bench.Tick(milliseconds{50}));
  EXPECT_NEAR(bench.position[0] - held, 1.5, kTolerance);
}

TEST(MotionLimiter, HomesEveryJointBeforeApproachingAPose) {
  MotionLimiter limiter{{45.0, 90.0}, kSpeed, kHoming};
  limiter.SetTarget(0, 120.0);
  EXPECT_FALSE(limiter.Homed());

  auto now = MotionLimiter::TimePoint{std::chrono::hours{1}};
  const auto first = limiter.Next(now);
  ASSERT_TRUE(first.has_value());
  EXPECT_EQ(first->joint, 0U);
  EXPECT_DOUBLE_EQ(first->angle, 45.0);
  EXPECT_FALSE(limiter.Homed());

  now += kHoming;
  const auto second = limiter.Next(now);
  ASSERT_TRUE(second.has_value());
  EXPECT_EQ(second->joint, 1U);
  EXPECT_DOUBLE_EQ(second->angle, 90.0);
  EXPECT_TRUE(limiter.Homed());

  now += kHoming;
  const auto third = limiter.Next(now);
  ASSERT_TRUE(third.has_value());
  EXPECT_EQ(third->joint, 0U);
  EXPECT_NEAR(third->angle, 46.5, kTolerance);
}

TEST(MotionLimiter, HomingKeepsItsOwnPaceHoweverFastTheTicksAre) {
  // Homing jumps at full servo speed: a short update interval must not start
  // eighteen of those jumps within a few milliseconds.
  MotionLimiter limiter{std::vector<double>(18, 90.0), kSpeed, kHoming};
  auto now = MotionLimiter::TimePoint{std::chrono::hours{1}};
  int written = 0;
  for (int tick = 0; tick < 20; ++tick) {  // 0 to 95 ms
    written += limiter.Next(now).has_value() ? 1 : 0;
    now += milliseconds{5};
  }
  EXPECT_EQ(written, 2);
}

TEST(MotionLimiter, AnInterruptedHomingResumesWithTheRemainingJoints) {
  MotionLimiter limiter{{45.0, 90.0, 90.0}, kSpeed, kHoming};
  auto now = MotionLimiter::TimePoint{std::chrono::hours{1}};
  ASSERT_TRUE(limiter.Next(now).has_value());
  limiter.Hold();
  now += std::chrono::seconds{10};
  const auto next = limiter.Next(now);
  ASSERT_TRUE(next.has_value());
  EXPECT_EQ(next->joint, 1U);
}

TEST(MotionLimiter, RefusesAnUnknownJointOrANonFiniteAngle) {
  MotionLimiter limiter{{90.0}, kSpeed, kHoming};
  EXPECT_THROW(limiter.SetTarget(1, 90.0), std::out_of_range);
  EXPECT_THROW(limiter.SetTarget(0, std::nan("")), std::invalid_argument);
}

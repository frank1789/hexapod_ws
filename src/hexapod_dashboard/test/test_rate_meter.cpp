/**
 * @file test_rate_meter.cpp
 * @brief How many messages a second arrived lately.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <chrono>
#include <stdexcept>

#include "hexapod_dashboard/rate_meter.h"

namespace {

using hexapod::dashboard::RateMeter;
using std::chrono::milliseconds;

constexpr milliseconds kWindow{1000};
constexpr milliseconds kHalfWindow{500};
/** @brief Between two messages of a topic at 50 Hz. */
constexpr milliseconds kPeriod{20};
constexpr double kFiftyHz{50.0};
constexpr int kTwoWindowsOfMessages{100};
constexpr int kBurst{5};
constexpr double kBurstOverHalfWindow{10.0};
constexpr double kTolerance{1e-9};

/** @brief Any moment: only the distances between moments count. */
RateMeter::Clock::time_point Start() { return RateMeter::Clock::time_point{} + std::chrono::hours{1}; }

TEST(RateMeter, ASilentTopicReadsZero) {
  const RateMeter meter{kWindow};
  EXPECT_EQ(meter.Rate(Start()), 0.0);
}

TEST(RateMeter, ASteadyTopicReadsItsRate) {
  RateMeter meter{kWindow};
  auto moment = Start();
  for (int message = 0; message < kTwoWindowsOfMessages; ++message) {
    moment += kPeriod;
    meter.Mark(moment);
  }
  EXPECT_NEAR(meter.Rate(moment), kFiftyHz, kTolerance);
}

TEST(RateMeter, ATopicThatStoppedFallsToZeroWithinTheWindow) {
  RateMeter meter{kWindow};
  auto moment = Start();
  for (int message = 0; message < kTwoWindowsOfMessages; ++message) {
    moment += kPeriod;
    meter.Mark(moment);
  }
  // Half a window later half of them are still counted.
  EXPECT_NEAR(meter.Rate(moment + kHalfWindow), kFiftyHz / 2.0, kTolerance);
  EXPECT_EQ(meter.Rate(moment + kWindow), 0.0);
  EXPECT_EQ(meter.Rate(moment + (2 * kWindow)), 0.0);
}

TEST(RateMeter, CountsOverTheLengthOfItsWindow) {
  RateMeter meter{kHalfWindow};
  const auto moment = Start();
  for (int message = 0; message < kBurst; ++message) {
    meter.Mark(moment);
  }
  EXPECT_NEAR(meter.Rate(moment), kBurstOverHalfWindow, kTolerance);
}

TEST(RateMeter, DoesNotCountWhatHasNotArrivedYet) {
  RateMeter meter{kWindow};
  meter.Mark(Start() + kPeriod);
  EXPECT_EQ(meter.Rate(Start()), 0.0);
}

TEST(RateMeter, RefusesAWindowWithoutALength) {
  EXPECT_THROW((RateMeter{milliseconds{0}}), std::invalid_argument);
  EXPECT_THROW((RateMeter{-kWindow}), std::invalid_argument);
}

TEST(RateMeter, RefusesAnArrivalBeforeTheLastOne) {
  RateMeter meter{kWindow};
  meter.Mark(Start() + kPeriod);
  EXPECT_THROW(meter.Mark(Start()), std::invalid_argument);
  // The refused arrival was not counted.
  EXPECT_NEAR(meter.Rate(Start() + kPeriod), 1.0, kTolerance);
}

}  // namespace

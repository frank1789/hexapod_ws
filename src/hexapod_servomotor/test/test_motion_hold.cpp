/**
 * @file test_motion_hold.cpp
 * @brief Unit tests for the latch that keeps the servos still, and for the
 * choice of the update interval. Time is passed in; no ROS, no I2C.
 *
 * @copyright Copyright (c) 2021-2026 Francesco Argentieri
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <chrono>
#include <stdexcept>

#include "motion_hold.h"
#include "write_interval.h"

namespace {

using hexapod::MotionHold;
using hexapod::WriteInterval;
using std::chrono::milliseconds;

const MotionHold::TimePoint kStart{std::chrono::hours{1}};

}  // namespace

TEST(MotionHold, HoldsAndIsNotReadyAtTheStart) {
  const MotionHold hold{milliseconds{300}};
  EXPECT_FALSE(hold.MayMove(kStart));
  EXPECT_FALSE(hold.Ready(kStart));
}

TEST(MotionHold, AfterAStartTrueDoesNotCountBeforeFalse) {
  MotionHold hold{milliseconds{300}};
  hold.NoteGate(true, kStart);
  EXPECT_FALSE(hold.MayMove(kStart));
  EXPECT_FALSE(hold.Ready(kStart));

  hold.NoteGate(false, kStart);
  EXPECT_TRUE(hold.Ready(kStart));
  EXPECT_FALSE(hold.MayMove(kStart));

  hold.NoteGate(true, kStart);
  EXPECT_TRUE(hold.MayMove(kStart));
}

TEST(MotionHold, FalseStopsAtOnceAndStaysReady) {
  MotionHold hold{milliseconds{300}};
  hold.NoteGate(false, kStart);
  hold.NoteGate(true, kStart);
  hold.NoteGate(false, kStart + milliseconds{1});
  EXPECT_FALSE(hold.MayMove(kStart + milliseconds{1}));
  EXPECT_TRUE(hold.Ready(kStart + milliseconds{1}));
}

TEST(MotionHold, AStaleGateHoldsAndLatches) {
  MotionHold hold{milliseconds{300}};
  hold.NoteGate(false, kStart);
  hold.NoteGate(true, kStart);
  EXPECT_TRUE(hold.MayMove(kStart + milliseconds{300}));
  EXPECT_FALSE(hold.MayMove(kStart + milliseconds{301}));
  EXPECT_FALSE(hold.Ready(kStart + milliseconds{301}));

  // The gate comes back still open: nothing may resume on its own.
  hold.NoteGate(true, kStart + milliseconds{400});
  EXPECT_FALSE(hold.MayMove(kStart + milliseconds{400}));
  EXPECT_FALSE(hold.Ready(kStart + milliseconds{400}));

  hold.NoteGate(false, kStart + milliseconds{500});
  hold.NoteGate(true, kStart + milliseconds{600});
  EXPECT_TRUE(hold.MayMove(kStart + milliseconds{600}));
}

TEST(MotionHold, RepeatedMessagesKeepItOpen) {
  MotionHold hold{milliseconds{300}};
  hold.NoteGate(false, kStart);
  for (int message = 0; message < 50; ++message) {
    const auto now = kStart + message * milliseconds{100};
    hold.NoteGate(true, now);
    EXPECT_TRUE(hold.MayMove(now));
  }
}

TEST(WriteInterval, ZeroAsksForTheConfiguredValue) {
  const WriteInterval interval{milliseconds{50}, milliseconds{5}};
  EXPECT_EQ(interval.Select(0), milliseconds{50});
}

TEST(WriteInterval, WithoutAFloorTheNetworkCanOnlySlowTheRobotDown) {
  const WriteInterval interval{milliseconds{50}, milliseconds{0}};
  EXPECT_EQ(interval.Floor(), milliseconds{50});
  EXPECT_EQ(interval.Select(5), milliseconds{50});
  EXPECT_EQ(interval.Select(80), milliseconds{80});
}

TEST(WriteInterval, AFloorAllowsFasterUpdatesDownToIt) {
  const WriteInterval interval{milliseconds{50}, milliseconds{10}};
  EXPECT_EQ(interval.Select(20), milliseconds{20});
  EXPECT_EQ(interval.Select(10), milliseconds{10});
  EXPECT_EQ(interval.Select(1), milliseconds{10});
}

TEST(WriteInterval, ARequestIsAlsoLimitedAtTheTop) {
  const WriteInterval interval{milliseconds{50}, milliseconds{10}};
  EXPECT_EQ(interval.Select(4000000000U), WriteInterval::kLongest);
}

TEST(WriteInterval, RefusesAConfigurationThatContradictsItself) {
  EXPECT_THROW((WriteInterval{milliseconds{0}, milliseconds{0}}), std::invalid_argument);
  EXPECT_THROW((WriteInterval{milliseconds{1001}, milliseconds{0}}), std::invalid_argument);
  EXPECT_THROW((WriteInterval{milliseconds{50}, milliseconds{-1}}), std::invalid_argument);
  EXPECT_THROW((WriteInterval{milliseconds{20}, milliseconds{50}}), std::invalid_argument);
}

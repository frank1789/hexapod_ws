/**
 * @file test_camera_watchdog.cpp
 * @brief A camera that streamed and then went silent.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <chrono>
#include <stdexcept>

#include "hexapod_perception/camera_watchdog.h"

namespace {

using hexapod::perception::StallDetector;
using std::chrono_literals::operator""s;
using std::chrono_literals::operator""ms;

const StallDetector::Clock::time_point kStart{};

TEST(StallDetector, ACameraThatNeverStreamedHasNotStalled) {
  const StallDetector detector{10s};
  EXPECT_FALSE(detector.armed());
  EXPECT_FALSE(detector.Stalled(kStart));
  EXPECT_FALSE(detector.Stalled(kStart + 3600s));
}

TEST(StallDetector, SilenceLongerThanThePatienceIsAStall) {
  StallDetector detector{10s};
  detector.Heard(kStart);
  EXPECT_TRUE(detector.armed());
  EXPECT_FALSE(detector.Stalled(kStart + 9s));
  EXPECT_FALSE(detector.Stalled(kStart + 10s));
  EXPECT_TRUE(detector.Stalled(kStart + 10s + 1ms));
}

TEST(StallDetector, EveryPictureStartsThePatienceAgain) {
  StallDetector detector{10s};
  detector.Heard(kStart);
  detector.Heard(kStart + 8s);
  EXPECT_FALSE(detector.Stalled(kStart + 17s));
  EXPECT_TRUE(detector.Stalled(kStart + 19s));
  detector.Heard(kStart + 20s);
  EXPECT_FALSE(detector.Stalled(kStart + 21s));
}

TEST(StallDetector, RefusesAPatienceThatIsNotOne) {
  EXPECT_THROW(StallDetector{0s}, std::invalid_argument);
  EXPECT_THROW(StallDetector{-1s}, std::invalid_argument);
}

}  // namespace

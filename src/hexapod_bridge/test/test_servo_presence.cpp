/**
 * @file test_servo_presence.cpp
 * @brief When the bridge may say that the robot has no servo node.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <chrono>

#include "hexapod_bridge/servo_presence.h"

namespace {

using hexapod::bridge::NameOf;
using hexapod::bridge::ServoPresence;
using hexapod::bridge::Servos;
using namespace std::chrono_literals;

constexpr ServoPresence::TimePoint kStart{};
constexpr auto kLater = kStart + 24h;

TEST(ServoPresence, AbsentOnlyOnceTheGraphWasWatched) {
  const ServoPresence servos{true, kStart};
  EXPECT_EQ(servos.Now(kStart), Servos::kUnknown);
  EXPECT_EQ(servos.Now(kStart + ServoPresence::kWatch - 1ms), Servos::kUnknown);
  EXPECT_EQ(servos.Now(kStart + ServoPresence::kWatch), Servos::kAbsent);
}

TEST(ServoPresence, SilenceAloneIsNeverAbsence) {
  const ServoPresence servos{false, kStart};
  EXPECT_EQ(servos.Now(kLater), Servos::kUnknown) << "a servo node that waits for its boards is as silent";
}

TEST(ServoPresence, OneThatWasSeenIsNeverAbsentAgain) {
  for (const bool started_without : {true, false}) {
    ServoPresence servos{started_without, kStart};
    servos.NoteSeen();
    EXPECT_EQ(servos.Now(kStart), Servos::kPresent);
    EXPECT_EQ(servos.Now(kLater), Servos::kPresent);
  }
}

TEST(ServoPresence, TheWordsAreThoseThePanelKnows) {
  EXPECT_EQ(NameOf(Servos::kUnknown), "unknown");
  EXPECT_EQ(NameOf(Servos::kAbsent), "absent");
  EXPECT_EQ(NameOf(Servos::kPresent), "present");
}

}  // namespace

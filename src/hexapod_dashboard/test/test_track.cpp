/**
 * @file test_track.cpp
 * @brief Where the walk says the base has been.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>
#include <stdexcept>

#include "hexapod_dashboard/track.h"

namespace {

using hexapod::dashboard::BasePose;
using hexapod::dashboard::RotationOfYaw;
using hexapod::dashboard::Track;
using hexapod::dashboard::TrackSettings;
using hexapod::dashboard::YawRotation;

constexpr double kStep{0.01};
constexpr double kTurn{0.05};
constexpr double kJump{0.1};
constexpr std::size_t kLength{5};
/** @brief How far the base goes between two messages: less than a step. */
constexpr double kStride{0.004};
constexpr double kTwoStrides{2.0 * kStride};
constexpr double kThreeStrides{3.0 * kStride};
constexpr double kFourStrides{4.0 * kStride};
constexpr double kSmallTurn{0.02};
constexpr double kTwoSmallTurns{2.0 * kSmallTurn};
constexpr double kThreeSmallTurns{3.0 * kSmallTurn};
constexpr double kWholeTurn{2.0 * std::numbers::pi};
constexpr double kQuarterTurn{std::numbers::pi / 2.0};
constexpr double kHalfOfRootTwo{std::numbers::sqrt2 / 2.0};
constexpr double kFarAlong{1.0};
constexpr int kManyMessages{100};
constexpr double kTolerance{1e-12};
constexpr std::size_t kTooLong{10001};

TrackSettings Settings() { return {.step_m = kStep, .turn_rad = kTurn, .jump_m = kJump, .length = kLength}; }

TEST(Track, IsEmptyUntilThereIsAPose) {
  const Track track{Settings()};
  EXPECT_TRUE(track.poses().empty());
}

TEST(Track, KeepsTheFirstPose) {
  Track track{Settings()};
  track.Add({.x = kStride, .y = -kStride, .yaw = kSmallTurn});
  ASSERT_EQ(track.poses().size(), 1U);
  EXPECT_EQ(track.poses().front().x, kStride);
  EXPECT_EQ(track.poses().front().y, -kStride);
  EXPECT_EQ(track.poses().front().yaw, kSmallTurn);
}

TEST(Track, ABaseThatStandsAddsNothing) {
  Track track{Settings()};
  for (int message = 0; message < kManyMessages; ++message) {
    track.Add({});
  }
  EXPECT_EQ(track.poses().size(), 1U);
}

TEST(Track, KeepsAPoseOnlyOnceTheBaseMovedMoreThanAStep) {
  Track track{Settings()};
  track.Add({});
  track.Add({.x = kStride});
  track.Add({.x = kTwoStrides});
  EXPECT_EQ(track.poses().size(), 1U);  // 8 mm from the one kept
  track.Add({.x = kThreeStrides});
  ASSERT_EQ(track.poses().size(), 2U);  // 12 mm
  EXPECT_NEAR(track.poses().back().x, kThreeStrides, kTolerance);
  // Counted from the pose kept last, not from the first, and sideways as well.
  track.Add({.x = kThreeStrides, .y = kTwoStrides});
  EXPECT_EQ(track.poses().size(), 2U);
  track.Add({.x = kThreeStrides, .y = -kThreeStrides});
  EXPECT_EQ(track.poses().size(), 3U);
}

TEST(Track, KeepsAPoseOnceTheBaseTurnedOnTheSpot) {
  Track track{Settings()};
  track.Add({});
  track.Add({.yaw = kSmallTurn});
  track.Add({.yaw = kTwoSmallTurns});
  EXPECT_EQ(track.poses().size(), 1U);
  track.Add({.yaw = -kThreeSmallTurns});
  EXPECT_EQ(track.poses().size(), 2U);
}

TEST(Track, AWholeTurnIsNoTurn) {
  Track track{Settings()};
  track.Add({.yaw = kSmallTurn});
  track.Add({.yaw = kSmallTurn + kWholeTurn});
  track.Add({.yaw = kSmallTurn - kWholeTurn});
  EXPECT_EQ(track.poses().size(), 1U);
}

TEST(Track, DropsTheOldestPastItsLength) {
  Track track{Settings()};
  for (int message = 0; message < kManyMessages; ++message) {
    track.Add({.x = static_cast<double>(message) * kStride});
  }
  ASSERT_EQ(track.poses().size(), kLength);
  // The newest was kept or is less than a step ahead of the one kept last.
  const double newest = static_cast<double>(kManyMessages - 1) * kStride;
  EXPECT_LE(newest - track.poses().back().x, kStep + kTolerance);
  EXPECT_GT(track.poses().front().x, 0.0);
  for (std::size_t kept = 1; kept < track.poses().size(); ++kept) {
    EXPECT_GT(track.poses().at(kept).x, track.poses().at(kept - 1).x);
  }
}

TEST(Track, AWalkThatStartedAgainClearsIt) {
  Track track{Settings()};
  for (int message = 0; message < kManyMessages; ++message) {
    track.Add({.x = static_cast<double>(message) * kStride});
  }
  ASSERT_EQ(track.poses().size(), kLength);
  // The gait node restarted: the base is back where it began.
  track.Add({});
  ASSERT_EQ(track.poses().size(), 1U);
  EXPECT_EQ(track.poses().front().x, 0.0);
  // And the walk goes on from there.
  track.Add({.x = kThreeStrides});
  EXPECT_EQ(track.poses().size(), 2U);
}

TEST(Track, AJumpIsCountedFromThePoseBeforeItNotFromTheOneKept) {
  Track track{Settings()};
  // Twenty-five strides are a jump away from the start, each of them is not.
  constexpr int kStridesPastAJump{30};
  for (int message = 0; message < kStridesPastAJump; ++message) {
    track.Add({.x = static_cast<double>(message) * kStride});
  }
  EXPECT_EQ(track.poses().size(), kLength);
  EXPECT_GT(track.poses().back().x, kJump);
}

TEST(Track, AWrongPoseChangesNothing) {
  Track track{Settings()};
  track.Add({});
  track.Add({.x = kThreeStrides});
  const double not_a_number = std::numeric_limits<double>::quiet_NaN();
  EXPECT_THROW(track.Add({.x = not_a_number}), std::invalid_argument);
  EXPECT_THROW(track.Add({.y = std::numeric_limits<double>::infinity()}), std::invalid_argument);
  EXPECT_THROW(track.Add({.yaw = not_a_number}), std::invalid_argument);
  EXPECT_EQ(track.poses().size(), 2U);
  // The pose before the wrong ones is still the one a jump is counted from.
  track.Add({.x = kFourStrides});
  EXPECT_EQ(track.poses().size(), 2U);
}

TEST(Track, RefusesSettingsThatCannotThinATrack) {
  const auto with = [](const auto t_change) {
    TrackSettings settings = Settings();
    t_change(settings);
    return settings;
  };
  EXPECT_THROW((Track{with([](TrackSettings& t_settings) { t_settings.step_m = 0.0; })}), std::invalid_argument);
  EXPECT_THROW((Track{with([](TrackSettings& t_settings) { t_settings.step_m = -kStep; })}), std::invalid_argument);
  EXPECT_THROW((Track{with([](TrackSettings& t_settings) { t_settings.turn_rad = 0.0; })}), std::invalid_argument);
  EXPECT_THROW((Track{with([](TrackSettings& t_settings) { t_settings.turn_rad = kWholeTurn; })}),
               std::invalid_argument);
  EXPECT_THROW(
      (Track{with([](TrackSettings& t_settings) { t_settings.turn_rad = std::numeric_limits<double>::quiet_NaN(); })}),
      std::invalid_argument);
  EXPECT_THROW((Track{with([](TrackSettings& t_settings) { t_settings.jump_m = kStep; })}), std::invalid_argument);
  EXPECT_THROW(
      (Track{with([](TrackSettings& t_settings) { t_settings.jump_m = std::numeric_limits<double>::infinity(); })}),
      std::invalid_argument);
  EXPECT_THROW((Track{with([](TrackSettings& t_settings) { t_settings.length = 1; })}), std::invalid_argument);
  EXPECT_THROW((Track{with([](TrackSettings& t_settings) { t_settings.length = kTooLong; })}), std::invalid_argument);
  EXPECT_NO_THROW((Track{Settings()}));
}

TEST(RotationOfYaw, NoTurnIsTheIdentity) {
  const YawRotation rotation = RotationOfYaw(0.0);
  EXPECT_EQ(rotation.z, 0.0);
  EXPECT_EQ(rotation.w, 1.0);
}

TEST(RotationOfYaw, AQuarterTurnToTheLeft) {
  const YawRotation rotation = RotationOfYaw(kQuarterTurn);
  EXPECT_NEAR(rotation.z, kHalfOfRootTwo, kTolerance);
  EXPECT_NEAR(rotation.w, kHalfOfRootTwo, kTolerance);
  const YawRotation other_way = RotationOfYaw(-kQuarterTurn);
  EXPECT_NEAR(other_way.z, -kHalfOfRootTwo, kTolerance);
  EXPECT_NEAR(other_way.w, kHalfOfRootTwo, kTolerance);
}

TEST(RotationOfYaw, IsAlwaysOfLengthOne) {
  for (const double yaw : {kSmallTurn, kFarAlong, -kFarAlong, std::numbers::pi, kWholeTurn}) {
    const YawRotation rotation = RotationOfYaw(yaw);
    EXPECT_NEAR(std::hypot(rotation.z, rotation.w), 1.0, kTolerance) << yaw;
  }
}

}  // namespace

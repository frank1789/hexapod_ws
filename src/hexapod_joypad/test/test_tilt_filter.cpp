/**
 * @file test_tilt_filter.cpp
 * @brief From the pull of gravity to how the joypad is held: signs, smoothing and delay.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "tilt_filter.h"

namespace {

using hexapod::joypad::Acceleration;
using hexapod::joypad::Tilt;
using hexapod::joypad::TiltFilter;
using hexapod::joypad::TiltSettings;

constexpr double kDegree{std::numbers::pi / 180.0};
constexpr double kSampleS{0.01};
constexpr double kNear{1e-9};

/** @brief What the sensor measures of gravity when the joypad is turned to the side and then to the front. */
Acceleration Held(const double t_left_up, const double t_far_down) {
  return {.x = -std::sin(t_left_up),
          .y = std::cos(t_left_up) * std::cos(t_far_down),
          .z = std::cos(t_left_up) * std::sin(t_far_down)};
}

/** @brief The tilt after so many samples of one kind. */
Tilt After(TiltFilter* t_filter, const Acceleration& t_sample, const int t_samples) {
  for (int sample = 0; sample < t_samples; ++sample) {
    t_filter->Update(t_sample, kSampleS);
  }
  return t_filter->tilt().value();
}

struct Pose {
  std::string how;
  Acceleration measured;
  double roll;
  double pitch;
};

// Written out in the axes of the kernel: x to the right, y up, z to the person. The one that points up measures +1 g.
TEST(TiltFilter, EachWayToHoldItHasItsSign) {
  const double half = std::sqrt(0.5);
  const std::vector<Pose> poses{{"level", {.y = 1.0}, 0.0, 0.0},
                                {"left side up", {.x = -half, .y = half}, 45.0, 0.0},
                                {"right side up", {.x = half, .y = half}, -45.0, 0.0},
                                {"far side down", {.y = half, .z = half}, 0.0, 45.0},
                                {"far side up", {.y = half, .z = -half}, 0.0, -45.0},
                                {"standing on its right grip", {.x = -1.0}, 90.0, 0.0},
                                {"upside down", {.y = -1.0}, 0.0, 0.0}};
  for (const auto& [how, measured, roll, pitch] : poses) {
    TiltFilter filter{{}};
    const Tilt tilt = After(&filter, measured, 1);
    EXPECT_NEAR(tilt.roll, roll * kDegree, kNear) << how;
    EXPECT_NEAR(tilt.pitch, pitch * kDegree, kNear) << how;
  }
}

TEST(TiltFilter, ASignTurnsItsOwnAngleRound) {
  const Acceleration held = Held(0.1, 0.2);
  TiltFilter plain{{}};
  TiltFilter rolled{{.roll_sign = -1}};
  TiltFilter pitched{{.pitch_sign = -1}};
  const Tilt tilt = After(&plain, held, 1);
  ASSERT_GT(tilt.roll, 0.09);
  ASSERT_GT(tilt.pitch, 0.19);
  EXPECT_EQ(After(&rolled, held, 1).roll, -tilt.roll);
  EXPECT_EQ(After(&rolled, held, 1).pitch, tilt.pitch);
  EXPECT_EQ(After(&pitched, held, 1).roll, tilt.roll);
  EXPECT_EQ(After(&pitched, held, 1).pitch, -tilt.pitch);
}

// The limits of the body are 10 degrees, and up to there both angles together are those of two turns.
TEST(TiltFilter, BothTiltsTogetherAreExactEnoughForTheBody) {
  for (const double left_up : {-10.0, -4.0, 0.0, 7.0, 10.0}) {
    for (const double far_down : {-10.0, 0.0, 3.0, 10.0}) {
      TiltFilter filter{{}};
      const Tilt tilt = After(&filter, Held(left_up * kDegree, far_down * kDegree), 1);
      EXPECT_NEAR(tilt.roll, left_up * kDegree, 0.2 * kDegree);
      EXPECT_NEAR(tilt.pitch, far_down * kDegree, 0.2 * kDegree);
    }
  }
}

TEST(TiltFilter, TheStrengthOfThePullDoesNotMatter) {
  TiltFilter filter{{}};
  const Acceleration held = Held(0.2, 0.0);
  EXPECT_NEAR(After(&filter, {.x = 0.8 * held.x, .y = 0.8 * held.y, .z = 0.8 * held.z}, 1).roll, 0.2, kNear);
}

TEST(TiltFilter, AStepIsFollowedInTheTimeOfTheFilter) {
  TiltFilter filter{{.filter_s = 0.15}};
  static_cast<void>(After(&filter, Held(0.0, 0.0), 1));
  const double goal = 0.1;
  EXPECT_NEAR(After(&filter, Held(goal, 0.0), 15).roll, 0.632 * goal, 0.005 * goal);
  EXPECT_NEAR(After(&filter, Held(goal, 0.0), 30).roll, 0.950 * goal, 0.005 * goal) << "three times as long";
}

TEST(TiltFilter, ASteadyTurnLagsByTheTimeOfTheFilter) {
  TiltFilter filter{{.filter_s = 0.15}};
  constexpr double kRate{0.2};  // radians a second
  double angle = 0.0;
  for (int sample = 0; sample < 150; ++sample) {
    angle = kRate * sample * kSampleS;
    filter.Update(Held(angle, 0.0), kSampleS);
  }
  // Half a sample less, because a sample counts from its beginning.
  EXPECT_NEAR(angle - filter.tilt()->roll, kRate * 0.15, kRate * 0.01);
}

TEST(TiltFilter, HowOftenItIsReadChangesNothing) {
  TiltFilter often{{}};
  TiltFilter seldom{{}};
  often.Update(Held(0.0, 0.0), kSampleS);
  seldom.Update(Held(0.0, 0.0), kSampleS);
  for (int sample = 0; sample < 12; ++sample) {
    often.Update(Held(0.1, 0.0), kSampleS);
  }
  seldom.Update(Held(0.1, 0.0), 12 * kSampleS);
  EXPECT_NEAR(often.tilt()->roll, seldom.tilt()->roll, kNear);
}

TEST(TiltFilter, AHandThatShakesHardlyMovesIt) {
  TiltFilter filter{{}};
  double furthest = 0.0;
  for (int sample = 0; sample < 400; ++sample) {
    // 9 Hz, as a hand trembles, by a tenth of a g: 5.7 degrees without a filter.
    const double push = 0.1 * std::sin(2.0 * std::numbers::pi * 9.0 * sample * kSampleS);
    filter.Update(Acceleration{.x = push, .y = 1.0}, kSampleS);
    if (sample > 100) {
      furthest = std::max(furthest, std::abs(filter.tilt()->roll));
    }
  }
  EXPECT_LT(furthest, 0.8 * kDegree);
  EXPECT_GT(furthest, 0.0);
}

TEST(TiltFilter, WithoutASampleNothingIsKnownAndTheNextBeginsAnew) {
  TiltFilter filter{{}};
  EXPECT_FALSE(filter.tilt());
  filter.Update(std::nullopt, kSampleS);
  EXPECT_FALSE(filter.tilt());
  static_cast<void>(After(&filter, Held(0.5, 0.0), 50));
  filter.Update(std::nullopt, kSampleS);
  EXPECT_FALSE(filter.tilt()) << "the last one is not how it is held now";
  EXPECT_NEAR(After(&filter, Held(-0.2, 0.0), 1).roll, -0.2, kNear) << "nothing of before is left in it";
}

TEST(TiltFilter, AJoypadThatHasNotMeasuredYetIsNotLevel) {
  TiltFilter filter{{}};
  filter.Update(Acceleration{}, kSampleS);
  EXPECT_FALSE(filter.tilt());
  EXPECT_NEAR(After(&filter, Held(0.2, 0.0), 1).roll, 0.2, kNear) << "nor does it hold back the first one that counts";
}

// Out of range the device stays, and the kernel goes on giving the last values.
TEST(TiltFilter, ASensorThatIsFrozenSaysNothingUntilItChanges) {
  TiltFilter filter{{.still_s = 3.0}};
  const Acceleration held = Held(0.3, 0.0);
  EXPECT_NEAR(After(&filter, held, 295).roll, 0.3, kNear);
  for (int sample = 0; sample < 10; ++sample) {
    filter.Update(held, kSampleS);
  }
  EXPECT_FALSE(filter.tilt()) << "after three seconds";
  for (int sample = 0; sample < 1000; ++sample) {
    filter.Update(held, kSampleS);
    ASSERT_FALSE(filter.tilt()) << "and for as long as it stays";
  }
  EXPECT_NEAR(After(&filter, Held(-0.2, 0.0), 1).roll, -0.2, kNear) << "nothing of before is left in it";
}

TEST(TiltFilter, AChangeOfOneAxisNowAndThenIsEnough) {
  for (const int axis : {0, 1, 2}) {
    TiltFilter filter{{.still_s = 3.0}};
    Acceleration held = Held(0.1, 0.1);
    for (int sample = 0; sample < 2000; ++sample) {
      if (sample % 250 == 0) {
        // The least the kernel passes on.
        (axis == 0 ? held.x : axis == 1 ? held.y : held.z) += (sample % 500 == 0 ? 1.0 : -1.0) * 3.0 / 113.0;
      }
      filter.Update(held, kSampleS);
      ASSERT_TRUE(filter.tilt()) << "axis " << axis << ", sample " << sample;
    }
  }
}

TEST(TiltFilter, WithoutAPullItKeepsTheLastTilt) {
  TiltFilter filter{{}};
  static_cast<void>(After(&filter, Held(0.3, 0.0), 10));
  // Dropped: what is measured goes to nothing.
  for (int sample = 0; sample < 200; ++sample) {
    filter.Update(Acceleration{.x = 0.001, .y = -0.001, .z = 0.001}, kSampleS);
  }
  ASSERT_TRUE(filter.tilt());
  EXPECT_NEAR(filter.tilt()->roll, 0.3, 0.02);
}

TEST(TiltFilter, ASampleThatIsNoNumberIsLeftOut) {
  TiltFilter filter{{}};
  static_cast<void>(After(&filter, Held(0.3, 0.0), 10));
  filter.Update(Acceleration{.x = std::numeric_limits<double>::quiet_NaN(), .y = 1.0}, kSampleS);
  filter.Update(Acceleration{.y = std::numeric_limits<double>::infinity()}, kSampleS);
  filter.Update(Held(0.3, 0.0), std::numeric_limits<double>::quiet_NaN());
  filter.Update(Held(0.3, 0.0), -5.0);
  EXPECT_NEAR(filter.tilt()->roll, 0.3, kNear);
}

TEST(TiltFilter, RefusesSettingsThatMakeNoSense) {
  EXPECT_NO_THROW(TiltFilter{{}});
  for (const TiltSettings& wrong :
       {TiltSettings{.filter_s = 0.0}, TiltSettings{.filter_s = -1.0}, TiltSettings{.filter_s = 5.0},
        TiltSettings{.filter_s = std::numeric_limits<double>::quiet_NaN()}, TiltSettings{.roll_sign = 0},
        TiltSettings{.pitch_sign = 2}, TiltSettings{.still_s = 0.0}, TiltSettings{.still_s = 60.0},
        TiltSettings{.still_s = std::numeric_limits<double>::quiet_NaN()}}) {
    EXPECT_THROW(TiltFilter{wrong}, std::invalid_argument);
  }
}

}  // namespace

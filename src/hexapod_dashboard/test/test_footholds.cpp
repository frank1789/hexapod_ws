/**
 * @file test_footholds.cpp
 * @brief Where the walk says the feet are, and which of them stand.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <array>
#include <limits>
#include <stdexcept>
#include <vector>

#include "hexapod_dashboard/footholds.h"

namespace {

using hexapod::dashboard::ComposeFootholds;
using hexapod::dashboard::kFootInAir;
using hexapod::dashboard::kFootOnGround;
using hexapod::dashboard::kLegCount;
using hexapod::dashboard::kLegNames;

constexpr double kTolerance{0.002};
constexpr double kJustBelow{0.0019};
constexpr double kJustAbove{0.0021};
constexpr double kLifted{0.03};
constexpr double kSunk{-0.001};

/** @brief The feet at rest, as `gait.yaml` places them. */
constexpr std::array<double, kLegCount> kAhead{0.1386, 0.0, -0.1386, 0.1386, 0.0, -0.1386};
constexpr std::array<double, kLegCount> kLeft{0.1389, 0.1718, 0.1389, -0.1389, -0.1718, -0.1389};
constexpr std::array<double, kLegCount> kStanding{};

bool Same(const hexapod::dashboard::Colour& t_one, const hexapod::dashboard::Colour& t_other) {
  return t_one.r == t_other.r && t_one.g == t_other.g && t_one.b == t_other.b && t_one.a == t_other.a;
}

TEST(Footholds, TheTwoColoursCanBeToldApart) { EXPECT_FALSE(Same(kFootOnGround, kFootInAir)); }

TEST(Footholds, NamesTheLegsInTheOrderOfTheWalk) {
  const auto feet = ComposeFootholds(kAhead, kLeft, kStanding, kTolerance);
  ASSERT_EQ(feet.size(), kLegCount);
  EXPECT_EQ(feet.front().leg, "L_front");
  EXPECT_EQ(feet.at(1).leg, "L_mid");
  EXPECT_EQ(feet.at(2).leg, "L_back");
  EXPECT_EQ(feet.at(3).leg, "R_front");
  EXPECT_EQ(feet.at(4).leg, "R_mid");
  EXPECT_EQ(feet.back().leg, "R_back");
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    EXPECT_EQ(feet.at(leg).leg, kLegNames.at(leg));
    EXPECT_EQ(feet.at(leg).x, kAhead.at(leg));
    EXPECT_EQ(feet.at(leg).y, kLeft.at(leg));
    EXPECT_EQ(feet.at(leg).z, 0.0);
  }
}

TEST(Footholds, ARobotThatStandsHasEveryFootOnTheGround) {
  for (const auto& foot : ComposeFootholds(kAhead, kLeft, kStanding, kTolerance)) {
    EXPECT_TRUE(foot.on_ground) << foot.leg;
    EXPECT_TRUE(Same(foot.colour, kFootOnGround)) << foot.leg;
  }
}

TEST(Footholds, AFootAboveTheToleranceIsInTheAir) {
  const std::array<double, kLegCount> heights{0.0, kJustBelow, kTolerance, kJustAbove, kLifted, kSunk};
  const auto feet = ComposeFootholds(kAhead, kLeft, heights, kTolerance);
  const std::array<bool, kLegCount> standing{true, true, true, false, false, true};
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    EXPECT_EQ(feet.at(leg).on_ground, standing.at(leg)) << feet.at(leg).leg;
    EXPECT_TRUE(Same(feet.at(leg).colour, standing.at(leg) ? kFootOnGround : kFootInAir)) << feet.at(leg).leg;
    EXPECT_EQ(feet.at(leg).z, heights.at(leg));
  }
}

TEST(Footholds, WithNoToleranceOnlyAFootAtZeroStands) {
  const std::array<double, kLegCount> heights{0.0, kJustBelow, kSunk, 0.0, kLifted, 0.0};
  const auto feet = ComposeFootholds(kAhead, kLeft, heights, 0.0);
  EXPECT_TRUE(feet.front().on_ground);
  EXPECT_FALSE(feet.at(1).on_ground);
  EXPECT_TRUE(feet.at(2).on_ground);
  EXPECT_FALSE(feet.at(4).on_ground);
}

TEST(Footholds, RefusesFeetThatAreNotSixNumbers) {
  const std::vector<double> five(kLegCount - 1, 0.0);
  EXPECT_THROW((void)ComposeFootholds(five, kLeft, kStanding, kTolerance), std::invalid_argument);
  EXPECT_THROW((void)ComposeFootholds(kAhead, five, kStanding, kTolerance), std::invalid_argument);
  EXPECT_THROW((void)ComposeFootholds(kAhead, kLeft, five, kTolerance), std::invalid_argument);
  auto broken = kAhead;
  broken.back() = std::numeric_limits<double>::quiet_NaN();
  EXPECT_THROW((void)ComposeFootholds(broken, kLeft, kStanding, kTolerance), std::invalid_argument);
  EXPECT_THROW((void)ComposeFootholds(kAhead, kLeft, broken, kTolerance), std::invalid_argument);
  broken.back() = std::numeric_limits<double>::infinity();
  EXPECT_THROW((void)ComposeFootholds(kAhead, broken, kStanding, kTolerance), std::invalid_argument);
}

TEST(Footholds, RefusesAToleranceThatIsNotAHeight) {
  EXPECT_THROW((void)ComposeFootholds(kAhead, kLeft, kStanding, kSunk), std::invalid_argument);
  EXPECT_THROW((void)ComposeFootholds(kAhead, kLeft, kStanding, std::numeric_limits<double>::quiet_NaN()),
               std::invalid_argument);
}

}  // namespace

/**
 * @file test_rate_check.cpp
 * @brief Pictures that come at another rate than the one declared.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <chrono>
#include <limits>
#include <optional>
#include <stdexcept>

#include "hexapod_perception/rate_check.h"

namespace {

using hexapod::perception::RateCheck;
using std::chrono_literals::operator""s;

constexpr double kDeclaredHz{30.0};
constexpr double kHalfHz{15.0};
constexpr double kNearHz{0.5};
const RateCheck::Clock::time_point kStart{};

/** @brief Pictures at `t_hz` for `t_seconds`; what the check said last, if anything. */
std::optional<double> Feed(RateCheck& t_check, const double t_hz, const int t_seconds,
                           const RateCheck::Clock::time_point t_from = kStart) {
  std::optional<double> said;
  const int pictures = static_cast<int>(t_hz * t_seconds);
  for (int picture = 0; picture <= pictures; ++picture) {
    const std::chrono::duration<double> since{picture / t_hz};
    if (const auto measured = t_check.Heard(t_from + std::chrono::duration_cast<RateCheck::Clock::duration>(since))) {
      said = measured;
    }
  }
  return said;
}

TEST(RateCheck, SaysTheRateOfACameraAtHalfOfTheDeclaredOne) {
  RateCheck check{kDeclaredHz};
  const auto measured = Feed(check, kHalfHz, 6);
  ASSERT_TRUE(measured.has_value());
  EXPECT_NEAR(measured.value_or(0.0), kHalfHz, kNearHz);
}

TEST(RateCheck, SaysTheRateOfACameraTwiceAsFast) {
  RateCheck check{kHalfHz};
  EXPECT_NEAR(Feed(check, kDeclaredHz, 6).value_or(0.0), kDeclaredHz, kNearHz);
}

TEST(RateCheck, SaysNothingWithinTheMargin) {
  constexpr double kBusyMachineHz{24.7};
  constexpr double kTooSlowHz{21.0};
  RateCheck exact{kDeclaredHz};
  EXPECT_FALSE(Feed(exact, kDeclaredHz, 20).has_value());
  RateCheck busy{kDeclaredHz};
  EXPECT_FALSE(Feed(busy, kBusyMachineHz, 20).has_value());
  RateCheck slow{kDeclaredHz};
  EXPECT_TRUE(Feed(slow, kTooSlowHz, 20).has_value());
}

TEST(RateCheck, SaysNothingBeforeAWindowIsFull) {
  RateCheck check{kDeclaredHz};
  EXPECT_FALSE(Feed(check, kHalfHz, 4).has_value());
}

TEST(RateCheck, ACameraThatWasAwayIsNotASlowOne) {
  RateCheck check{kDeclaredHz};
  EXPECT_FALSE(Feed(check, kDeclaredHz, 3).has_value());
  EXPECT_FALSE(Feed(check, kDeclaredHz, 6, kStart + 20s).has_value());
  // And one that comes back slower is noticed.
  EXPECT_TRUE(Feed(check, kHalfHz, 6, kStart + 60s).has_value());
}

TEST(RateCheck, RefusesARateThatIsNotOne) {
  EXPECT_THROW(RateCheck{0.0}, std::invalid_argument);
  EXPECT_THROW(RateCheck{-kDeclaredHz}, std::invalid_argument);
  EXPECT_THROW(RateCheck{std::numeric_limits<double>::quiet_NaN()}, std::invalid_argument);
}

}  // namespace

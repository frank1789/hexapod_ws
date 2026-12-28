#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>

#include "hexapod_gateway/rate_limit.h"

namespace hexapod::gateway {
namespace {

using namespace std::chrono_literals;

constexpr double kLimitHz = 15.0;
constexpr int kSeconds = 10;

// How many of a topic of so many a second pass in ten seconds.
int Passed(RateLimit& t_limit, const int t_topic_hz) {
  int passed = 0;
  for (int number = 0; number < kSeconds * t_topic_hz; ++number) {
    passed += t_limit.Pass(RateLimit::Clock::time_point{} + number * 1'000'000'000ns / t_topic_hz) ? 1 : 0;
  }
  return passed;
}

TEST(RateLimit, KeepsItsRateWhateverThatOfTheTopic) {
  for (const int topic_hz : {20, 50, 200}) {
    RateLimit limit(kLimitHz);
    EXPECT_NEAR(Passed(limit, topic_hz), kSeconds * kLimitHz, 1.0) << topic_hz;
  }
}

TEST(RateLimit, LetsASlowerTopicThroughWhole) {
  constexpr int kTopicHz = 10;
  RateLimit limit(kLimitHz);
  EXPECT_EQ(Passed(limit, kTopicHz), kSeconds * kTopicHz);
}

TEST(RateLimit, APauseEarnsNoBurst) {
  RateLimit limit(kLimitHz);
  EXPECT_TRUE(limit.Pass(RateLimit::Clock::time_point{}));
  const auto later = RateLimit::Clock::time_point{} + 1h;
  EXPECT_TRUE(limit.Pass(later));
  EXPECT_FALSE(limit.Pass(later + 1ms));
}

TEST(RateLimit, RefusesARateThatIsNone) {
  for (const double rate :
       {0.0, -1.0, std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity()}) {
    EXPECT_THROW(RateLimit{rate}, std::invalid_argument) << rate;
    EXPECT_THROW(Allowance{rate}, std::invalid_argument) << rate;
  }
}

TEST(Allowance, GivesOneSecondsWorthAtOnceAndThenItsRate) {
  constexpr double kRateHz = 5.0;
  Allowance allowance(kRateHz);
  const auto start = Allowance::Clock::time_point{} + 1h;
  for (int number = 0; number < 5; ++number) {
    EXPECT_TRUE(allowance.Take(start)) << number;
  }
  EXPECT_FALSE(allowance.Take(start));
  EXPECT_FALSE(allowance.Take(start + 199ms));
  EXPECT_TRUE(allowance.Take(start + 201ms));
  EXPECT_FALSE(allowance.Take(start + 202ms));
  int taken = 0;
  for (int number = 0; number < 100; ++number) {
    taken += allowance.Take(start + 1h) ? 1 : 0;
  }
  EXPECT_EQ(taken, 5) << "an hour earns no more than a second";
}

TEST(Allowance, ARateBelowOneStillGivesOne) {
  Allowance allowance(0.5);
  const auto start = Allowance::Clock::time_point{} + 1h;
  EXPECT_TRUE(allowance.Take(start));
  EXPECT_FALSE(allowance.Take(start + 1s));
  EXPECT_TRUE(allowance.Take(start + 2s));
}

}  // namespace
}  // namespace hexapod::gateway

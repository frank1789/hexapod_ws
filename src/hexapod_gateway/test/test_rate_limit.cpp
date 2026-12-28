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
  }
}

}  // namespace
}  // namespace hexapod::gateway

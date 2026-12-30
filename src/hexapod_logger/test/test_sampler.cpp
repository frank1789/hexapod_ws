#include <gtest/gtest.h>

#include <chrono>
#include <stdexcept>

#include "hexapod_logger/sampler.h"
#include "moment.h"

namespace hexapod::logger {
namespace {

using namespace std::chrono_literals;
using test::After;

TEST(Sampler, TakesTheNewestAtMostSoOften) {
  Sampler sampler(100ms, 10s);
  EXPECT_FALSE(sampler.Due(After(0ms).steady)) << "nothing came";
  int taken = 0;
  for (int i = 0; i < 50; ++i) {
    sampler.Note(After(i * 20ms));
    taken += sampler.Due(After(i * 20ms).steady) ? 1 : 0;
  }
  EXPECT_EQ(taken, 10);
}

// The last pose before a silence is what the robot stands in.
TEST(Sampler, TheLastMessageBeforeASilenceIsNotLost) {
  Sampler sampler(100ms, 10s);
  sampler.Note(After(0ms));
  ASSERT_TRUE(sampler.Due(After(0ms).steady));
  sampler.Note(After(20ms));
  sampler.Note(After(40ms), After(35ms).wall);
  EXPECT_FALSE(sampler.Due(After(60ms).steady));
  const auto last = sampler.Due(After(100ms).steady);
  ASSERT_TRUE(last);
  EXPECT_EQ(last->at, After(40ms).wall) << "when it was heard, not when it was written";
  EXPECT_EQ(last->stamp, After(35ms).wall);
  EXPECT_EQ(last->messages, 2U);
  EXPECT_FALSE(sampler.Due(After(9s).steady)) << "it is not made up again";
}

TEST(Sampler, KeepsWhatChangedWhatItMustAndOneNowAndThen) {
  Sampler sampler(100ms, 10s);
  EXPECT_TRUE(sampler.Keep("a", false, After(0s).steady));
  EXPECT_FALSE(sampler.Keep("a", false, After(1s).steady));
  EXPECT_TRUE(sampler.Keep("a", true, After(2s).steady));
  EXPECT_TRUE(sampler.Keep("b", false, After(3s).steady));
  EXPECT_FALSE(sampler.Keep("b", false, After(12900ms).steady));
  EXPECT_TRUE(sampler.Keep("b", false, After(13s).steady));
}

TEST(Sampler, NeedsTimes) {
  EXPECT_THROW(Sampler(0ms, 1s), std::invalid_argument);
  EXPECT_THROW(Sampler(1ms, 0s), std::invalid_argument);
}

}  // namespace
}  // namespace hexapod::logger

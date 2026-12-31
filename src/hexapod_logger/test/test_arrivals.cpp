#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "hexapod_logger/arrivals.h"
#include "moment.h"

namespace hexapod::logger {
namespace {

using namespace std::chrono_literals;

class ArrivalsTest : public testing::Test {
 protected:
  void Add(const std::chrono::milliseconds t_time, const std::string& t_name) {
    arrivals_.Add(test::After(t_time).wall, [this, t_name] { handled_ += t_name; });
  }

  Arrivals arrivals_;
  std::string handled_;
};

TEST_F(ArrivalsTest, HandlesWhatWasFetchedTopicByTopicInTheOrderItCame) {
  Add(30ms, "c");
  Add(10ms, "a");
  Add(20ms, "b");
  arrivals_.Handle(test::After(100ms).wall);
  EXPECT_EQ(handled_, "abc");
}

// The first topic was emptied before "a" came on it, and "b" came later still, on one that was not.
TEST_F(ArrivalsTest, WhatCameDuringTheFetchWaitsForWhatTheNextOneFinds) {
  Add(102ms, "b");
  Add(50ms, "-");
  arrivals_.Handle(test::After(100ms).wall);
  EXPECT_EQ(handled_, "-");
  Add(101ms, "a");
  arrivals_.Handle(test::After(200ms).wall);
  EXPECT_EQ(handled_, "-ab");
}

TEST_F(ArrivalsTest, AClockThatIsSetBackKeepsNothingForLongerThanOneFetch) {
  Add(1h, "x");
  arrivals_.Handle(test::After(0ms).wall);
  EXPECT_EQ(handled_, "");
  arrivals_.Handle(test::After(100ms).wall);
  EXPECT_EQ(handled_, "x");
}

TEST_F(ArrivalsTest, AtTheEndNothingWaits) {
  Add(200ms, "b");
  Add(150ms, "a");
  arrivals_.HandleAll();
  EXPECT_EQ(handled_, "ab");
}

}  // namespace
}  // namespace hexapod::logger

#include <gtest/gtest.h>

#include <chrono>

#include "hexapod_logger/trouble.h"
#include "moment.h"

namespace hexapod::logger {
namespace {

using namespace std::chrono_literals;

SteadyTime At(const std::chrono::milliseconds t_time) { return test::After(t_time).steady; }

TEST(Trouble, IsToldOnceWhileItLasts) {
  Trouble trouble(10s);
  EXPECT_TRUE(trouble.Fails(At(0s)));
  EXPECT_FALSE(trouble.Fails(At(100ms)));
  EXPECT_FALSE(trouble.Fails(At(60s)));
}

TEST(Trouble, IsToldAgainWhenItComesBack) {
  Trouble trouble(10s);
  EXPECT_TRUE(trouble.Fails(At(0s)));
  trouble.Works();
  EXPECT_TRUE(trouble.Fails(At(20s)));
}

TEST(Trouble, WhatWorksAndFailsInTurnDoesNotFillTheLog) {
  Trouble trouble(10s);
  int told = 0;
  for (auto time = 0ms; time < 30s; time += 100ms) {
    told += trouble.Fails(At(time)) ? 1 : 0;
    trouble.Works();
  }
  EXPECT_EQ(told, 3);
}

TEST(Trouble, OneThatCameBackTooSoonIsToldIfItLasts) {
  Trouble trouble(10s);
  EXPECT_TRUE(trouble.Fails(At(0s)));
  trouble.Works();
  EXPECT_FALSE(trouble.Fails(At(5s)));
  EXPECT_TRUE(trouble.Fails(At(10s)));
}

}  // namespace
}  // namespace hexapod::logger

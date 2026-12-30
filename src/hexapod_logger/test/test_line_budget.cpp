#include <gtest/gtest.h>

#include <chrono>
#include <stdexcept>

#include "hexapod_logger/line_budget.h"
#include "moment.h"

namespace hexapod::logger {
namespace {

using namespace std::chrono_literals;

SteadyTime At(const std::chrono::milliseconds t_time) { return test::After(t_time).steady; }

TEST(LineBudget, LeavesOutWhatOneNodeSaysTooOftenAndCountsIt) {
  LineBudget budget(3);
  int passed = 0;
  for (int i = 0; i < 10; ++i) {
    passed += budget.Pass("loud", At(i * 10ms)) ? 1 : 0;
  }
  EXPECT_EQ(passed, 3);
  EXPECT_TRUE(budget.Pass("quiet", At(100ms))) << "another node has its own";
  EXPECT_TRUE(budget.TakeLeftOut(At(500ms)).empty()) << "the second is not over";
  const auto left_out = budget.TakeLeftOut(At(1s));
  ASSERT_EQ(left_out.size(), 1U);
  EXPECT_EQ(left_out[0].data["node"], "loud");
  EXPECT_EQ(left_out[0].data["lines"], 7);
  EXPECT_TRUE(budget.TakeLeftOut(At(2s)).empty());
  EXPECT_TRUE(budget.Pass("loud", At(1s)));
}

TEST(LineBudget, WhatWasLeftOutIsNotForgottenInTheNextSecond) {
  LineBudget budget(1);
  static_cast<void>(budget.Pass("loud", At(0ms)));
  static_cast<void>(budget.Pass("loud", At(1ms)));
  static_cast<void>(budget.Pass("loud", At(1500ms)));
  EXPECT_EQ(budget.TakeLeftOut(At(2500ms)).at(0).data["lines"], 1);
}

TEST(LineBudget, NeedsOneLine) { EXPECT_THROW(LineBudget(0), std::invalid_argument); }

}  // namespace
}  // namespace hexapod::logger

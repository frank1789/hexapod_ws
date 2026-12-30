#include <gtest/gtest.h>

#include <chrono>

#include "hexapod_logger/jump_meter.h"
#include "moment.h"

namespace hexapod::logger {
namespace {

using namespace std::chrono_literals;

SteadyTime At(const std::chrono::milliseconds t_time) { return test::After(t_time).steady; }

TEST(JumpMeter, FindsAJumpThatWasUndoneAtOnce) {
  JumpMeter meter;
  meter.Update({"a", "b"}, {90.0, 90.0}, At(0ms));
  EXPECT_EQ(meter.Take().joint, "") << "one pose is no jump";
  meter.Update({"a", "b"}, {91.0, 70.0}, At(20ms));
  meter.Update({"a", "b"}, {92.0, 90.0}, At(40ms));
  const auto jump = meter.Take();
  EXPECT_EQ(jump.joint, "b");
  EXPECT_DOUBLE_EQ(jump.degrees, 20.0);
  EXPECT_NEAR(jump.seconds, 0.02, 1e-9);
  meter.Update({"a", "b"}, {92.0, 90.0}, At(60ms));
  EXPECT_EQ(meter.Take().degrees, 0.0);
}

TEST(JumpMeter, KnowsAJointByItsNameAndSaysHowLongAgo) {
  JumpMeter meter;
  meter.Update({"a", "b"}, {10.0, 20.0}, At(0s));
  meter.Update({"b", "a"}, {20.0, 13.0}, At(30s));
  const auto jump = meter.Take();
  EXPECT_EQ(jump.joint, "a");
  EXPECT_DOUBLE_EQ(jump.degrees, 3.0);
  EXPECT_NEAR(jump.seconds, 30.0, 1e-9);
}

TEST(JumpMeter, APoseWithTooFewNumbersIsReadAsFarAsItGoes) {
  JumpMeter meter;
  meter.Update({"a", "b"}, {10.0}, At(0s));
  meter.Update({"a", "b"}, {12.0, 50.0}, At(1s));
  EXPECT_EQ(meter.Take().joint, "a");
}

}  // namespace
}  // namespace hexapod::logger

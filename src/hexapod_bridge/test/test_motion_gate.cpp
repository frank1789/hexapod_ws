/**
 * @file test_motion_gate.cpp
 * @brief Tests for the rule that decides whether the robot may move at all.
 *
 * SPDX-License-Identifier: MIT
 *
 * Time is passed in, so every timeout is provoked without waiting for it.
 */

#include <gtest/gtest.h>

#include <chrono>
#include <stdexcept>

#include "hexapod_bridge/motion_gate.h"

namespace {

using hexapod::bridge::MotionGate;
using Refusal = MotionGate::Refusal;
using StopCause = MotionGate::StopCause;
using std::chrono::milliseconds;

const MotionGate::TimePoint kStart{std::chrono::hours{1}};

/** @brief A gate that a pose has just reached, armed through the service path. */
MotionGate Armed() {
  MotionGate gate{milliseconds{500}};
  gate.NotePose(kStart);
  EXPECT_EQ(gate.Arm(kStart), Refusal::kNone);
  return gate;
}

TEST(MotionGate, RefusesATimeoutThatIsNotPositive) {
  EXPECT_THROW(MotionGate{milliseconds{0}}, std::invalid_argument);
  EXPECT_THROW(MotionGate{milliseconds{-1}}, std::invalid_argument);
}

TEST(MotionGate, StartsStoppedAndPosesDoNotArmIt) {
  MotionGate gate{milliseconds{500}};
  EXPECT_FALSE(gate.Armed());
  gate.NotePose(kStart);
  EXPECT_FALSE(gate.Armed());
}

TEST(MotionGate, AFreshPressOfStartArms) {
  MotionGate gate{milliseconds{500}};
  gate.NotePose(kStart);
  gate.NoteButtons(false, false, kStart);
  EXPECT_EQ(gate.NoteButtons(false, true, kStart).refusal, Refusal::kNone);
  EXPECT_TRUE(gate.Armed());
}

TEST(MotionGate, AStartAlreadyHeldWhenTheJoypadAppearsDoesNotArm) {
  MotionGate gate{milliseconds{500}};
  gate.NotePose(kStart);
  gate.NoteButtons(false, true, kStart);
  EXPECT_FALSE(gate.Armed());
}

TEST(MotionGate, HoldingStartDoesNotReArm) {
  MotionGate gate{milliseconds{500}};
  gate.NotePose(kStart);
  gate.NoteButtons(false, false, kStart);
  gate.NoteButtons(false, true, kStart);
  ASSERT_TRUE(gate.Armed());
  gate.Stop();
  gate.NoteButtons(false, true, kStart);
  EXPECT_FALSE(gate.Armed());
  gate.NoteButtons(false, false, kStart);
  gate.NoteButtons(false, true, kStart);
  EXPECT_TRUE(gate.Armed());
}

TEST(MotionGate, StopBeatsASimultaneousArm) {
  MotionGate gate{milliseconds{500}};
  gate.NotePose(kStart);
  gate.NoteButtons(false, false, kStart);
  EXPECT_EQ(gate.NoteButtons(true, true, kStart).refusal, Refusal::kStopHeld);
  EXPECT_FALSE(gate.Armed());
}

TEST(MotionGate, StopActsAtOnceAndForAsLongAsItIsHeld) {
  auto gate = Armed();
  EXPECT_EQ(gate.NoteButtons(true, false, kStart).stopped, StopCause::kStopButton);
  EXPECT_FALSE(gate.Armed());
  EXPECT_EQ(gate.Arm(kStart), Refusal::kStopHeld);
  gate.NoteButtons(false, false, kStart);
  EXPECT_FALSE(gate.Armed());
  EXPECT_EQ(gate.Arm(kStart), Refusal::kNone);
}

TEST(MotionGate, RefusesToArmWithoutARecentPose) {
  MotionGate gate{milliseconds{500}};
  EXPECT_EQ(gate.Arm(kStart), Refusal::kNoStream);
  gate.NotePose(kStart);
  EXPECT_EQ(gate.Arm(kStart + milliseconds{501}), Refusal::kNoStream);
  EXPECT_FALSE(gate.Armed());
}

TEST(MotionGate, ASilentStreamStopsAndDoesNotResume) {
  auto gate = Armed();
  EXPECT_EQ(gate.Update(kStart + milliseconds{500}), StopCause::kNone);
  EXPECT_EQ(gate.Update(kStart + milliseconds{501}), StopCause::kStreamSilent);
  EXPECT_FALSE(gate.Armed());
  gate.NotePose(kStart + milliseconds{600});
  EXPECT_EQ(gate.Update(kStart + milliseconds{600}), StopCause::kNone);
  EXPECT_FALSE(gate.Armed());
}

TEST(MotionGate, ALatePoseCannotHideAGapNobodyChecked) {
  // The node was busy for a second: the pose arrives before Update runs.
  auto gate = Armed();
  EXPECT_EQ(gate.NotePose(kStart + milliseconds{1000}), StopCause::kStreamSilent);
  EXPECT_FALSE(gate.Armed());
}

TEST(MotionGate, WorksWhenNoServoNodeWasEverSeen) {
  auto gate = Armed();
  gate.NotePose(kStart + milliseconds{400});
  EXPECT_EQ(gate.Update(kStart + milliseconds{800}), StopCause::kNone);
  EXPECT_TRUE(gate.Armed());
}

TEST(MotionGate, RefusesToArmWhileTheServoNodeIsNotReady) {
  MotionGate gate{milliseconds{500}};
  gate.NotePose(kStart);
  gate.NoteServo(false, kStart);
  EXPECT_EQ(gate.Arm(kStart), Refusal::kServoNotReady);
  gate.NoteServo(true, kStart);
  EXPECT_EQ(gate.Arm(kStart), Refusal::kNone);
}

TEST(MotionGate, AServoNodeThatRestartsStopsTheRobot) {
  MotionGate gate{milliseconds{500}};
  gate.NotePose(kStart);
  gate.NoteServo(true, kStart);
  ASSERT_EQ(gate.Arm(kStart), Refusal::kNone);
  EXPECT_EQ(gate.NoteServo(false, kStart + milliseconds{50}), StopCause::kServoNotReady);
  EXPECT_FALSE(gate.Armed());
  gate.NoteServo(true, kStart + milliseconds{100});
  EXPECT_FALSE(gate.Armed());
}

TEST(MotionGate, AServoNodeThatGoesSilentStopsTheRobot) {
  MotionGate gate{milliseconds{500}};
  gate.NotePose(kStart);
  gate.NoteServo(true, kStart);
  ASSERT_EQ(gate.Arm(kStart), Refusal::kNone);
  EXPECT_EQ(gate.Update(kStart + milliseconds{300}), StopCause::kNone);
  EXPECT_EQ(gate.Update(kStart + milliseconds{301}), StopCause::kServoSilent);
  gate.NotePose(kStart + milliseconds{400});
  EXPECT_EQ(gate.Arm(kStart + milliseconds{400}), Refusal::kServoSilent);
}

TEST(MotionGate, LosingTheJoypadLeavesItArmed) {
  auto gate = Armed();
  gate.NoteButtons(false, false, kStart);
  for (int pose = 1; pose < 200; ++pose) {  // ten seconds with no joypad at all
    const auto now = kStart + pose * milliseconds{50};
    gate.NotePose(now);
    EXPECT_EQ(gate.Update(now), StopCause::kNone);
  }
  EXPECT_TRUE(gate.Armed());
}

TEST(MotionGate, EveryReasonCanBeReadByAPerson) {
  EXPECT_NE(MotionGate::Describe(Refusal::kNoStream).find("pose"), std::string_view::npos);
  EXPECT_NE(MotionGate::Describe(Refusal::kServoNotReady).find("servo"), std::string_view::npos);
  EXPECT_NE(MotionGate::Describe(StopCause::kStreamSilent).find("pose"), std::string_view::npos);
  EXPECT_NE(MotionGate::Describe(StopCause::kStopButton).find("playstation"), std::string_view::npos);
}

}  // namespace

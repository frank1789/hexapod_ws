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
#include <cstdint>
#include <functional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "hexapod_bridge/motion_gate.h"

namespace {

using hexapod::bridge::ArmTickets;
using hexapod::bridge::MotionGate;
using Refusal = MotionGate::Refusal;
using StopCause = MotionGate::StopCause;
using std::chrono::milliseconds;

const MotionGate::TimePoint kStart{std::chrono::hours{1}};

constexpr milliseconds kStreamTimeout{500};
constexpr milliseconds kTicketWindow{1000};
constexpr std::uint64_t kSeed{7};

MotionGate Closed(const milliseconds t_ticket_window = kTicketWindow) {
  return MotionGate{kStreamTimeout, ArmTickets{t_ticket_window, kSeed}};
}

/** @brief A gate that a pose has just reached, armed through the service path. */
MotionGate Armed() {
  auto gate = Closed();
  gate.NotePose(kStart);
  EXPECT_EQ(gate.Arm(kStart), Refusal::kNone);
  return gate;
}

TEST(MotionGate, RefusesATimeoutThatIsNotPositive) {
  for (const auto timeout : {milliseconds{0}, milliseconds{-1}}) {
    EXPECT_THROW((MotionGate{timeout, ArmTickets{kTicketWindow, kSeed}}), std::invalid_argument);
  }
}

TEST(MotionGate, StartsStoppedAndPosesDoNotArmIt) {
  auto gate = Closed();
  EXPECT_FALSE(gate.Armed());
  gate.NotePose(kStart);
  EXPECT_FALSE(gate.Armed());
}

TEST(MotionGate, AFreshPressOfStartArms) {
  auto gate = Closed();
  gate.NotePose(kStart);
  gate.NoteButtons(false, false, kStart);
  EXPECT_EQ(gate.NoteButtons(false, true, kStart).refusal, Refusal::kNone);
  EXPECT_TRUE(gate.Armed());
}

TEST(MotionGate, AStartAlreadyHeldWhenTheJoypadAppearsDoesNotArm) {
  auto gate = Closed();
  gate.NotePose(kStart);
  gate.NoteButtons(false, true, kStart);
  EXPECT_FALSE(gate.Armed());
}

TEST(MotionGate, HoldingStartDoesNotReArm) {
  auto gate = Closed();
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
  auto gate = Closed();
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
  auto gate = Closed();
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
  auto gate = Closed();
  gate.NotePose(kStart);
  gate.NoteServo(false, kStart);
  EXPECT_EQ(gate.Arm(kStart), Refusal::kServoNotReady);
  gate.NoteServo(true, kStart);
  EXPECT_EQ(gate.Arm(kStart), Refusal::kNone);
}

TEST(MotionGate, AServoNodeThatRestartsStopsTheRobot) {
  auto gate = Closed();
  gate.NotePose(kStart);
  gate.NoteServo(true, kStart);
  ASSERT_EQ(gate.Arm(kStart), Refusal::kNone);
  EXPECT_EQ(gate.NoteServo(false, kStart + milliseconds{50}), StopCause::kServoNotReady);
  EXPECT_FALSE(gate.Armed());
  gate.NoteServo(true, kStart + milliseconds{100});
  EXPECT_FALSE(gate.Armed());
}

TEST(MotionGate, AServoNodeThatGoesSilentStopsTheRobot) {
  auto gate = Closed();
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

TEST(MotionGate, ArmsWithTheTicketOfNow) {
  auto gate = Closed();
  gate.NotePose(kStart);
  EXPECT_EQ(gate.ArmWithTicket(gate.Ticket(kStart), kStart), Refusal::kNone);
  EXPECT_TRUE(gate.Armed());
}

TEST(MotionGate, WantsATicketFromTheNetwork) {
  auto gate = Closed();
  gate.NotePose(kStart);
  EXPECT_EQ(gate.ArmWithTicket(ArmTickets::kNone, kStart), Refusal::kNoTicket);
  const auto made_up = gate.Ticket(kStart) + 1;
  EXPECT_EQ(gate.ArmWithTicket(made_up, kStart), Refusal::kOldTicket);
  EXPECT_FALSE(gate.Armed());
}

TEST(MotionGate, RefusesATicketThatIsTooOld) {
  auto gate = Closed();
  const auto ticket = gate.Ticket(kStart);
  gate.NotePose(kStart + kTicketWindow);
  EXPECT_EQ(gate.ArmWithTicket(ticket, kStart + kTicketWindow), Refusal::kOldTicket);
  EXPECT_FALSE(gate.Armed());
}

TEST(MotionGate, ATicketDoesNotReplaceTheOtherConditions) {
  auto gate = Closed();
  EXPECT_EQ(gate.ArmWithTicket(gate.Ticket(kStart), kStart), Refusal::kNoStream);
  gate.NotePose(kStart);
  gate.NoteServo(false, kStart);
  EXPECT_EQ(gate.ArmWithTicket(gate.Ticket(kStart), kStart), Refusal::kServoNotReady);
  gate.NoteServo(true, kStart);
  gate.NoteButtons(true, false, kStart);
  EXPECT_EQ(gate.ArmWithTicket(gate.Ticket(kStart), kStart), Refusal::kStopHeld);
  EXPECT_FALSE(gate.Armed());
}

// The case that matters: an arm that was held up on its way must not undo a stop.
TEST(MotionGate, EveryWayOfStoppingEndsTheTicketsIssuedBefore) {
  const auto later = kStart + milliseconds{501};
  const std::vector<std::pair<std::string, std::function<void(MotionGate&)>>> stops{
      {"a stop asked for", [](MotionGate& t_gate) { t_gate.Stop(); }},
      {"playstation", [](MotionGate& t_gate) { t_gate.NoteButtons(true, false, kStart); }},
      {"a servo node not ready", [](MotionGate& t_gate) { t_gate.NoteServo(false, kStart); }},
      {"a servo node silent",
       [](MotionGate& t_gate) {
         t_gate.NoteServo(true, kStart);
         t_gate.Update(kStart + milliseconds{400});
       }},
      {"a silent stream", [later](MotionGate& t_gate) { t_gate.Update(later); }},
      {"a gap that a pose ends", [later](MotionGate& t_gate) { t_gate.NotePose(later); }}};
  for (const auto& [name, stop] : stops) {
    auto gate = Armed();
    const auto ticket = gate.Ticket(kStart);
    stop(gate);
    EXPECT_FALSE(gate.Armed()) << name;
    // Everything else is as it should be again.
    gate.NoteButtons(false, false, later);
    gate.NoteServo(true, later);
    gate.NotePose(later);
    EXPECT_EQ(gate.ArmWithTicket(ticket, later), Refusal::kOldTicket) << name;
    EXPECT_FALSE(gate.Armed()) << name;
    EXPECT_EQ(gate.ArmWithTicket(gate.Ticket(later), later), Refusal::kNone) << name;
  }
}

TEST(MotionGate, AStopWhileStoppedEndsTheTicketsToo) {
  auto gate = Closed();
  gate.NotePose(kStart);
  auto ticket = gate.Ticket(kStart);
  gate.Stop();
  EXPECT_EQ(gate.ArmWithTicket(ticket, kStart), Refusal::kOldTicket);
  ticket = gate.Ticket(kStart);
  gate.NoteButtons(true, false, kStart);
  const auto while_held = gate.Ticket(kStart);
  gate.NoteButtons(false, false, kStart);
  EXPECT_EQ(gate.ArmWithTicket(ticket, kStart), Refusal::kOldTicket);
  EXPECT_EQ(gate.ArmWithTicket(while_held, kStart), Refusal::kOldTicket) << "asked for while STOP was down";
  EXPECT_FALSE(gate.Armed());
}

TEST(MotionGate, StartAndTheLocalServiceNeedNoTicket) {
  auto gate = Closed();
  gate.NotePose(kStart);
  gate.Stop();
  EXPECT_EQ(gate.Arm(kStart), Refusal::kNone);
  gate.Stop();
  gate.NoteButtons(false, false, kStart);
  EXPECT_EQ(gate.NoteButtons(false, true, kStart).refusal, Refusal::kNone);
  EXPECT_TRUE(gate.Armed());
}

TEST(MotionGate, EveryReasonCanBeReadByAPerson) {
  EXPECT_NE(MotionGate::Describe(Refusal::kOldTicket).find("out of date"), std::string_view::npos);
  EXPECT_NE(MotionGate::Describe(Refusal::kNoTicket).find("ticket"), std::string_view::npos);
  EXPECT_NE(MotionGate::Describe(Refusal::kNoStream).find("pose"), std::string_view::npos);
  EXPECT_NE(MotionGate::Describe(Refusal::kServoNotReady).find("servo"), std::string_view::npos);
  EXPECT_NE(MotionGate::Describe(StopCause::kStreamSilent).find("pose"), std::string_view::npos);
  EXPECT_NE(MotionGate::Describe(StopCause::kStopButton).find("playstation"), std::string_view::npos);
}

}  // namespace

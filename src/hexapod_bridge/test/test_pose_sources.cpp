/**
 * @file test_pose_sources.cpp
 * @brief Who is followed, alone and together with the gate, without a clock or a socket.
 *
 * SPDX-License-Identifier: MIT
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
#include "hexapod_bridge/pose_sources.h"

namespace {

using hexapod::bridge::ArmTickets;
using hexapod::bridge::MotionGate;
using hexapod::bridge::NameOf;
using hexapod::bridge::PoseSource;
using hexapod::bridge::PoseSources;
using Refusal = MotionGate::Refusal;
using StopCause = MotionGate::StopCause;
using std::chrono::milliseconds;

constexpr milliseconds kTimeout{500};
const PoseSources::TimePoint kStart{std::chrono::hours{1}};

/** @brief A moment after the start. */
PoseSources::TimePoint At(const int t_ms) { return kStart + milliseconds{t_ms}; }

TEST(PoseSources, RefusesATimeoutThatIsNotPositive) {
  for (const int timeout : {0, -1}) {
    EXPECT_THROW(PoseSources{milliseconds{timeout}}, std::invalid_argument);
  }
}

TEST(PoseSources, FollowsNobodyUntilSomebodySends) {
  PoseSources sources{kTimeout};
  EXPECT_EQ(sources.Update(At(0)), PoseSource::kNone);
  EXPECT_FALSE(sources.Note(PoseSource::kNone, At(0)));
}

TEST(PoseSources, FollowsWhoeverIsAlone) {
  for (const auto source : {PoseSource::kMaya, PoseSource::kWalk}) {
    PoseSources sources{kTimeout};
    EXPECT_TRUE(sources.Note(source, At(0))) << "from its first pose";
    EXPECT_EQ(sources.Update(At(500)), source);
    EXPECT_EQ(sources.Update(At(501)), PoseSource::kNone);
  }
}

TEST(PoseSources, MayaWinsWhileItIsAlive) {
  PoseSources sources{kTimeout};
  EXPECT_TRUE(sources.Note(PoseSource::kMaya, At(0)));
  for (int now = 0; now <= 5000; now += 20) {
    if (now % 460 == 0) {  // a gap Maya was seen to make
      EXPECT_TRUE(sources.Note(PoseSource::kMaya, At(now)));
    }
    EXPECT_FALSE(sources.Note(PoseSource::kWalk, At(now))) << now;
  }
}

TEST(PoseSources, TheWalkGoesOnWhenMayaFallsSilent) {
  PoseSources sources{kTimeout};
  sources.Note(PoseSource::kMaya, At(0));
  EXPECT_FALSE(sources.Note(PoseSource::kWalk, At(500)));
  EXPECT_TRUE(sources.Note(PoseSource::kWalk, At(501)));
}

TEST(PoseSources, MayaTakesOverOnceItHasStreamedForTheTimeout) {
  PoseSources sources{kTimeout};
  sources.Note(PoseSource::kWalk, At(0));
  for (int now = 20; now < 520; now += 20) {
    EXPECT_TRUE(sources.Note(PoseSource::kWalk, At(now)));
    EXPECT_FALSE(sources.Note(PoseSource::kMaya, At(now))) << now;
  }
  EXPECT_TRUE(sources.Note(PoseSource::kMaya, At(520)));
  EXPECT_FALSE(sources.Note(PoseSource::kWalk, At(520)));
}

TEST(PoseSources, MayaTakesOverAtOnceFromAWalkThatDied) {
  PoseSources sources{kTimeout};
  sources.Note(PoseSource::kWalk, At(0));
  EXPECT_FALSE(sources.Note(PoseSource::kMaya, At(400)));
  EXPECT_EQ(sources.Update(At(501)), PoseSource::kMaya);
}

TEST(PoseSources, AStreamThatFlapsDoesNotMakeTheRobotSwing) {
  // One pose every 600 ms is no stream: each comes after a silence that ended the one before.
  PoseSources sources{kTimeout};
  sources.Note(PoseSource::kWalk, At(0));
  for (int now = 0; now <= 10000; now += 20) {
    if (now % 600 == 0) {
      EXPECT_FALSE(sources.Note(PoseSource::kMaya, At(now))) << now;
    }
    EXPECT_TRUE(sources.Note(PoseSource::kWalk, At(now))) << now;
  }
}

TEST(PoseSources, TwoChangesAreNeverCloserThanTheTimeout) {
  // Bursts and silences of every length, the worst a stream can do to a living walk.
  for (int burst = 20; burst <= 1500; burst += 140) {
    for (int silence = 20; silence <= 1500; silence += 140) {
      PoseSources sources{kTimeout};
      sources.Note(PoseSource::kWalk, At(0));
      auto followed = sources.followed();
      int changed = -10000;
      for (int now = 0; now <= 20000; now += 20) {
        if (now % (burst + silence) < burst) {
          sources.Note(PoseSource::kMaya, At(now));
        }
        sources.Note(PoseSource::kWalk, At(now));
        if (sources.followed() != followed) {
          EXPECT_GE(now - changed, kTimeout.count()) << burst << " ms on, " << silence << " ms off";
          followed = sources.followed();
          changed = now;
        }
      }
    }
  }
}

TEST(PoseSources, HasAWordForEach) {
  EXPECT_EQ(NameOf(PoseSource::kNone), "none");
  EXPECT_EQ(NameOf(PoseSource::kMaya), "maya");
  EXPECT_EQ(NameOf(PoseSource::kWalk), "walk");
}

/** @brief The gate and the sources, each told of a pose as the bridge tells them. */
struct Bridge {
  MotionGate gate{kTimeout, ArmTickets{milliseconds{1000}, 7}};
  PoseSources sources{kTimeout};

  /** @brief Whether the pose would move the robot. */
  bool Pose(const PoseSource t_source, const int t_ms) {
    gate.NotePose(At(t_ms));
    return sources.Note(t_source, At(t_ms)) && gate.Armed();
  }
};

TEST(SourcesAndGate, ArmsWithEitherSourceAloneAndNotWithNone) {
  for (const auto source : {PoseSource::kMaya, PoseSource::kWalk}) {
    Bridge bridge;
    EXPECT_EQ(bridge.gate.Arm(At(0)), Refusal::kNoStream);
    EXPECT_FALSE(bridge.Pose(source, 0)) << "a pose arms nothing";
    EXPECT_EQ(bridge.gate.NoteButtons(false, false, At(0)).refusal, Refusal::kNone);
    EXPECT_EQ(bridge.gate.NoteButtons(false, true, At(0)).refusal, Refusal::kNone) << "start";
    EXPECT_TRUE(bridge.Pose(source, 20));
    bridge.gate.Stop();
    EXPECT_EQ(bridge.gate.ArmWithTicket(bridge.gate.Ticket(At(20)), At(20)), Refusal::kNone) << "a client";
    EXPECT_TRUE(bridge.Pose(source, 40));
  }
}

// The decision of the owner of 30 December 2026.
TEST(SourcesAndGate, AChangeOfSourceDoesNotStopTheRobot) {
  Bridge bridge;
  bridge.Pose(PoseSource::kMaya, 0);
  ASSERT_EQ(bridge.gate.Arm(At(0)), Refusal::kNone);
  int maya = 0;
  int walk = 0;
  for (int now = 20; now <= 4000; now += 20) {
    if (now < 1000 || now > 2500) {
      maya += bridge.Pose(PoseSource::kMaya, now) ? 1 : 0;
    }
    walk += bridge.Pose(PoseSource::kWalk, now) ? 1 : 0;
    ASSERT_EQ(bridge.gate.Update(At(now)), StopCause::kNone) << now;
    ASSERT_TRUE(bridge.gate.Armed()) << now;
  }
  EXPECT_GT(walk, 50) << "it went on with the walk";
  EXPECT_GT(maya, 90) << "and with Maya again";
  EXPECT_EQ(bridge.sources.followed(), PoseSource::kMaya);
}

TEST(SourcesAndGate, WithNobodyLeftItStopsAndNoSourceBringsItBack) {
  for (const auto last : {PoseSource::kMaya, PoseSource::kWalk}) {
    Bridge bridge;
    bridge.Pose(PoseSource::kMaya, 0);
    bridge.Pose(PoseSource::kWalk, 0);
    ASSERT_EQ(bridge.gate.Arm(At(0)), Refusal::kNone);
    bridge.Pose(last, 300);
    EXPECT_EQ(bridge.gate.Update(At(800)), StopCause::kNone) << "one is alive";
    EXPECT_EQ(bridge.gate.Update(At(801)), StopCause::kStreamSilent);
    for (int now = 820; now < 3000; now += 20) {
      EXPECT_FALSE(bridge.Pose(PoseSource::kWalk, now));
      EXPECT_FALSE(bridge.Pose(PoseSource::kMaya, now));
    }
  }
}

TEST(SourcesAndGate, NoStopIsUndoneByTheOtherSource) {
  const std::vector<std::pair<std::string, std::function<void(MotionGate&)>>> stops{
      {"playstation", [](MotionGate& t_gate) { t_gate.NoteButtons(true, false, At(100)); }},
      {"a stop asked for", [](MotionGate& t_gate) { t_gate.Stop(); }},
      {"a servo node not ready", [](MotionGate& t_gate) { t_gate.NoteServo(false, At(100)); }}};
  for (const auto& [name, stop] : stops) {
    Bridge bridge;
    bridge.Pose(PoseSource::kMaya, 0);
    bridge.Pose(PoseSource::kWalk, 0);
    ASSERT_EQ(bridge.gate.Arm(At(0)), Refusal::kNone);
    stop(bridge.gate);
    bridge.gate.NoteButtons(false, false, At(110));
    // Maya falls silent now: the source changes, and that must not count as an arm.
    for (int now = 120; now < 2000; now += 20) {
      bridge.gate.NoteServo(true, At(now));
      EXPECT_FALSE(bridge.Pose(PoseSource::kWalk, now)) << name;
    }
    EXPECT_EQ(bridge.sources.followed(), PoseSource::kWalk);
  }
}

TEST(SourcesAndGate, TheWalkArmsWithoutAServoNodeButNotWithOneThatIsNotReady) {
  Bridge bridge;
  bridge.Pose(PoseSource::kWalk, 0);
  EXPECT_EQ(bridge.gate.Arm(At(0)), Refusal::kNone) << "with_servos:=false: none was ever heard";
  bridge.gate.Stop();
  bridge.gate.NoteServo(false, At(0));
  EXPECT_EQ(bridge.gate.Arm(At(0)), Refusal::kServoNotReady);
}

}  // namespace

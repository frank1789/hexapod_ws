/**
 * @file test_hud.cpp
 * @brief The lines of text a viewer writes over the picture of the camera.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include "hexapod_dashboard/hud.h"

namespace {

using hexapod::dashboard::CameraReading;
using hexapod::dashboard::ComposeHud;
using hexapod::dashboard::JoinLines;
using hexapod::dashboard::Readings;
using hexapod::dashboard::SticksReading;
using hexapod::dashboard::WalkReading;

using Lines = std::vector<std::string>;

constexpr double kHalfSpeed{0.5};
constexpr double kAheadM{1.25};
constexpr double kRightM{-0.5};
constexpr std::uint32_t kPixelsAcross{640};
constexpr std::uint32_t kPixelsDown{480};
constexpr double kCameraRate{29.7};

/** @brief The place of each line, from the top, while everything is heard. */
constexpr std::size_t kGateLine{0};
constexpr std::size_t kSourceLine{1};
constexpr std::size_t kServoLine{2};
constexpr std::size_t kCameraLine{3};
constexpr std::size_t kGaitLine{4};

Readings Everything() {
  return {.armed = false,
          .pose_source = "maya",
          .servo_ready = true,
          .walk = WalkReading{.gait = "ripple", .selected = "ripple", .pace = 1.0},
          .sticks = SticksReading{},
          .camera = CameraReading{.width = kPixelsAcross, .height = kPixelsDown, .rate_hz = kCameraRate}};
}

// The whole of the text, so that a line dropped, added or moved fails here.
TEST(Hud, EveryLineIsThereInItsOrder) {
  Readings readings = Everything();
  readings.walk = WalkReading{
      .gait = "ripple", .selected = "ripple", .pace = kHalfSpeed, .walking = true, .x = kAheadM, .y = kRightM};
  EXPECT_EQ(ComposeHud(readings), (Lines{"STOPPED", "POSES FROM MAYA", "SERVOS READY", "640x480 \u00b7 30 Hz", "RIPPLE",
                                         "SPEED x0.50", "WALKING", "AHEAD +1.25 m  LEFT -0.50 m"}));
}

TEST(Hud, SaysWhichLegFreezesTheWalk) {
  Readings readings = Everything();
  const auto before = ComposeHud(readings).size();
  readings.walk->frozen_by = "R_front";
  EXPECT_EQ(ComposeHud(readings).back(), "FROZEN: R_FRONT OUT OF REACH");
  EXPECT_EQ(ComposeHud(readings).size(), before + 1);
  readings.walk = std::nullopt;
  for (const std::string& line : ComposeHud(readings)) {
    EXPECT_EQ(line.find("FROZEN"), std::string::npos) << "a gait that fell silent says nothing of its feet";
  }
}

TEST(Hud, SaysThatTheBodyLeansWithTheJoypadOnlyWhileItDoes) {
  Readings readings = Everything();
  readings.armed = true;
  readings.pose_source = "walk";
  const auto before = ComposeHud(readings);
  readings.walk->tilt_from_joypad = true;
  auto expected = before;
  expected.emplace_back("BODY TILTS WITH THE JOYPAD");
  EXPECT_EQ(ComposeHud(readings), expected);

  const auto says_nothing = [](const Readings& t_readings, const std::string& t_when) {
    for (const std::string& line : ComposeHud(t_readings)) {
      EXPECT_EQ(line.find("TILTS"), std::string::npos) << t_when;
    }
  };
  auto other = readings;
  other.pose_source = "maya";
  says_nothing(other, "the robot follows Maya");
  other.pose_source = std::nullopt;
  says_nothing(other, "nobody says whom it follows");
  other = readings;
  other.armed = false;
  says_nothing(other, "stopped");
  other = readings;
  other.walk = std::nullopt;
  says_nothing(other, "a gait that fell silent says nothing of its body");
}

TEST(Hud, ASilentRobotIsSaidToBeSilent) {
  EXPECT_EQ(ComposeHud({}), (Lines{"BRIDGE SILENT", "SERVOS ABSENT", "CAMERA SILENT", "GAIT SILENT", "NO JOYPAD"}));
}

TEST(Hud, SaysWhetherTheRobotMayMove) {
  Readings readings = Everything();
  EXPECT_EQ(ComposeHud(readings).at(kGateLine), "STOPPED");
  readings.armed = true;
  EXPECT_EQ(ComposeHud(readings).at(kGateLine), "ARMED");
  readings.servo_ready = false;
  EXPECT_EQ(ComposeHud(readings).at(kServoLine), "SERVOS NOT READY");
}

TEST(Hud, SaysWhosePosesTheRobotFollows) {
  Readings readings = Everything();
  const auto line = [&readings](const std::optional<std::string>& t_source) {
    readings.pose_source = t_source;
    return ComposeHud(readings).at(kSourceLine);
  };
  EXPECT_EQ(line("maya"), "POSES FROM MAYA");
  EXPECT_EQ(line("walk"), "POSES FROM THE WALK");
  EXPECT_EQ(line("none"), "NO POSES");
  EXPECT_EQ(line("else"), "POSE SOURCE UNREADABLE");
  EXPECT_EQ(line(std::nullopt), "POSE SOURCE SILENT") << "a bridge from before the topic";
}

TEST(Hud, NamesTheGaitAskedForWhenItDiffers) {
  Readings readings = Everything();
  EXPECT_EQ(ComposeHud(readings).at(kGaitLine), "RIPPLE");
  readings.walk->selected = "wave";
  EXPECT_EQ(ComposeHud(readings).at(kGaitLine), "RIPPLE > wave");
}

TEST(Hud, ACameraThatFellSilentIsNotShownAtItsLastRate) {
  Readings readings = Everything();
  readings.camera->rate_hz = 0.0;
  EXPECT_EQ(ComposeHud(readings).at(kCameraLine), "640x480 \u00b7 0 Hz");
  readings.camera.reset();
  EXPECT_EQ(ComposeHud(readings).at(kCameraLine), "CAMERA SILENT");
}

TEST(Hud, ARateThatIsNotANumberIsNotShown) {
  Readings readings = Everything();
  readings.camera->rate_hz = std::numeric_limits<double>::quiet_NaN();
  EXPECT_EQ(ComposeHud(readings).at(kCameraLine), "CAMERA UNREADABLE");
  readings.camera->rate_hz = -1.0;
  EXPECT_EQ(ComposeHud(readings).at(kCameraLine), "CAMERA UNREADABLE");
}

TEST(Hud, AStickThatIsNotANumberIsWarnedOfOnTheLastLine) {
  Readings readings = Everything();
  const std::size_t readable = ComposeHud(readings).size();
  readings.sticks->left_y = std::numeric_limits<double>::quiet_NaN();
  const Lines lines = ComposeHud(readings);
  EXPECT_EQ(lines.size(), readable + 1);
  EXPECT_EQ(lines.back(), "JOYPAD UNREADABLE");
}

TEST(JoinLines, PutsABreakBetweenLinesAndNoneAtTheEnd) {
  EXPECT_EQ(JoinLines(Lines{"ARMED", "SERVOS READY", "CAMERA SILENT"}), "ARMED\nSERVOS READY\nCAMERA SILENT");
  EXPECT_EQ(JoinLines(Lines{"ARMED"}), "ARMED");
  EXPECT_EQ(JoinLines(Lines{}), "");
}

}  // namespace

/**
 * @file test_hud.cpp
 * @brief What is drawn over the picture of the camera.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "hexapod_dashboard/hud.h"

namespace {

using hexapod::dashboard::CameraReading;
using hexapod::dashboard::ComposeHud;
using hexapod::dashboard::Hud;
using hexapod::dashboard::Readings;
using hexapod::dashboard::SticksReading;
using hexapod::dashboard::WalkReading;

constexpr double kWidth{640.0};
constexpr double kHeight{480.0};
constexpr double kTolerance{1e-9};
constexpr double kHalfSpeed{0.5};
constexpr double kQuarterTurn{std::numbers::pi / 2.0};
constexpr double kFarBeyond{7.0};
/** @brief How far a label of the tape may sit from the middle and still be under the pointer. */
constexpr double kUnderThePointer{20.0};
constexpr std::uint32_t kPixelsAcross{640};
constexpr std::uint32_t kPixelsDown{480};
constexpr double kCameraRate{29.7};

bool Says(const Hud& t_hud, const std::string_view t_text) {
  return std::ranges::any_of(t_hud.texts,
                             [t_text](const auto& t_line) { return t_line.text.find(t_text) != std::string::npos; });
}

Readings Everything() {
  return {.armed = false,
          .servo_ready = true,
          .walk = WalkReading{.gait = "ripple", .selected = "ripple", .pace = 1.0},
          .sticks = SticksReading{},
          .camera = CameraReading{.width = kPixelsAcross, .height = kPixelsDown, .rate_hz = kCameraRate}};
}

TEST(Hud, ASilentRobotIsShownAsSilent) {
  const Hud hud = ComposeHud(kWidth, kHeight, {});
  EXPECT_TRUE(Says(hud, "BRIDGE SILENT"));
  EXPECT_TRUE(Says(hud, "SERVOS ABSENT"));
  EXPECT_TRUE(Says(hud, "GAIT SILENT"));
  EXPECT_TRUE(Says(hud, "NO JOYPAD"));
  EXPECT_TRUE(Says(hud, "CAMERA SILENT"));
  EXPECT_TRUE(hud.circles.empty());
  EXPECT_FALSE(Says(hud, "ARMED"));
}

TEST(Hud, SaysWhetherTheRobotMayMove) {
  Readings readings = Everything();
  EXPECT_TRUE(Says(ComposeHud(kWidth, kHeight, readings), "STOPPED"));
  EXPECT_FALSE(Says(ComposeHud(kWidth, kHeight, readings), "ARMED"));
  readings.armed = true;
  EXPECT_TRUE(Says(ComposeHud(kWidth, kHeight, readings), "ARMED"));
  readings.servo_ready = false;
  EXPECT_TRUE(Says(ComposeHud(kWidth, kHeight, readings), "SERVOS NOT READY"));
}

TEST(Hud, NamesTheGaitAndTheOneAskedFor) {
  Readings readings = Everything();
  readings.walk->pace = kHalfSpeed;
  readings.walk->walking = true;
  const Hud same = ComposeHud(kWidth, kHeight, readings);
  EXPECT_TRUE(Says(same, "RIPPLE"));
  EXPECT_FALSE(Says(same, ">"));
  EXPECT_TRUE(Says(same, "SPEED x0.50"));
  EXPECT_TRUE(Says(same, "WALKING"));
  readings.walk->selected = "wave";
  EXPECT_TRUE(Says(ComposeHud(kWidth, kHeight, readings), "RIPPLE > wave"));
}

TEST(Hud, TheTapeReadsTheHeadingAsACompass) {
  Readings readings = Everything();
  // A quarter turn to the left is west.
  readings.walk->yaw = kQuarterTurn;
  const Hud hud = ComposeHud(kWidth, kHeight, readings);
  const auto west = std::ranges::find(hud.texts, "270", &hexapod::dashboard::Text::text);
  ASSERT_NE(west, hud.texts.end());
  // The label is centred on the middle of the picture, under the pointer.
  EXPECT_LT(std::abs(west->position.x - (kWidth / 2.0)), kUnderThePointer);
  EXPECT_TRUE(Says(hud, "255"));
  EXPECT_TRUE(Says(hud, "285"));
  EXPECT_FALSE(Says(hud, "090"));
}

TEST(Hud, TheTapeWrapsAroundNorth) {
  Readings readings = Everything();
  const Hud hud = ComposeHud(kWidth, kHeight, readings);
  EXPECT_TRUE(Says(hud, "000"));
  EXPECT_TRUE(Says(hud, "345"));
  EXPECT_TRUE(Says(hud, "015"));
  EXPECT_FALSE(Says(hud, "360"));
  EXPECT_FALSE(Says(hud, "-15"));
}

TEST(Hud, AStickPushedUpAndRightMovesItsDotUpAndRight) {
  Readings readings = Everything();
  const Hud rest = ComposeHud(kWidth, kHeight, readings);
  readings.sticks->left_x = 1.0;
  readings.sticks->left_y = 1.0;
  const Hud pushed = ComposeHud(kWidth, kHeight, readings);
  ASSERT_EQ(rest.circles.size(), 4U);  // a ring and a dot for each stick
  ASSERT_EQ(pushed.circles.size(), 4U);
  EXPECT_GT(pushed.circles.at(1).centre.x, rest.circles.at(1).centre.x);
  EXPECT_LT(pushed.circles.at(1).centre.y, rest.circles.at(1).centre.y);
  // The other stick did not move.
  EXPECT_NEAR(pushed.circles.at(3).centre.x, rest.circles.at(3).centre.x, kTolerance);
}

TEST(Hud, AStickBeyondItsRangeStaysOnItsRing) {
  Readings readings = Everything();
  readings.sticks->right_x = kFarBeyond;
  const Hud hud = ComposeHud(kWidth, kHeight, readings);
  const auto& ring = hud.circles.at(2);
  const auto& dot = hud.circles.at(3);
  EXPECT_NEAR(dot.centre.x - ring.centre.x, ring.diameter / 2.0, kTolerance);
}

TEST(Hud, AStickThatIsNotANumberIsNotDrawn) {
  Readings readings = Everything();
  readings.sticks->left_y = std::numeric_limits<double>::quiet_NaN();
  const Hud hud = ComposeHud(kWidth, kHeight, readings);
  EXPECT_TRUE(hud.circles.empty());
  EXPECT_TRUE(Says(hud, "JOYPAD UNREADABLE"));
}

TEST(Hud, SaysTheSizeAndTheRateOfTheCamera) {
  Readings readings = Everything();
  const Hud hud = ComposeHud(kWidth, kHeight, readings);
  EXPECT_TRUE(Says(hud, "640x480 \u00b7 30 Hz"));
  EXPECT_FALSE(Says(hud, "CAMERA SILENT"));
  readings.camera->rate_hz = 0.0;
  EXPECT_TRUE(Says(ComposeHud(kWidth, kHeight, readings), "640x480 \u00b7 0 Hz"));
}

TEST(Hud, ACameraThatFellSilentIsNotShownAtItsLastRate) {
  Readings readings = Everything();
  readings.camera.reset();
  const Hud hud = ComposeHud(kWidth, kHeight, readings);
  EXPECT_TRUE(Says(hud, "CAMERA SILENT"));
  EXPECT_FALSE(Says(hud, "640x480"));
  EXPECT_FALSE(Says(hud, "Hz"));
}

TEST(Hud, ARateThatIsNotANumberIsNotShown) {
  Readings readings = Everything();
  readings.camera->rate_hz = std::numeric_limits<double>::quiet_NaN();
  EXPECT_TRUE(Says(ComposeHud(kWidth, kHeight, readings), "CAMERA UNREADABLE"));
  readings.camera->rate_hz = -1.0;
  const Hud hud = ComposeHud(kWidth, kHeight, readings);
  EXPECT_TRUE(Says(hud, "CAMERA UNREADABLE"));
  EXPECT_FALSE(Says(hud, "Hz"));
}

TEST(Hud, EverythingStaysInsideThePictureAtAnySize) {
  Readings readings = Everything();
  readings.armed = true;
  readings.walk->selected = "tripod";
  readings.sticks = SticksReading{.left_x = -1.0, .left_y = -1.0, .right_x = 1.0, .right_y = -1.0};
  for (const auto& [width, height] : {std::pair{640.0, 480.0}, std::pair{1280.0, 720.0}, std::pair{424.0, 240.0}}) {
    const Hud hud = ComposeHud(width, height, readings);
    for (const auto& line : hud.lines) {
      for (const auto& point : {line.from, line.to}) {
        EXPECT_GE(point.x, 0.0);
        EXPECT_LE(point.x, width);
        EXPECT_GE(point.y, 0.0);
        EXPECT_LE(point.y, height);
      }
    }
    for (const auto& circle : hud.circles) {
      EXPECT_GE(circle.centre.x - (circle.diameter / 2.0), 0.0);
      EXPECT_LE(circle.centre.x + (circle.diameter / 2.0), width);
      EXPECT_LE(circle.centre.y + (circle.diameter / 2.0), height);
    }
    for (const auto& text : hud.texts) {
      EXPECT_GE(text.position.x, 0.0) << text.text;
      EXPECT_LE(text.position.x, width) << text.text;
      EXPECT_GE(text.position.y - text.size, 0.0) << text.text;
      EXPECT_LE(text.position.y, height) << text.text;
    }
  }
}

TEST(Hud, SizesFollowTheHeightOfThePicture) {
  const Hud small = ComposeHud(kWidth, kHeight, Everything());
  const Hud large = ComposeHud(2.0 * kWidth, 2.0 * kHeight, Everything());
  EXPECT_NEAR(large.texts.front().size, 2.0 * small.texts.front().size, kTolerance);
  EXPECT_NEAR(large.lines.front().thickness, 2.0 * small.lines.front().thickness, kTolerance);
}

TEST(Hud, RefusesAPictureWithoutASize) {
  EXPECT_THROW((void)ComposeHud(0.0, kHeight, {}), std::invalid_argument);
  EXPECT_THROW((void)ComposeHud(kWidth, -1.0, {}), std::invalid_argument);
}

}  // namespace

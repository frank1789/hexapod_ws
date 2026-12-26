/**
 * @file hud.h
 * @brief What is drawn over the picture of the camera.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_DASHBOARD_HUD_H_
#define HEXAPOD_DASHBOARD_HUD_H_

#include <optional>
#include <string>
#include <vector>

namespace hexapod::dashboard {

/** @brief Red, green, blue and opacity, each from 0 to 1. */
struct Colour {
  double r{};
  double g{};
  double b{};
  double a{1.0};
};

/** @brief A place in the picture, in pixels from its top left corner. */
struct Point {
  double x{};
  double y{};
};

struct Line {
  Point from;
  Point to;
  Colour colour;
  double thickness{};
};

struct Circle {
  Point centre;
  double diameter{};
  Colour outline;
  Colour fill;
  double thickness{};
};

struct Text {
  Point position; /**< of its bottom left corner */
  std::string text;
  double size{};
  Colour colour;
};

/** @brief Everything drawn in one frame. */
struct Hud {
  std::vector<Line> lines;
  std::vector<Circle> circles;
  std::vector<Text> texts;
};

/** @brief The walk, as `gait/state` says it. */
struct WalkReading {
  std::string gait;     /**< being walked */
  std::string selected; /**< asked for */
  double pace{};        /**< 1 is the speed of the configuration */
  bool walking{};
  double x{};   /**< metres walked ahead */
  double y{};   /**< metres walked to the left */
  double yaw{}; /**< radians turned, anticlockwise from above */
};

/** @brief The two sticks, each axis from -1 to 1, up and right positive. */
struct SticksReading {
  double left_x{};
  double left_y{};
  double right_x{};
  double right_y{};
};

/**
 * @brief What the robot said last. A part that is absent fell silent.
 */
struct Readings {
  std::optional<bool> armed;       /**< `motion_enabled` */
  std::optional<bool> servo_ready; /**< `servo_ready` */
  std::optional<WalkReading> walk;
  std::optional<SticksReading> sticks;
};

/**
 * @brief Lay the readings over a picture of the given size.
 *
 * In the middle a reticle, above it the heading on a tape; top left whether the
 * robot may move, top right the walk, at the bottom the two sticks and the way
 * walked. A part that fell silent is shown as silent, never as its last value.
 *
 * Sizes follow the height of the picture, so the same drawing fits any stream.
 *
 * @throws std::invalid_argument unless both sizes are above zero
 */
[[nodiscard]] Hud ComposeHud(double t_width, double t_height, const Readings& t_readings);

}  // namespace hexapod::dashboard

#endif  // HEXAPOD_DASHBOARD_HUD_H_

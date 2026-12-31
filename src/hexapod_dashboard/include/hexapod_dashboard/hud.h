/**
 * @file hud.h
 * @brief The lines of text a viewer writes over the picture of the camera.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_DASHBOARD_HUD_H_
#define HEXAPOD_DASHBOARD_HUD_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace hexapod::dashboard {

/** @brief The walk, as `gait/state` says it. */
struct WalkReading {
  std::string gait;     /**< being walked */
  std::string selected; /**< asked for */
  double pace{};        /**< 1 is the speed of the configuration */
  bool walking{};
  double x{};              /**< metres walked ahead */
  double y{};              /**< metres walked to the left */
  std::string frozen_by{}; /**< the leg that does not reach the next moment of the walk, empty while it goes on */
  bool tilt_from_joypad{}; /**< the body leans as the joypad is held */
};

/** @brief The two sticks, each axis from -1 to 1, up and right positive. */
struct SticksReading {
  double left_x{};
  double left_y{};
  double right_x{};
  double right_y{};
};

/** @brief The picture of the camera, as its `camera_info` says it. */
struct CameraReading {
  std::uint32_t width{};  /**< pixels */
  std::uint32_t height{}; /**< pixels */
  double rate_hz{};       /**< messages a second that arrived lately */
};

/**
 * @brief What the robot said last. A part that is absent fell silent.
 */
struct Readings {
  std::optional<bool> armed;              /**< `motion_enabled` */
  std::optional<std::string> pose_source; /**< `pose_source`: whose poses the bridge follows */
  std::optional<bool> servo_ready;        /**< `servo_ready` */
  std::optional<WalkReading> walk;
  std::optional<SticksReading> sticks;
  std::optional<CameraReading> camera;
};

/**
 * @brief Say the readings in words, one line each, from the top down.
 *
 * Whether the robot may move, whose poses it follows, the servo node, the size and rate of the camera;
 * then the gait, its speed, walking or standing, the way walked, the leg that freezes the walk, and that the body leans
 * as the joypad is held; last a warning when the joypad cannot be read, and nothing when it can. A part that fell
 * silent is said to be silent, never shown at its last value.
 *
 * Only text: the viewer draws the heading and the sticks from their own topics.
 */
[[nodiscard]] std::vector<std::string> ComposeHud(const Readings& t_readings);

/** @brief The lines as `dashboard/hud` carries them: a line break between two, none at the end. */
[[nodiscard]] std::string JoinLines(std::span<const std::string> t_lines);

}  // namespace hexapod::dashboard

#endif  // HEXAPOD_DASHBOARD_HUD_H_

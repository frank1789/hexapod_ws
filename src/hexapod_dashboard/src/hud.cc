/**
 * @file hud.cc
 * @brief The lines of text a viewer writes over the picture of the camera.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_dashboard/hud.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>

namespace hexapod::dashboard {

namespace {

std::string GateLine(const std::optional<bool>& t_armed) {
  if (!t_armed) {
    return "BRIDGE SILENT";
  }
  return *t_armed ? "ARMED" : "STOPPED";
}

/** @brief In the words of the bridge, `PoseSource`; a word it does not have is not passed on. */
std::string SourceLine(const std::optional<std::string>& t_source) {
  if (!t_source) {
    return "POSE SOURCE SILENT";
  }
  if (*t_source == "maya") {
    return "POSES FROM MAYA";
  }
  if (*t_source == "walk") {
    return "POSES FROM THE WALK";
  }
  return *t_source == "none" ? "NO POSES" : "POSE SOURCE UNREADABLE";
}

std::string ServoLine(const std::optional<bool>& t_ready) {
  if (!t_ready) {
    return "SERVOS ABSENT";
  }
  return *t_ready ? "SERVOS READY" : "SERVOS NOT READY";
}

/** @brief As in `640x480 · 30 Hz`. */
std::string CameraLine(const std::optional<CameraReading>& t_camera) {
  if (!t_camera) {
    return "CAMERA SILENT";
  }
  if (const bool usable = std::isfinite(t_camera->rate_hz) && t_camera->rate_hz >= 0.0; !usable) {
    return "CAMERA UNREADABLE";
  }
  return std::format("{}x{} \u00b7 {:.0f} Hz", t_camera->width, t_camera->height, t_camera->rate_hz);
}

std::string InCapitals(std::string t_text) {
  std::ranges::transform(t_text, t_text.begin(),
                         [](const unsigned char t_letter) { return static_cast<char>(std::toupper(t_letter)); });
  return t_text;
}

/** @param t_is_followed whether the robot takes its poses from the walk; the body of a walk nobody follows moves
 * nothing */
void AddWalk(std::vector<std::string>& t_lines, const std::optional<WalkReading>& t_walk, const bool t_is_followed) {
  if (!t_walk) {
    t_lines.emplace_back("GAIT SILENT");
    return;
  }
  const std::string gait = InCapitals(t_walk->gait);
  t_lines.push_back(t_walk->selected == t_walk->gait ? gait : gait + " > " + t_walk->selected);
  t_lines.push_back(std::format("SPEED x{:.2f}", t_walk->pace));
  t_lines.emplace_back(t_walk->walking ? "WALKING" : "STANDING");
  t_lines.push_back(std::format("AHEAD {:+.2f} m  LEFT {:+.2f} m", t_walk->x, t_walk->y));
  if (!t_walk->frozen_by.empty()) {
    t_lines.push_back("FROZEN: " + InCapitals(t_walk->frozen_by) + " OUT OF REACH");
  }
  if (t_walk->tilt_from_joypad && t_is_followed) {
    t_lines.emplace_back("BODY TILTS WITH THE JOYPAD");
  }
}

void AddJoypadWarning(std::vector<std::string>& t_lines, const std::optional<SticksReading>& t_sticks) {
  if (!t_sticks) {
    t_lines.emplace_back("NO JOYPAD");
    return;
  }
  const bool usable = std::isfinite(t_sticks->left_x) && std::isfinite(t_sticks->left_y) &&
                      std::isfinite(t_sticks->right_x) && std::isfinite(t_sticks->right_y);
  if (!usable) {
    t_lines.emplace_back("JOYPAD UNREADABLE");
  }
}

}  // namespace

std::vector<std::string> ComposeHud(const Readings& t_readings) {
  std::vector<std::string> lines{GateLine(t_readings.armed)};
  // A bridge that is silent altogether is said once.
  if (t_readings.armed || t_readings.pose_source) {
    lines.push_back(SourceLine(t_readings.pose_source));
  }
  lines.push_back(ServoLine(t_readings.servo_ready));
  lines.push_back(CameraLine(t_readings.camera));
  AddWalk(lines, t_readings.walk, t_readings.armed == true && t_readings.pose_source == "walk");
  AddJoypadWarning(lines, t_readings.sticks);
  return lines;
}

std::string JoinLines(const std::span<const std::string> t_lines) {
  std::string text;
  for (const std::string& line : t_lines) {
    if (&line != &t_lines.front()) {
      text += '\n';
    }
    text += line;
  }
  return text;
}

}  // namespace hexapod::dashboard

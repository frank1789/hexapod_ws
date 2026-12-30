/**
 * @file camera_watchdog.h
 * @brief Notices a camera that streamed and then went silent.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_PERCEPTION_CAMERA_WATCHDOG_H_
#define HEXAPOD_PERCEPTION_CAMERA_WATCHDOG_H_

#include <chrono>
#include <optional>

namespace hexapod::perception {

/**
 * @brief Whether pictures that were arriving, or samples of the IMU, have stopped.
 *
 * It says nothing until the first picture: a camera that is not plugged in is
 * not a camera that froze, and restarting for it would only loop. After the
 * first, a silence longer than the patience is a stall.
 *
 * This exists because it happened: on 27 December 2026 the D455 reported
 * "Incomplete video frame detected" twice and then delivered no picture for
 * forty-nine minutes, while its node stayed up and logged nothing more.
 */
class StallDetector {
 public:
  using Clock = std::chrono::steady_clock;

  /** @throws std::invalid_argument if the patience is not above zero */
  explicit StallDetector(Clock::duration t_patience);

  /** @brief A picture arrived at `t_now`. */
  void Heard(Clock::time_point t_now);

  /** @brief Whether a picture has ever arrived. */
  [[nodiscard]] bool armed() const { return last_.has_value(); }

  /** @brief Whether pictures arrived once and none has for longer than the patience. */
  [[nodiscard]] bool Stalled(Clock::time_point t_now) const;

 private:
  Clock::duration patience_;
  std::optional<Clock::time_point> last_;
};

}  // namespace hexapod::perception

#endif  // HEXAPOD_PERCEPTION_CAMERA_WATCHDOG_H_

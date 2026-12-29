/**
 * @file rate_check.h
 * @brief Whether pictures come at the rate ffmpeg was told.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_PERCEPTION_RATE_CHECK_H_
#define HEXAPOD_PERCEPTION_RATE_CHECK_H_

#include <chrono>
#include <cstdint>
#include <optional>

namespace hexapod::perception {

/**
 * @brief Compares the pictures that arrive with the rate declared for them.
 *
 * ffmpeg dates the pictures by the declared rate, so a video of 15 a second
 * declared as 30 runs at twice the speed, and nothing else says so.
 *
 * It counts over kWindow at a time. A silence longer than kSilence starts the
 * count again: a camera that was restarted is not a slow one.
 */
class RateCheck {
 public:
  using Clock = std::chrono::steady_clock;

  static constexpr std::chrono::seconds kWindow{5};
  static constexpr std::chrono::seconds kSilence{2};
  /**
   * @brief How far from the declared rate is too far, as a part of it.
   *
   * A busy machine lost a sixth of the colour pictures, 25 of 30, and the next
   * rate the camera has is at least a third away.
   */
  static constexpr double kMargin{0.25};

  /** @throws std::invalid_argument if the rate is not above zero */
  explicit RateCheck(double t_declared_hz);

  /**
   * @brief A picture arrived at `t_now`.
   *
   * @return the measured rate, at the end of a window in which it was further
   *         than the margin from the declared one
   */
  [[nodiscard]] std::optional<double> Heard(Clock::time_point t_now);

 private:
  double declared_hz_;
  std::optional<Clock::time_point> start_;
  Clock::time_point last_;
  std::uint64_t intervals_{0};
};

}  // namespace hexapod::perception

#endif  // HEXAPOD_PERCEPTION_RATE_CHECK_H_

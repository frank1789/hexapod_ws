/**
 * @file depth_preview.h
 * @brief A picture of the depth sensor made small enough for a viewer on a slow link.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_PERCEPTION_DEPTH_PREVIEW_H_
#define HEXAPOD_PERCEPTION_DEPTH_PREVIEW_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "hexapod_perception/frame.h"

namespace hexapod::perception {

/** @brief The size of a picture after Decimate(). */
struct PreviewShape {
  std::size_t width{};
  std::size_t height{};
  /** @brief Bytes in a row: those of its pixels, no padding. */
  std::size_t step{};
};

/**
 * @brief Keep one pixel in `t_factor`, on one row in `t_factor`.
 *
 * The values are copied, never averaged: a mean of a wall and of a pixel the
 * camera could not resolve, which is 0, would be a distance nothing is at.
 * The picture keeps its encoding: `16UC1`, depth in millimetres, or `mono8`,
 * the infrared picture the depth is computed from. The same pixels of both are
 * kept, so the small ones still lie over each other.
 *
 * @param t_picture a `mono8` or a little-endian `16UC1` picture
 * @param t_factor 1 keeps every pixel
 * @param t_out the pixels kept, resized to hold them
 * @throws std::invalid_argument for another encoding, a big-endian picture, a
 *         factor of 0, or a picture shorter than its size says
 */
PreviewShape Decimate(const PictureView& t_picture, std::size_t t_factor, std::vector<std::uint8_t>& t_out);

/**
 * @brief Lets through at most so many pictures a second, and drops the rest.
 *
 * It keeps no queue: a picture that comes too soon is gone, so what goes out
 * is always the newest.
 */
class RateGate {
 public:
  using Clock = std::chrono::steady_clock;

  /** @throws std::invalid_argument if the rate is not above zero */
  explicit RateGate(double t_rate_hz);

  /** @brief Whether a picture arriving at `t_now` goes out. */
  [[nodiscard]] bool Pass(Clock::time_point t_now);

 private:
  Clock::duration period_;
  std::optional<Clock::time_point> last_;
};

}  // namespace hexapod::perception

#endif  // HEXAPOD_PERCEPTION_DEPTH_PREVIEW_H_

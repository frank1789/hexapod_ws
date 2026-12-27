/**
 * @file depth_heatmap.h
 * @brief Depth in millimetres, drawn as a picture in false colour.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_PERCEPTION_DEPTH_HEATMAP_H_
#define HEXAPOD_PERCEPTION_DEPTH_HEATMAP_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace hexapod::perception {

/** @brief Blue, green and red, in the order of ffmpeg's `bgr24`. */
using Bgr = std::array<std::uint8_t, 3>;

/**
 * @brief A JET ramp over a window of distances.
 *
 * The heatmap is something to look at, not to measure with: distances are
 * clipped to the window and spread over 256 colours, blue for near and red
 * for far. A pixel of zero is one the camera could not resolve, and stays
 * black rather than taking the colour of the near end.
 *
 * Every millimetre from 0 to 65535 has its colour worked out once, when the
 * object is made, so a frame costs one look-up a pixel.
 */
class DepthHeatmap {
 public:
  /**
   * @param t_near_m distance drawn at the near end of the ramp, in metres
   * @param t_far_m distance drawn at the far end, in metres
   * @throws std::invalid_argument if the far distance is not beyond the near one
   */
  DepthHeatmap(double t_near_m, double t_far_m);

  /** @brief The colour of one distance in millimetres. */
  [[nodiscard]] const Bgr& Colour(std::uint16_t t_millimetres) const { return table_[t_millimetres]; }

  /**
   * @brief Draw a little-endian 16-bit picture into `t_bgr`, three bytes a pixel.
   *
   * @param t_rows the picture, `t_step` bytes a row
   * @param t_step bytes from the start of a row to the start of the next; a
   *        driver may pad rows, so this is not assumed to be twice the width
   * @param t_bgr resized to `t_width * t_height * 3`
   * @throws std::invalid_argument if a row is shorter than its pixels, or the
   *         picture shorter than its rows
   */
  void Draw(std::span<const std::uint8_t> t_rows, std::size_t t_width, std::size_t t_height, std::size_t t_step,
            std::vector<std::uint8_t>& t_bgr) const;

 private:
  std::vector<Bgr> table_;
};

}  // namespace hexapod::perception

#endif  // HEXAPOD_PERCEPTION_DEPTH_HEATMAP_H_

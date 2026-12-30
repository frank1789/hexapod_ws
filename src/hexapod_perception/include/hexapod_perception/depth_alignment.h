/**
 * @file depth_alignment.h
 * @brief The depth picture, and the infrared one it is computed from, as the colour camera would have seen it.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_PERCEPTION_DEPTH_ALIGNMENT_H_
#define HEXAPOD_PERCEPTION_DEPTH_ALIGNMENT_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "hexapod_perception/depth_heatmap.h"
#include "hexapod_perception/depth_preview.h"
#include "hexapod_perception/frame.h"

namespace hexapod::perception {

/**
 * @brief How a lens draws, in pixels of its whole picture: the numbers of a `CameraInfo`.
 *
 * The centre of the first pixel is at 0, 0, as librealsense counts.
 */
struct LensIntrinsics {
  std::size_t width{};
  std::size_t height{};
  float fx{};
  float fy{};
  float ppx{};
  float ppy{};
  /** @brief k1, k2, p1, p2, k3 of `plumb_bob`. */
  std::array<float, 5> distortion{};

  bool operator==(const LensIntrinsics&) const = default;
};

/** @brief Where one camera sits seen from the other, as `realsense2_camera_msgs/msg/Extrinsics` has it. */
struct LensExtrinsics {
  /** @brief Column by column: the first three numbers are the first column. */
  std::array<float, 9> rotation{};
  /** @brief In metres. */
  std::array<float, 3> translation{};

  bool operator==(const LensExtrinsics&) const = default;
};

/**
 * @brief The intrinsics out of the fields of a `CameraInfo`.
 *
 * @param t_k the matrix K, row by row
 * @param t_model only `plumb_bob` is known here
 * @param t_d its coefficients, none or five
 * @throws std::invalid_argument for another model or number of coefficients,
 *         and for a lens without a size or a focal length, which is what the
 *         camera node sends when it has no calibration
 */
[[nodiscard]] LensIntrinsics ReadIntrinsics(std::size_t t_width, std::size_t t_height, std::span<const double, 9> t_k,
                                            std::string_view t_model, std::span<const double> t_d);

/**
 * @brief Refuse a depth lens that distorts.
 *
 * That of a D400 is rectified and never does, and the way back through a
 * distortion is not written here.
 *
 * @throws std::invalid_argument if a coefficient is not zero
 */
void CheckRectified(const LensIntrinsics& t_depth);

/**
 * @brief The extrinsics out of the fields of an `Extrinsics`.
 *
 * @throws std::invalid_argument if the nine numbers are not a rotation, and for
 *         the identity without a distance, which the camera node sends in place
 *         of a calibration it does not have. A transposed rotation is a
 *         rotation too, and cannot be told here.
 */
[[nodiscard]] LensExtrinsics ReadExtrinsics(std::span<const double, 9> t_rotation,
                                            std::span<const double, 3> t_translation);

/**
 * @brief What an aligned infrared picture shows where it has none: violet, blue first.
 *
 * Neither a grey nor on the ramp of DepthHeatmap, whose near end is a dark blue.
 */
constexpr Bgr kNoPlaceColour{112, 32, 96};

/**
 * @brief Lays a small depth picture over the colour picture.
 *
 * What `align_images` and `align_z_to_other` of librealsense 2.59.2 do
 * (src/proc/align.cpp): the two corners of each depth pixel become points in
 * the room, are moved to the colour camera, `colour = R * depth + t`, and drawn
 * by its lens. Every pixel of the rectangle between them gets the distance, and
 * where two depth pixels meet the nearer one stays. A rectangle that leaves the
 * picture is dropped whole. The distance is the one the depth camera measured:
 * the source does not turn it into the distance from the colour camera, which
 * differs by the 0.3 mm the two sit behind each other, and by the rotation.
 *
 * The lens of the colour picture distorts, by up to 5 pixels of 640, and
 * `rs2_project_point_to_pixel` for the model of the D455 is what is used here.
 * The versions for SSE and NEON, which a camera node really runs, leave that
 * out, so their picture differs from this one towards the edges. See doc/vision.md.
 *
 * **Both grids are smaller than the pictures the intrinsics are of, in two
 * ways.** Decimate() keeps the pixels 0, f, 2f...: pixel i of the small depth
 * *is* pixel i * f, so the focal lengths and the principal point are divided by
 * f. A pixel of the result *covers* f by f pixels of the colour picture, the
 * first of them 0 to f - 1, whose middle is at (f - 1) / 2: so its principal point is
 * (ppx + 0.5) / f - 0.5. That way the result and the colour picture lie on each
 * other when both are stretched to one rectangle.
 */
class DepthAlignment {
 public:
  /**
   * @param t_decimation what the depth was given to Decimate() with; the result
   *        is the colour picture divided by it, rounded up
   * @throws std::invalid_argument for a decimation of 0, and as CheckRectified()
   */
  DepthAlignment(const LensIntrinsics& t_depth, const LensIntrinsics& t_colour, const LensExtrinsics& t_depth_to_colour,
                 std::size_t t_decimation);

  /**
   * @brief The small depth picture in the pixels of the small colour picture.
   *
   * Zero is no data, before and after: a pixel nothing falls on stays zero.
   *
   * @param t_depth what Decimate() made of a `16UC1` picture, millimetres
   * @param t_out resized to hold the result, `16UC1` without padding
   * @throws std::invalid_argument for a picture of another encoding or size
   *         than the depth lens gives, or shorter than its rows
   */
  PreviewShape Align(const PictureView& t_depth, std::vector<std::uint8_t>& t_out);

  /**
   * @brief The small infrared picture where the depth picture given to Align() last lies.
   *
   * The depth is computed in the picture of the left infrared lens, so pixel i of
   * the one is pixel i of the other: each infrared pixel goes where the depth of the
   * same pixel went, and where two met the one of the nearer thing shows. **A pixel
   * without a distance has no place**, however bright, and what no pixel falls on is
   * `kNoPlaceColour`: `bgr8`, because no grey would tell a hole from the dark.
   *
   * @param t_infrared what Decimate() made of a `mono8` picture of the same moment as
   *        that depth, which cannot be told here
   * @param t_out resized to hold the result, `bgr8` without padding
   * @throws std::invalid_argument before the first depth, and for a picture of another
   *         encoding or size than the depth, or shorter than its rows
   */
  PreviewShape AlignInfrared(const PictureView& t_infrared, std::vector<std::uint8_t>& t_out) const;

 private:
  /** @brief A lens on one of the small grids. */
  struct Grid {
    std::size_t width{};
    std::size_t height{};
    float fx{};
    float fy{};
    float ppx{};
    float ppy{};
  };
  /** @brief A place in the result, before it is rounded to a pixel. */
  struct Place {
    float x{};
    float y{};
  };
  using Direction = std::array<float, 3>;

  /** @brief Where the colour camera sees what lies `t_metres` along a turned direction of the depth camera. */
  [[nodiscard]] Place Project(const Direction& t_direction, float t_metres) const;
  /** @brief Write one distance, and whose it is, to every pixel between two corners, unless something nearer is there.
   */
  void Fill(const Place& t_first, const Place& t_last, std::uint16_t t_millimetres, std::uint32_t t_source);

  Grid depth_;
  Grid colour_;
  std::array<float, 5> distortion_;
  std::array<float, 3> translation_;
  /** @brief The direction of the corners between pixels, turned to the colour camera: by column, and by row. */
  std::vector<Direction> across_;
  std::vector<Direction> down_;
  /** @brief The result while it is made. */
  std::vector<std::uint16_t> nearest_;
  /** @brief The depth pixel each of `nearest_` came from, for AlignInfrared(). Only of use where there is a distance.
   */
  std::vector<std::uint32_t> source_;
};

}  // namespace hexapod::perception

#endif  // HEXAPOD_PERCEPTION_DEPTH_ALIGNMENT_H_

/**
 * @file splat_ply.h
 * @brief Reads the Gaussians of a splat from the `.ply` that 3DGS trainers write.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_VOXEL_SPLAT_PLY_H_
#define HEXAPOD_VOXEL_SPLAT_PLY_H_

#include <array>
#include <filesystem>
#include <istream>
#include <vector>

namespace hexapod::voxel {

/** @brief One Gaussian, as it is and not as the file encodes it. */
struct Gaussian {
  std::array<float, 3> centre{};
  /** @brief Standard deviation along each of its own axes, in metres. Above zero. */
  std::array<float, 3> scale{};
  /** @brief Unit quaternion w, x, y, z that turns its own axes into those of the splat. */
  std::array<float, 4> rotation{1.0F, 0.0F, 0.0F, 0.0F};
  /** @brief From 0 to 1. */
  float opacity{};
};

/**
 * @brief Read a whole splat.
 *
 * Takes binary little-endian files with one element, `vertex`, whose properties
 * x, y, z, scale_0..2 (logarithms), rot_0..3 (w first) and opacity (logit) are
 * floats. Other properties, the colours for one, are skipped.
 *
 * @throws std::runtime_error naming what is wrong: the header, a missing
 * property, a number that is not finite, a scale or a rotation of zero, or a
 * count that does not match the data
 */
std::vector<Gaussian> ReadSplat(std::istream& t_input);

/** @brief The same from a file. @throws std::runtime_error also if it cannot be opened */
std::vector<Gaussian> ReadSplat(const std::filesystem::path& t_path);

}  // namespace hexapod::voxel

#endif  // HEXAPOD_VOXEL_SPLAT_PLY_H_

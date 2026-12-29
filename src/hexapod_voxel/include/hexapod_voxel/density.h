/**
 * @file density.h
 * @brief How much of the splat is in each voxel, and which voxels that makes solid.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_VOXEL_DENSITY_H_
#define HEXAPOD_VOXEL_DENSITY_H_

#include <cstdint>
#include <span>

#include "hexapod_voxel/grid.h"
#include "hexapod_voxel/splat_ply.h"

namespace hexapod::voxel {

struct DensityRules {
  /** @brief Standard deviations beyond which a Gaussian counts for nothing. splat-transform: 3. */
  double cutoff{3.0};
  /** @brief Gaussians fainter than this are left out. splat-transform keeps all: 0. */
  double min_opacity{0.0};
};

/** @brief What a sum of 1 is stored as. Whole numbers make the sum independent of the order. */
inline constexpr double kDensityUnit{65536.0};

struct Density {
  /** @brief The sum of each voxel times @ref kDensityUnit. */
  Grid<std::uint32_t> sums;
  /** @brief How many times a Gaussian was added to a voxel. */
  std::uint64_t additions{0};
};

/**
 * @brief The box around every Gaussian, out to the cut-off.
 * @throws std::invalid_argument if no Gaussian is left to put in it
 */
Box BoundsOf(std::span<const Gaussian> t_gaussians, const DensityRules& t_rules);

/**
 * @brief Add up the Gaussians near each voxel.
 *
 * Each adds opacity · exp(-d² / 2), where d is its Mahalanobis distance, in
 * standard deviations, to the point of the voxel nearest to its centre along x,
 * y and z. A Gaussian further than the cut-off there adds nothing.
 *
 * @throws std::invalid_argument if the cut-off is not above zero
 */
Density AccumulateDensity(std::span<const Gaussian> t_gaussians, const GridFrame& t_frame, const DensityRules& t_rules);

/**
 * @brief Which voxels are solid: those with 1 - exp(-sum) of at least t_opacity.
 * @throws std::invalid_argument if t_opacity is not between 0 and 1, both excluded
 */
Mask Threshold(const Grid<std::uint32_t>& t_sums, double t_opacity);

}  // namespace hexapod::voxel

#endif  // HEXAPOD_VOXEL_DENSITY_H_

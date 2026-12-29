/**
 * @file full_pass.h
 * @brief All the steps from Gaussians to a collision mesh, over the whole splat.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_VOXEL_FULL_PASS_H_
#define HEXAPOD_VOXEL_FULL_PASS_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "hexapod_voxel/density.h"
#include "hexapod_voxel/grid.h"
#include "hexapod_voxel/mesh.h"
#include "hexapod_voxel/splat_ply.h"

namespace hexapod::voxel {

/** @brief Metres and voxels. doc/voxel.md says where each default comes from. */
struct FullPassSettings {
  double voxel{0.02};
  /** @brief Where the centre of the capsule starts. It has no default on purpose. */
  Vector3 seed{};
  double capsule_radius{0.24};
  double capsule_height{0.25};
  UpAxis up{UpAxis::kPlusZ};
  /** @brief The part of the splat to work on. Without one, all of it. */
  std::optional<Box> box;
  DensityRules density;
  double opacity_threshold{0.1};
  std::size_t max_island{1};
  std::size_t max_hole{1};
  /** @brief How much the walls are thickened to find the outside. 0 leaves that step out. */
  double exterior_thickness{0.0};
  std::uint64_t max_voxels{std::uint64_t{1} << 28U};
};

struct FullPassResult {
  GridFrame frame;
  /** @brief Solid by density, after the clean-up. */
  Mask seen;
  /** @brief Where the capsule gets to. */
  Mask free;
  CollisionMesh mesh;
};

/** @brief Told after each step: its name, how long it took and what came out. */
using StepObserver = std::function<void(std::string_view t_step, double t_seconds, const std::string& t_outcome)>;

/**
 * @brief Run every step once.
 * @throws std::invalid_argument for a setting that cannot be, for a seed that is
 * outside, in a solid or too tight for the capsule, and for one that the
 * exterior reaches; also if nothing in the grid is solid
 */
FullPassResult RunFullPass(std::span<const Gaussian> t_gaussians, const FullPassSettings& t_settings,
                           const StepObserver& t_observer);

}  // namespace hexapod::voxel

#endif  // HEXAPOD_VOXEL_FULL_PASS_H_

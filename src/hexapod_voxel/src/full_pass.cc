/**
 * @file full_pass.cc
 * @brief Implementation of the full pass.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_voxel/full_pass.h"

#include <chrono>
#include <format>
#include <stdexcept>
#include <utility>

#include "hexapod_voxel/carve.h"
#include "hexapod_voxel/cleanup.h"
#include "hexapod_voxel/exterior.h"

namespace hexapod::voxel {

namespace {

/** @brief Tells the observer about a step and the time since the last one. */
class Clock {
 public:
  explicit Clock(const StepObserver& t_observer) : observer_{&t_observer} {}

  void Finished(std::string_view t_step, const std::string& t_outcome) {
    const std::chrono::duration<double> passed = std::chrono::steady_clock::now() - last_;
    if (*observer_) {
      (*observer_)(t_step, passed.count(), t_outcome);
    }
    last_ = std::chrono::steady_clock::now();
  }

 private:
  const StepObserver* observer_;
  std::chrono::steady_clock::time_point last_{std::chrono::steady_clock::now()};
};

/** @brief The voxels the capsule may not enter: those seen, and the outside if it is asked for. */
Mask Closed(const Mask& t_seen, const Cell& t_seed, std::int32_t t_thickness, Clock& t_clock) {
  Mask closed = t_seen;
  if (t_thickness == 0) {
    t_clock.Finished("exterior", "left out");
    return closed;
  }
  const Mask exterior = FindExterior(t_seen, t_thickness);
  if (exterior.At(t_seed) != 0) {
    throw std::invalid_argument(
        "the seed can be reached from outside of the grid: thicken the walls more for the exterior, or leave that "
        "step out");
  }
  for (std::size_t index = 0; index < closed.count(); ++index) {
    closed.values()[index] |= exterior.values()[index];
  }
  t_clock.Finished("exterior", std::format("{} voxels outside", CountSet(exterior)));
  return closed;
}

}  // namespace

FullPassResult RunFullPass(std::span<const Gaussian> t_gaussians, const FullPassSettings& t_settings,
                           const StepObserver& t_observer) {
  Clock clock{t_observer};
  const GridFrame frame =
      GridFrame::Covering(t_settings.box ? *t_settings.box : BoundsOf(t_gaussians, t_settings.density),
                          t_settings.voxel, t_settings.max_voxels);
  // Checked before the long steps, not after them.
  const Cell reach =
      CapsuleReach(t_settings.capsule_radius, t_settings.capsule_height, t_settings.voxel, t_settings.up);
  const std::int32_t thickness = VoxelsIn(t_settings.exterior_thickness, t_settings.voxel);
  const Cell seed = frame.CellAt(t_settings.seed);
  if (!Contains(frame.size, seed)) {
    throw std::invalid_argument("the seed is outside of the grid");
  }
  const Vector3 corner = frame.CornerOf({0, 0, 0});
  clock.Finished(
      "grid", std::format("{} x {} x {} = {} voxels of {} m from {:.3f}, {:.3f}, {:.3f}", frame.size[0], frame.size[1],
                          frame.size[2], CountOf(frame.size), frame.voxel, corner[0], corner[1], corner[2]));

  // The sums take four bytes a voxel, so they are gone before the next step.
  Mask seen = [&] {
    const Density density = AccumulateDensity(t_gaussians, frame, t_settings.density);
    clock.Finished("density", std::format("{} Gaussians, {} additions", t_gaussians.size(), density.additions));
    return Threshold(density.sums, t_settings.opacity_threshold);
  }();
  clock.Finished("threshold", std::format("{} solid voxels", CountSet(seen)));

  const std::size_t removed = RemoveIslands(seen, t_settings.max_island);
  const std::size_t filled = FillHoles(seen, t_settings.max_hole);
  if (CountSet(seen) == 0) {
    // Without this, a box beside the map would come out as one large free space.
    throw std::invalid_argument("nothing in the grid is solid: the box or the thresholds leave no Gaussian");
  }
  clock.Finished("clean-up", std::format("{} voxels removed, {} filled", removed, filled));

  Mask free = Carve(Closed(seen, seed, thickness, clock), seed, reach);
  clock.Finished("carve", std::format("{} free voxels", CountSet(free)));

  CollisionMesh mesh = BuildMesh(free, seen, frame);
  clock.Finished("mesh", std::format("{} triangles seen, {} invented", mesh.seen.indices.size() / 3,
                                     mesh.invented.indices.size() / 3));
  return {.frame = frame, .seen = std::move(seen), .free = std::move(free), .mesh = std::move(mesh)};
}

}  // namespace hexapod::voxel

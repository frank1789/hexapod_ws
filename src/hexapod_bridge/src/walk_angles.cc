/**
 * @file walk_angles.cc
 * @brief Checks a pose of the walk before it may move the robot.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_bridge/walk_angles.h"

#include <fmt/format.h>

#include <numbers>
#include <set>
#include <stdexcept>
#include <string_view>

namespace hexapod::bridge {

void CheckWalkAngles(const std::span<const std::string> t_names, const std::span<const double> t_radians) {
  if (t_names.size() != kWalkJoints || t_radians.size() != kWalkJoints) {
    throw std::invalid_argument(fmt::format("a pose of the walk has {} names and {} angles, not {} of each",
                                            t_names.size(), t_radians.size(), kWalkJoints));
  }
  std::set<std::string_view> seen;
  for (std::size_t joint = 0; joint < kWalkJoints; ++joint) {
    if (t_names[joint].empty() || !seen.insert(t_names[joint]).second) {
      throw std::invalid_argument(fmt::format("a pose of the walk names '{}' twice or not at all", t_names[joint]));
    }
    // Also false for what is no number.
    if (const bool within = t_radians[joint] >= 0.0 && t_radians[joint] <= std::numbers::pi; !within) {
      throw std::invalid_argument(
          fmt::format("the walk asks {} for {} radians, outside 0 to pi", t_names[joint], t_radians[joint]));
    }
  }
}

}  // namespace hexapod::bridge

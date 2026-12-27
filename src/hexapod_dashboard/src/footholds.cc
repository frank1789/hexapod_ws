/**
 * @file footholds.cc
 * @brief Where the walk says the feet are, and which of them stand.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_dashboard/footholds.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace hexapod::dashboard {

std::array<Foothold, kLegCount> ComposeFootholds(const std::span<const double> t_x, const std::span<const double> t_y,
                                                 const std::span<const double> t_z, const double t_ground_tolerance_m) {
  if (const bool usable = std::isfinite(t_ground_tolerance_m) && t_ground_tolerance_m >= 0.0; !usable) {
    throw std::invalid_argument("the height up to which a foot stands must be zero or above");
  }
  const auto finite = [](const double t_value) { return std::isfinite(t_value); };
  for (const auto& axis : {t_x, t_y, t_z}) {
    if (axis.size() != kLegCount) {
      throw std::invalid_argument("the feet need one number for each of the six legs");
    }
    if (!std::ranges::all_of(axis, finite)) {
      throw std::invalid_argument("the place of a foot is not made of numbers");
    }
  }
  std::array<Foothold, kLegCount> footholds;
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    const bool on_ground = t_z[leg] <= t_ground_tolerance_m;
    footholds.at(leg) = {.leg = kLegNames.at(leg),
                         .x = t_x[leg],
                         .y = t_y[leg],
                         .z = t_z[leg],
                         .on_ground = on_ground,
                         .colour = on_ground ? kFootOnGround : kFootInAir};
  }
  return footholds;
}

}  // namespace hexapod::dashboard

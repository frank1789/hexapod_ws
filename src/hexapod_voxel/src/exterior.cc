/**
 * @file exterior.cc
 * @brief Implementation of the search for the outside.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_voxel/exterior.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>

#include "hexapod_voxel/morphology.h"

namespace hexapod::voxel {

namespace {

/** @brief Copy a block of t_size cells from one grid into another. */
void CopyRows(const Mask& t_from, Mask& t_to, const Cell& t_from_first, const Cell& t_to_first, const Cell& t_size) {
  for (std::int32_t layer = 0; layer < t_size[2]; ++layer) {
    for (std::int32_t row = 0; row < t_size[1]; ++row) {
      const std::size_t source = t_from.IndexOf({t_from_first[0], t_from_first[1] + row, t_from_first[2] + layer});
      const std::size_t target = t_to.IndexOf({t_to_first[0], t_to_first[1] + row, t_to_first[2] + layer});
      std::copy_n(t_from.values().begin() + static_cast<std::ptrdiff_t>(source), t_size[0],
                  t_to.values().begin() + static_cast<std::ptrdiff_t>(target));
    }
  }
}

}  // namespace

Mask FindExterior(const Mask& t_solid, std::int32_t t_thickness) {
  if (t_thickness < 0) {
    throw std::invalid_argument("walls cannot be thickened by less than nothing");
  }
  // A margin of air around the grid, wider than the thickened walls reach. Its
  // corner is outside and its air is one piece, so one flood finds all of it.
  const std::int32_t margin = t_thickness + 1;
  const Cell offset{margin, margin, margin};
  const Cell reach{t_thickness, t_thickness, t_thickness};
  Mask padded{{t_solid.size()[0] + (2 * margin), t_solid.size()[1] + (2 * margin), t_solid.size()[2] + (2 * margin)}};
  CopyRows(t_solid, padded, {0, 0, 0}, offset, t_solid.size());

  padded = Dilate(padded, reach, Beyond::kUnset);
  padded = Reachable(padded, 0);
  padded = Dilate(padded, reach, Beyond::kUnset);

  Mask exterior{t_solid.size()};
  CopyRows(padded, exterior, offset, {0, 0, 0}, t_solid.size());
  return exterior;
}

}  // namespace hexapod::voxel

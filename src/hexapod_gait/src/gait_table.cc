/**
 * @file gait_table.cc
 * @brief Looking a gait up by its name.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gait/gait_table.h"

namespace hexapod::gait {

std::optional<std::size_t> FindGait(const std::string_view t_name) noexcept {
  for (std::size_t index = 0; index < kGaits.size(); ++index) {
    if (kGaits.at(index).name == t_name) {
      return index;
    }
  }
  return std::nullopt;
}

}  // namespace hexapod::gait

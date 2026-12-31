/**
 * @file trouble.cc
 * @brief When a failure that may come back at every try is worth a line.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_logger/trouble.h"

namespace hexapod::logger {

bool Trouble::Fails(const SteadyTime t_now) {
  if (is_told_ || (last_told_ && t_now - *last_told_ < least_between_)) {
    return false;
  }
  is_told_ = true;
  last_told_ = t_now;
  return true;
}

}  // namespace hexapod::logger

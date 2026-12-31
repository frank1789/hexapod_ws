/**
 * @file offer.cc
 * @brief Whether a publisher and a subscription are joined by the middleware.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_logger/offer.h"

namespace hexapod::logger {

std::optional<Mismatch> FindMismatch(const Offer& t_offered, const Offer& t_asked) {
  if (t_offered.type != t_asked.type) {
    return Mismatch{.offered = t_offered.type, .asked = t_asked.type};
  }
  if (t_asked.is_reliable && !t_offered.is_reliable) {
    return Mismatch{.offered = "best effort", .asked = "reliable"};
  }
  if (t_asked.keeps_the_last && !t_offered.keeps_the_last) {
    return Mismatch{.offered = "volatile", .asked = "transient local"};
  }
  return std::nullopt;
}

}  // namespace hexapod::logger

/**
 * @file offer.h
 * @brief Whether a publisher and a subscription are joined by the middleware.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_LOGGER_OFFER_H_
#define HEXAPOD_LOGGER_OFFER_H_

#include <optional>
#include <string>

namespace hexapod::logger {

/** @brief What a publisher offers, or a subscription asks for, as far as it decides whether they are joined. */
struct Offer {
  std::string type;
  bool is_reliable{};
  bool keeps_the_last{}; /**< for whoever comes later: transient local */
};

/** @brief What does not fit, in words. */
struct Mismatch {
  std::string offered;
  std::string asked;
};

/** @brief Why nothing will come through, or nothing when it will: more than was asked for fits too. */
[[nodiscard]] std::optional<Mismatch> FindMismatch(const Offer& t_offered, const Offer& t_asked);

}  // namespace hexapod::logger

#endif  // HEXAPOD_LOGGER_OFFER_H_

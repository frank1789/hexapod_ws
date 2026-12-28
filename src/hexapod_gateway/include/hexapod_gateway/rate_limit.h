/**
 * @file rate_limit.h
 * @brief Lets through so many messages a second at most.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GATEWAY_RATE_LIMIT_H_
#define HEXAPOD_GATEWAY_RATE_LIMIT_H_

#include <chrono>

namespace hexapod::gateway {

/**
 * @brief For a topic that is faster than a person can read.
 *
 * On average it reaches its rate also when that is no whole part of the rate of the topic:
 * of 20 messages a second, 15 pass a limit of 15, where a mere "wait so long after the last
 * one" would let 10 through.
 */
class RateLimit {
 public:
  using Clock = std::chrono::steady_clock;

  /** @throws std::invalid_argument unless the rate is above zero and finite */
  explicit RateLimit(double t_rate_hz);

  /** @brief Whether the message that arrived now may pass. */
  [[nodiscard]] bool Pass(Clock::time_point t_now);

 private:
  Clock::duration period_;
  Clock::time_point due_;
};

}  // namespace hexapod::gateway

#endif  // HEXAPOD_GATEWAY_RATE_LIMIT_H_

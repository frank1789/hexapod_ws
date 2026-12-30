/**
 * @file sampler.cc
 * @brief When a topic is due to be written, and whether it says anything new.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_logger/sampler.h"

#include <stdexcept>
#include <utility>

namespace hexapod::logger {

Sampler::Sampler(const Duration t_period, const Duration t_repeat_after)
    : period_{t_period}, repeat_after_{t_repeat_after} {
  if (t_period <= Duration::zero() || t_repeat_after <= Duration::zero()) {
    throw std::invalid_argument("the times of a sampled topic must be above zero");
  }
}

void Sampler::Note(const Moment& t_now, const std::optional<WallTime> t_stamp) {
  newest_ = {.at = t_now.wall, .stamp = t_stamp, .messages = newest_.messages + 1};
}

std::optional<Sampler::Heard> Sampler::Due(const SteadyTime t_now) {
  if (newest_.messages == 0 || (looked_ && t_now - *looked_ < period_)) {
    return std::nullopt;
  }
  looked_ = t_now;
  return std::exchange(newest_, Heard{});
}

bool Sampler::Keep(const std::string& t_content, const bool t_must, const SteadyTime t_now) {
  if (!t_must && written_ && t_now - *written_ < repeat_after_ && t_content == content_) {
    return false;
  }
  written_ = t_now;
  content_ = t_content;
  return true;
}

}  // namespace hexapod::logger

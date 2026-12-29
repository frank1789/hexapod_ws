/**
 * @file rate_check.cc
 * @brief Whether pictures come at the rate ffmpeg was told.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_perception/rate_check.h"

#include <cmath>
#include <stdexcept>

namespace hexapod::perception {

RateCheck::RateCheck(const double t_declared_hz) : declared_hz_{t_declared_hz} {
  if (!std::isfinite(t_declared_hz) || t_declared_hz <= 0.0) {
    throw std::invalid_argument("the declared rate must be above zero");
  }
}

std::optional<double> RateCheck::Heard(const Clock::time_point t_now) {
  if (!start_ || t_now - last_ > kSilence) {
    start_ = t_now;
    last_ = t_now;
    intervals_ = 0;
    return std::nullopt;
  }
  last_ = t_now;
  ++intervals_;
  const std::chrono::duration<double> elapsed = t_now - *start_;
  if (elapsed < kWindow) {
    return std::nullopt;
  }
  const double measured_hz = static_cast<double>(intervals_) / elapsed.count();
  start_ = t_now;
  intervals_ = 0;
  if (std::abs(measured_hz - declared_hz_) <= kMargin * declared_hz_) {
    return std::nullopt;
  }
  return measured_hz;
}

}  // namespace hexapod::perception

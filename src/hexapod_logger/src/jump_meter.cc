/**
 * @file jump_meter.cc
 * @brief The largest step of a joint between two poses, over every pose and not only those written.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_logger/jump_meter.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <utility>

namespace hexapod::logger {

void JumpMeter::Update(const std::vector<std::string>& t_names, const std::vector<double>& t_degrees,
                       const SteadyTime t_now) {
  for (std::size_t i = 0; i < std::min(t_names.size(), t_degrees.size()); ++i) {
    const auto [place, is_new] = joints_.try_emplace(t_names[i], Joint{.degrees = t_degrees[i], .at = t_now});
    if (is_new) {
      continue;
    }
    Joint& joint = place->second;
    const double jump = std::abs(t_degrees[i] - joint.degrees);
    if (jump > largest_.degrees) {
      largest_ = {
          .joint = t_names[i], .degrees = jump, .seconds = std::chrono::duration<double>{t_now - joint.at}.count()};
    }
    joint = {.degrees = t_degrees[i], .at = t_now};
  }
}

JumpMeter::Jump JumpMeter::Take() { return std::exchange(largest_, {}); }

}  // namespace hexapod::logger

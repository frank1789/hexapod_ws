/**
 * @file arrivals.cc
 * @brief Puts messages that were fetched from many topics back into the order they came in.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_logger/arrivals.h"

#include <algorithm>
#include <utility>

namespace hexapod::logger {

void Arrivals::Add(const WallTime t_stamp, std::function<void()> t_handle) {
  waiting_.push_back({.stamp = t_stamp, .handle = std::move(t_handle)});
}

void Arrivals::Handle(const WallTime t_begun) {
  std::vector<Arrival> later;
  for (Arrival& arrival : waiting_) {
    if (arrival.stamp > t_begun && !arrival.has_waited) {
      arrival.has_waited = true;
      later.push_back(std::move(arrival));
      arrival.handle = nullptr;
    }
  }
  std::erase_if(waiting_, [](const Arrival& t_arrival) { return !t_arrival.handle; });
  HandleAll();
  waiting_ = std::move(later);
}

void Arrivals::HandleAll() {
  std::ranges::stable_sort(waiting_, {}, &Arrival::stamp);
  for (const Arrival& arrival : std::exchange(waiting_, {})) {
    arrival.handle();
  }
}

}  // namespace hexapod::logger

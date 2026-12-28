/**
 * @file outbox.cc
 * @brief What waits to be sent: the newest frame of each feed and nothing older.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gateway/outbox.h"

#include <utility>

namespace hexapod::gateway {

Outbox::Outbox(const std::size_t t_feeds) : places_(t_feeds) {}

bool Outbox::Put(Frame t_frame) {
  std::optional<Frame>& place = places_.at(t_frame.feed);
  const bool replaced = place.has_value();
  place = std::move(t_frame);
  return replaced;
}

void Outbox::Clear(const std::size_t t_feed) { places_.at(t_feed).reset(); }

std::optional<Frame> Outbox::Take() {
  for (std::size_t step = 0; step < places_.size(); ++step) {
    std::optional<Frame>& place = places_[next_];
    next_ = (next_ + 1) % places_.size();
    if (place) {
      return std::exchange(place, std::nullopt);
    }
  }
  return std::nullopt;
}

}  // namespace hexapod::gateway

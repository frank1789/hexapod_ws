/**
 * @file arm_tickets.cc
 * @brief Tells a request to arm made just now from one made before a stop.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_bridge/arm_tickets.h"

#include <stdexcept>

namespace hexapod::bridge {

ArmTickets::ArmTickets(const std::chrono::milliseconds t_window, const std::uint64_t t_seed)
    : window_{t_window}, numbers_{t_seed} {
  if (t_window <= std::chrono::milliseconds::zero()) {
    throw std::invalid_argument("the window of a ticket must be greater than zero");
  }
}

std::uint64_t ArmTickets::Current(const TimePoint t_now) noexcept {
  if (!current_.has_value() || t_now - current_->at >= window_ / 2) {
    previous_ = current_;
    auto ticket = numbers_();
    while (ticket == kNone) {
      ticket = numbers_();
    }
    current_ = Issued{.ticket = ticket, .at = t_now};
  }
  return current_->ticket;
}

bool ArmTickets::Accepts(const std::uint64_t t_ticket, const TimePoint t_now) const noexcept {
  return t_ticket != kNone && (Good(current_, t_ticket, t_now) || Good(previous_, t_ticket, t_now));
}

void ArmTickets::RevokeAll() noexcept {
  current_.reset();
  previous_.reset();
}

bool ArmTickets::Good(const std::optional<Issued>& t_issued, const std::uint64_t t_ticket,
                      const TimePoint t_now) const noexcept {
  return t_issued.has_value() && t_issued->ticket == t_ticket && t_now - t_issued->at < window_;
}

}  // namespace hexapod::bridge

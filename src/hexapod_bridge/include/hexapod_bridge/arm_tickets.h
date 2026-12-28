/**
 * @file arm_tickets.h
 * @brief Tells a request to arm made just now from one made before a stop.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_BRIDGE_ARM_TICKETS_H_
#define HEXAPOD_BRIDGE_ARM_TICKETS_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <random>

namespace hexapod::bridge {

/**
 * @brief Issues the tickets a request to arm over the network has to carry.
 *
 * A ticket is worth something for the window at most, and nothing once RevokeAll()
 * was called. It is replaced after half the window, and the one before it stays good
 * until its own end, so whoever took a ticket just now has half the window to use it.
 *
 * The numbers are drawn at random: a bridge that was started again does not accept what
 * the one before it issued. They are no secret, and prove nothing about who asks.
 *
 * Free of ROS, and holds no clock.
 */
class ArmTickets {
 public:
  using TimePoint = std::chrono::steady_clock::time_point;

  /** @brief No ticket. Never issued. */
  static constexpr std::uint64_t kNone{0};

  /**
   * @param t_window the longest a ticket is accepted
   * @param t_seed of the numbers; another one at every start
   *
   * @throws std::invalid_argument if the window is not positive.
   */
  ArmTickets(std::chrono::milliseconds t_window, std::uint64_t t_seed);

  /** @brief The ticket to hand out now. */
  std::uint64_t Current(TimePoint t_now) noexcept;

  /** @brief Whether a ticket was issued, is not too old, and no stop came since. */
  [[nodiscard]] bool Accepts(std::uint64_t t_ticket, TimePoint t_now) const noexcept;

  /** @brief Make every ticket issued so far worthless. */
  void RevokeAll() noexcept;

 private:
  struct Issued {
    std::uint64_t ticket;
    TimePoint at;
  };

  [[nodiscard]] bool Good(const std::optional<Issued>& t_issued, std::uint64_t t_ticket,
                          TimePoint t_now) const noexcept;

  std::chrono::milliseconds window_;
  std::mt19937_64 numbers_;
  std::optional<Issued> current_;
  std::optional<Issued> previous_;
};

}  // namespace hexapod::bridge

#endif  // HEXAPOD_BRIDGE_ARM_TICKETS_H_

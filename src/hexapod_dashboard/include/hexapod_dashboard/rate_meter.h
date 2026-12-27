/**
 * @file rate_meter.h
 * @brief How many messages a second arrived lately.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_DASHBOARD_RATE_METER_H_
#define HEXAPOD_DASHBOARD_RATE_METER_H_

#include <chrono>
#include <deque>

namespace hexapod::dashboard {

/**
 * @brief Counts the arrivals of the last while and says them as a rate.
 *
 * The rate is the number of arrivals inside the window, divided by its length:
 * a topic that fell silent reads 0 once the window has passed, and one that
 * just started reads low until the window is full. It is what arrived here,
 * not what the sender meant to send.
 */
class RateMeter {
 public:
  using Clock = std::chrono::steady_clock;

  /**
   * @param t_window how far back the arrivals are counted
   * @throws std::invalid_argument unless the window is above zero
   */
  explicit RateMeter(Clock::duration t_window);

  /**
   * @brief Note one arrival.
   *
   * @throws std::invalid_argument on a moment before the arrival noted last
   */
  void Mark(Clock::time_point t_at);

  /** @brief Arrivals a second over the window that ends at `t_now`; 0 when there were none. */
  [[nodiscard]] double Rate(Clock::time_point t_now) const;

 private:
  Clock::duration window_;
  std::deque<Clock::time_point> arrivals_;
};

}  // namespace hexapod::dashboard

#endif  // HEXAPOD_DASHBOARD_RATE_METER_H_

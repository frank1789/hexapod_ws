/**
 * @file arrivals.h
 * @brief Puts messages that were fetched from many topics back into the order they came in.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_LOGGER_ARRIVALS_H_
#define HEXAPOD_LOGGER_ARRIVALS_H_

#include <functional>
#include <vector>

#include "hexapod_logger/line.h"

namespace hexapod::logger {

/**
 * @brief The messages that were fetched and not handled yet.
 *
 * The topics are emptied one after the other. What comes meanwhile is found on the later ones and
 * not on those that were emptied before it came, so it waits for the next fetch, which has the rest.
 */
class Arrivals {
 public:
  /** @param t_stamp when it came, as the middleware has it: the order is by this alone */
  void Add(WallTime t_stamp, std::function<void()> t_handle);

  /** @brief Handle what had come when the fetch began, the oldest first, and what waited before. */
  void Handle(WallTime t_begun);

  /** @brief Handle all of it: there is no next fetch. */
  void HandleAll();

 private:
  struct Arrival {
    WallTime stamp;
    std::function<void()> handle;
    /** @brief No message waits twice: a clock that was set back would keep it for as long. */
    bool has_waited{};
  };

  std::vector<Arrival> waiting_;
};

}  // namespace hexapod::logger

#endif  // HEXAPOD_LOGGER_ARRIVALS_H_

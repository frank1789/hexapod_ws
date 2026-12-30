/**
 * @file line_budget.h
 * @brief How many lines a second one node may put into the log.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_LOGGER_LINE_BUDGET_H_
#define HEXAPOD_LOGGER_LINE_BUDGET_H_

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "hexapod_logger/line.h"

namespace hexapod::logger {

/**
 * @brief Keeps a node that repeats itself a thousand times a second from pushing the rest of the
 * history out of the files. What was left out is counted and said, never dropped in silence.
 */
class LineBudget {
 public:
  /** @throws std::invalid_argument if no line would ever pass */
  explicit LineBudget(int t_lines_a_second);

  /** @brief Whether one more line of this node may pass now. */
  bool Pass(const std::string& t_node, SteadyTime t_now);

  /** @brief One event for each node that had lines left out in a second that is over. */
  std::vector<Event> TakeLeftOut(SteadyTime t_now);

 private:
  struct Second {
    SteadyTime begun;
    int passed{};
    int left_out{};
  };

  int allowed_;
  std::map<std::string, Second, std::less<>> nodes_;
};

}  // namespace hexapod::logger

#endif  // HEXAPOD_LOGGER_LINE_BUDGET_H_

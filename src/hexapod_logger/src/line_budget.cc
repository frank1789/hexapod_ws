/**
 * @file line_budget.cc
 * @brief How many lines a second one node may put into the log.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_logger/line_budget.h"

#include <chrono>
#include <format>
#include <stdexcept>
#include <utility>

namespace hexapod::logger {

namespace {
constexpr std::chrono::seconds kSecond{1};
}  // namespace

LineBudget::LineBudget(const int t_lines_a_second) : allowed_{t_lines_a_second} {
  if (t_lines_a_second <= 0) {
    throw std::invalid_argument("a node must be allowed one line a second at least");
  }
}

bool LineBudget::Pass(const std::string& t_node, const SteadyTime t_now) {
  Second& second = nodes_.try_emplace(t_node, Second{.begun = t_now}).first->second;
  if (t_now - second.begun >= kSecond) {
    // What was left out stays until it was told.
    second.begun = t_now;
    second.passed = 0;
  }
  if (second.passed < allowed_) {
    ++second.passed;
    return true;
  }
  ++second.left_out;
  return false;
}

std::vector<Event> LineBudget::TakeLeftOut(const SteadyTime t_now) {
  std::vector<Event> events;
  for (auto& [node, second] : nodes_) {
    if (second.left_out == 0 || t_now - second.begun < kSecond) {
      continue;
    }
    const int left_out = std::exchange(second.left_out, 0);
    events.push_back(
        {.level = Level::kWarn,
         .what = "lines_left_out",
         .source = "logger",
         .text = std::format("{} lines of {} were left out: it says more than {} a second", left_out, node, allowed_),
         .data = {{"node", node}, {"lines", left_out}}});
  }
  return events;
}

}  // namespace hexapod::logger

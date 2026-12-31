/**
 * @file trouble.h
 * @brief When a failure that may come back at every try is worth a line.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_LOGGER_TROUBLE_H_
#define HEXAPOD_LOGGER_TROUBLE_H_

#include <optional>

#include "hexapod_logger/line.h"

namespace hexapod::logger {

/** @brief Something that is tried again and again: told when it begins to fail, not while it goes on. */
class Trouble {
 public:
  /** @param t_least_between between two times it is told, for what works and fails in turn */
  explicit Trouble(SteadyTime::duration t_least_between) : least_between_{t_least_between} {}

  /** @brief It failed. True when that has to be told: one that came back too soon is told later, if it lasts. */
  [[nodiscard]] bool Fails(SteadyTime t_now);

  /** @brief It worked, so that the next failure is a new one. */
  void Works() noexcept { is_told_ = false; }

 private:
  SteadyTime::duration least_between_;
  std::optional<SteadyTime> last_told_;
  bool is_told_{};
};

}  // namespace hexapod::logger

#endif  // HEXAPOD_LOGGER_TROUBLE_H_

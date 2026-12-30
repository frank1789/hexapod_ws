/**
 * @file sampler.h
 * @brief When a topic is due to be written, and whether it says anything new.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_LOGGER_SAMPLER_H_
#define HEXAPOD_LOGGER_SAMPLER_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

#include "hexapod_logger/line.h"

namespace hexapod::logger {

/**
 * @brief A robot that stands still says the same fifty times a second. It is written when it
 * changes, at most at a rate, and again after a while, so that a reader who starts anywhere does
 * not have to look back further than that.
 *
 * The newest message is looked at when the time comes, not the one that happens to come then, so
 * the last one before a silence is written as well.
 */
class Sampler {
 public:
  using Duration = std::chrono::steady_clock::duration;

  /** @brief A message to be written. */
  struct Heard {
    WallTime at;
    std::optional<WallTime> stamp;
    std::uint64_t messages{}; /**< since the last one that was looked at, itself included */
  };

  /** @throws std::invalid_argument unless both are above zero */
  Sampler(Duration t_period, Duration t_repeat_after);

  void Note(const Moment& t_now, std::optional<WallTime> t_stamp = std::nullopt);

  /** @brief The newest message, when there is a new one and its time has come. */
  std::optional<Heard> Due(SteadyTime t_now);

  /** @brief Whether to write what Due() gave: when it is new, when it must be, or when the last is old. */
  bool Keep(const std::string& t_content, bool t_must, SteadyTime t_now);

 private:
  Duration period_;
  Duration repeat_after_;
  Heard newest_;
  std::optional<SteadyTime> looked_;
  std::optional<SteadyTime> written_;
  std::string content_;
};

}  // namespace hexapod::logger

#endif  // HEXAPOD_LOGGER_SAMPLER_H_

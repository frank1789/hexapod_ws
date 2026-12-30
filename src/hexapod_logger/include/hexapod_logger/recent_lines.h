/**
 * @file recent_lines.h
 * @brief The last lines of the log, numbered, for whoever opens the panel now.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_LOGGER_RECENT_LINES_H_
#define HEXAPOD_LOGGER_RECENT_LINES_H_

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>

#include "hexapod_logger/line.h"

namespace hexapod::logger {

struct RecentLine {
  Level level{Level::kInfo};
  std::string source;
  std::string text;
  WallTime at;
};

/** @brief Keeps the newest lines. Each has a number, one more than the one before it. */
class RecentLines {
 public:
  /** @brief How long a text may be here; the file has all of it. */
  static constexpr std::size_t kLongestText{400};

  /** @throws std::invalid_argument if none may be kept */
  explicit RecentLines(std::size_t t_kept);

  void Add(RecentLine t_line);

  [[nodiscard]] const std::deque<RecentLine>& lines() const noexcept { return lines_; }

  /** @brief The number of the first of lines(). */
  [[nodiscard]] std::uint64_t first() const noexcept { return next_ - lines_.size(); }

  /** @brief The number the next line gets: it changes when there is something new. */
  [[nodiscard]] std::uint64_t next() const noexcept { return next_; }

 private:
  std::size_t kept_;
  std::uint64_t next_{};
  std::deque<RecentLine> lines_;
};

}  // namespace hexapod::logger

#endif  // HEXAPOD_LOGGER_RECENT_LINES_H_

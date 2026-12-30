/**
 * @file recent_lines.cc
 * @brief The last lines of the log, numbered, for whoever opens the panel now.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_logger/recent_lines.h"

#include <stdexcept>
#include <utility>

namespace hexapod::logger {

namespace {

/** @brief The first bytes of a text, without half a character of UTF-8 at the end. */
std::string Cut(const std::string& t_text, std::size_t t_bytes) {
  constexpr unsigned kKindOfByte{0xC0U};
  constexpr unsigned kInside{0x80U};
  while (t_bytes > 0 && (static_cast<unsigned char>(t_text[t_bytes]) & kKindOfByte) == kInside) {
    --t_bytes;
  }
  return t_text.substr(0, t_bytes) + "...";
}

}  // namespace

RecentLines::RecentLines(const std::size_t t_kept) : kept_{t_kept} {
  if (t_kept == 0) {
    throw std::invalid_argument("at least one line has to be kept");
  }
}

void RecentLines::Add(RecentLine t_line) {
  if (t_line.text.size() > kLongestText) {
    t_line.text = Cut(t_line.text, kLongestText);
  }
  lines_.push_back(std::move(t_line));
  ++next_;
  if (lines_.size() > kept_) {
    lines_.pop_front();
  }
}

}  // namespace hexapod::logger

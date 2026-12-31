/**
 * @file line.cc
 * @brief What a line of the log is, and how it is written: one JSON object on one line.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_logger/line.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace hexapod::logger {

namespace {

/** @brief Raised when a field changes its meaning, so that a script can tell. */
constexpr int kFormat{1};

constexpr int kNoIndent{-1};

/** @brief How long one text may be: a node that says a whole message must not fill a file with it. */
constexpr std::size_t kLongestText{4000};

std::string Shortened(const std::string& t_text) {
  return t_text.size() <= kLongestText ? t_text : t_text.substr(0, kLongestText) + "...";
}

std::string FileName(const std::string& t_path) { return t_path.substr(t_path.find_last_of('/') + 1); }

}  // namespace

std::string Dump(const Json& t_line) {
  return t_line.dump(kNoIndent, ' ', false, nlohmann::detail::error_handler_t::replace);
}

Moment Now() { return {.steady = std::chrono::steady_clock::now(), .wall = std::chrono::system_clock::now()}; }

Moment ArrivedAt(const WallTime t_stamp, const SteadyTime t_last_fetch, const Moment& t_now) noexcept {
  const auto longest = std::max(t_now.steady - t_last_fetch, SteadyTime::duration::zero());
  const auto ago = std::clamp(std::chrono::duration_cast<SteadyTime::duration>(t_now.wall - t_stamp),
                              SteadyTime::duration::zero(), longest);
  return {.steady = t_now.steady - ago, .wall = t_now.wall - std::chrono::duration_cast<WallTime::duration>(ago)};
}

Level LevelOf(const std::uint8_t t_number) noexcept {
  for (const Level level : {Level::kFatal, Level::kError, Level::kWarn, Level::kInfo}) {
    if (t_number >= static_cast<std::uint8_t>(level)) {
      return level;
    }
  }
  return Level::kDebug;
}

std::string_view NameOf(const Level t_level) noexcept {
  switch (t_level) {
    case Level::kDebug:
      return "debug";
    case Level::kInfo:
      return "info";
    case Level::kWarn:
      return "warn";
    case Level::kError:
      return "error";
    case Level::kFatal:
      return "fatal";
  }
  return "info";
}

std::string FormatUtc(const WallTime t_time) {
  return std::format("{:%Y-%m-%dT%H:%M:%S}Z", std::chrono::floor<std::chrono::milliseconds>(t_time));
}

double Rounded(const double t_value, const int t_decimals) {
  const double steps = std::pow(10.0, t_decimals);
  // Adding 0 turns a rounded -0 into 0.
  return (std::round(t_value * steps) / steps) + 0.0;
}

std::string EncodeEvent(const Event& t_event, const WallTime t_now) {
  Json line{{"t", FormatUtc(t_event.at.value_or(t_now))},
            {"kind", "event"},
            {"level", NameOf(t_event.level)},
            {"event", t_event.what},
            {"source", t_event.source},
            {"text", t_event.text}};
  if (!t_event.data.empty()) {
    line["data"] = t_event.data;
  }
  return Dump(line);
}

std::string EncodeSaid(const Said& t_said, const WallTime t_now) {
  Json line{{"t", FormatUtc(t_now)},          {"kind", "log"},
            {"level", NameOf(t_said.level)},  {"source", t_said.node},
            {"text", Shortened(t_said.text)}, {"stamp", FormatUtc(t_said.stamp)}};
  if (t_said.level >= Level::kWarn && !t_said.file.empty()) {
    line["at"] = std::format("{}:{}", FileName(t_said.file), t_said.line);
  }
  return Dump(line);
}

std::string EncodeRates(const std::vector<TopicRate>& t_rates, const double t_period_s, const Json& t_state,
                        const WallTime t_now) {
  Json topics = Json::object();
  for (const TopicRate& rate : t_rates) {
    topics[rate.topic] = {{"hz", Rounded(rate.hz, 1)},
                          {"gap_s", Rounded(rate.longest_gap_s, 2)},
                          {"age_s", rate.age_s ? Json(Rounded(*rate.age_s, 2)) : Json(nullptr)},
                          {"kb_s", Rounded(rate.kilobytes_s, 1)}};
    if (rate.missed > 0) {
      topics[rate.topic]["missed"] = rate.missed;
    }
  }
  return Dump({{"t", FormatUtc(t_now)},
               {"kind", "rates"},
               {"period_s", Rounded(t_period_s, 2)},
               {"state", t_state},
               {"topics", topics}});
}

std::string EncodeData(const std::string_view t_topic, const Json& t_data, const std::optional<WallTime> t_stamp,
                       const WallTime t_heard) {
  Json line{{"t", FormatUtc(t_heard)}, {"kind", "data"}, {"topic", t_topic}};
  if (t_stamp) {
    line["stamp"] = FormatUtc(*t_stamp);
  }
  line["data"] = t_data;
  return Dump(line);
}

std::string EncodeFileHeader(const std::string_view t_run, const std::uint64_t t_lost, const WallTime t_now) {
  return Dump({{"t", FormatUtc(t_now)}, {"kind", "file"}, {"format", kFormat}, {"run", t_run}, {"lost", t_lost}});
}

}  // namespace hexapod::logger

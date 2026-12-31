/**
 * @file line.h
 * @brief What a line of the log is, and how it is written: one JSON object on one line.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_LOGGER_LINE_H_
#define HEXAPOD_LOGGER_LINE_H_

#include <chrono>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hexapod::logger {

using Json = nlohmann::ordered_json;
using SteadyTime = std::chrono::steady_clock::time_point;
using WallTime = std::chrono::system_clock::time_point;

/** @brief One moment by two clocks: how long something took is told by the one that never jumps. */
struct Moment {
  SteadyTime steady;
  WallTime wall;
};

[[nodiscard]] Moment Now();

/**
 * @brief When a message came that was fetched only now.
 *
 * The stamp of the arrival is by the clock that may jump, so it is held between the last fetch and
 * this one, where it must have been.
 */
[[nodiscard]] Moment ArrivedAt(WallTime t_stamp, SteadyTime t_last_fetch, const Moment& t_now) noexcept;

/** @brief The numbers of rcl_interfaces/msg/Log. */
enum class Level : std::uint8_t { kDebug = 10, kInfo = 20, kWarn = 30, kError = 40, kFatal = 50 };

/** @brief The level a number stands for; one between two levels counts as the lower. */
[[nodiscard]] Level LevelOf(std::uint8_t t_number) noexcept;
[[nodiscard]] std::string_view NameOf(Level t_level) noexcept;

/** @brief Something that happened, in words for a person and in fields for a script. */
struct Event {
  Level level{Level::kInfo};
  std::string what;   /**< a fixed word to search for, such as `stopped` */
  std::string source; /**< the part of the robot: motion, walk, joypad, servos, camera, topics, nodes, logger */
  std::string text;
  Json data = Json::object();
  /** @brief When it happened, if that is not when it was found out. */
  std::optional<WallTime> at{};
};

/** @brief One line of `/rosout`. */
struct Said {
  Level level{Level::kInfo};
  std::string node;
  std::string text;
  std::string file; /**< of the source, with or without its directory */
  std::uint32_t line{};
  WallTime stamp;
};

/** @brief How one topic arrived since the rates were last taken. */
struct TopicRate {
  std::string topic;
  double hz{};
  double longest_gap_s{};
  std::optional<double> age_s{}; /**< nothing when it was never heard */
  double kilobytes_s{};
  std::uint64_t missed{}; /**< messages that were sent and did not come */
};

/** @brief `2026-12-30T14:02:03.123Z`: always UTC, always milliseconds, so that sorting text sorts time. */
[[nodiscard]] std::string FormatUtc(WallTime t_time);

/** @brief To so many decimals. A number that is none becomes null in JSON. */
[[nodiscard]] double Rounded(double t_value, int t_decimals);

// Each is one line without its end. Bytes that are no UTF-8 are replaced: a node may say anything.
/** @brief One line of JSON. Bytes that are no UTF-8 are replaced: a name on the graph may hold any. */
[[nodiscard]] std::string Dump(const Json& t_line);

[[nodiscard]] std::string EncodeEvent(const Event& t_event, WallTime t_now);
[[nodiscard]] std::string EncodeSaid(const Said& t_said, WallTime t_now);
[[nodiscard]] std::string EncodeRates(const std::vector<TopicRate>& t_rates, double t_period_s, const Json& t_state,
                                      WallTime t_now);
/** @param t_stamp of the message, when it carries one */
[[nodiscard]] std::string EncodeData(std::string_view t_topic, const Json& t_data, std::optional<WallTime> t_stamp,
                                     WallTime t_heard);
/** @brief The first line of every file. `t_lost` counts the lines no file took since the one before it. */
[[nodiscard]] std::string EncodeFileHeader(std::string_view t_run, std::uint64_t t_lost, WallTime t_now);

}  // namespace hexapod::logger

#endif  // HEXAPOD_LOGGER_LINE_H_

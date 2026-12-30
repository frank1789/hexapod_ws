/**
 * @file topic_watch.h
 * @brief Counts the messages of each topic, and notices the one that falls silent or comes back.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_LOGGER_TOPIC_WATCH_H_
#define HEXAPOD_LOGGER_TOPIC_WATCH_H_

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "hexapod_logger/line.h"

namespace hexapod::logger {

/**
 * @brief How every topic arrives.
 *
 * Only a topic that kept a beat can fall silent: one that was heard `kSteady` times in a row with
 * no pause as long as the limit. One that speaks when there is something to say never does, and
 * `t_irregular` names those that look steady for a while, such as a button that is held.
 */
class TopicWatch {
 public:
  using Duration = std::chrono::steady_clock::duration;

  static constexpr int kSteady{5};

  /** @brief One topic. It stays where it is as long as the watch, so a subscription may keep it. */
  struct Topic {
    std::string name;
    SteadyTime counted_since{};
    std::optional<SteadyTime> last;
    int in_step{}; /**< pauses in a row below the limit */
    bool silent{};
    std::uint64_t messages{}; /**< since the rates were taken, as the two below */
    std::uint64_t bytes{};
    Duration longest_gap{};
  };

  /** @throws std::invalid_argument unless the limit is above zero */
  TopicWatch(Duration t_silence, std::set<std::string, std::less<>> t_irregular);

  /** @brief The topic of that name, from now on in the rates. */
  Topic& Add(const std::string& t_name, SteadyTime t_now);

  /** @brief Forget a topic. Nothing may keep what Add() gave for it. */
  void Remove(const std::string& t_name) { topics_.erase(t_name); }

  /** @brief A message came. Gives an event when the topic had fallen silent. */
  std::optional<Event> Mark(Topic& t_topic, std::size_t t_bytes, SteadyTime t_now) const;

  /** @brief The topics that fell silent since the last call. `data.topic` names each. */
  std::vector<Event> Check(SteadyTime t_now);

  /** @brief How each arrived since the last call, or since it was added. */
  std::vector<TopicRate> TakeRates(SteadyTime t_now);

 private:
  Duration silence_;
  std::set<std::string, std::less<>> irregular_;
  std::map<std::string, Topic, std::less<>> topics_;
};

}  // namespace hexapod::logger

#endif  // HEXAPOD_LOGGER_TOPIC_WATCH_H_

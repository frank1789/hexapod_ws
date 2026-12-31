/**
 * @file topic_watch.h
 * @brief Counts the messages of each topic, and notices the one that falls silent or comes back.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_LOGGER_TOPIC_WATCH_H_
#define HEXAPOD_LOGGER_TOPIC_WATCH_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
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
  /** @brief So many times the limit of a silence, a topic that is offered may take to be heard at first. */
  static constexpr int kFirstMessage{3};

  using PublisherId = std::array<std::uint8_t, 16>;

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
    std::uint64_t missed{}; /**< since the rates were taken */
    /** @brief Who publishes it, and the number of the last message heard of each. */
    std::vector<std::pair<PublisherId, std::uint64_t>> publishers;
    std::optional<SteadyTime> offered_since; /**< while somebody offers it and nothing was ever heard */
    bool told_unheard{};
  };

  /** @throws std::invalid_argument unless the limit is above zero */
  TopicWatch(Duration t_silence, std::set<std::string, std::less<>> t_irregular);

  /** @brief The topic of that name, from now on in the rates. */
  Topic& Add(const std::string& t_name, SteadyTime t_now);

  /** @brief Forget a topic. Nothing may keep what Add() gave for it. */
  void Remove(const std::string& t_name) { topics_.erase(t_name); }

  /** @brief A message came. Gives an event when the topic had fallen silent. */
  std::optional<Event> Mark(Topic& t_topic, std::size_t t_bytes, SteadyTime t_now) const;

  /**
   * @brief Every publisher numbers its messages: a number that was left out is a message that did not come.
   *
   * It was lost on the way, or pushed out of a queue that was full, here or at the publisher.
   */
  static void Number(Topic& t_topic, const PublisherId& t_publisher, std::uint64_t t_number);

  /**
   * @brief For a topic that must be heard when somebody offers it: the event when it never was, once.
   *
   * @param t_usual_reason why that is nothing out of the ordinary for this one: then it is no warning
   */
  std::optional<Event> Expect(Topic& t_topic, bool t_is_offered, SteadyTime t_now,
                              std::string_view t_usual_reason = {}) const;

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

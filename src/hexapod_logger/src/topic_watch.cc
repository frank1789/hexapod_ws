/**
 * @file topic_watch.cc
 * @brief Counts the messages of each topic, and notices the one that falls silent or comes back.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_logger/topic_watch.h"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

namespace hexapod::logger {

namespace {

constexpr double kBytesInKilobyte{1000.0};

/** @brief The tools of the command line come and go, each a new one, and `/rosout` hears them all. */
constexpr std::size_t kMostPublishers{100};

double Seconds(const TopicWatch::Duration t_time) { return std::chrono::duration<double>{t_time}.count(); }

Event About(const TopicWatch::Topic& t_topic, const Level t_level, std::string t_what, std::string t_text,
            const double t_seconds) {
  return {.level = t_level,
          .what = std::move(t_what),
          .source = "topics",
          .text = std::move(t_text),
          .data = {{"topic", t_topic.name}, {"seconds", Rounded(t_seconds, 2)}}};
}

}  // namespace

TopicWatch::TopicWatch(const Duration t_silence, std::set<std::string, std::less<>> t_irregular)
    : silence_{t_silence}, irregular_{std::move(t_irregular)} {
  if (t_silence <= Duration::zero()) {
    throw std::invalid_argument("the silence of a topic must be above zero");
  }
}

TopicWatch::Topic& TopicWatch::Add(const std::string& t_name, const SteadyTime t_now) {
  const auto [place, is_new] = topics_.try_emplace(t_name);
  if (is_new) {
    place->second.name = t_name;
    place->second.counted_since = t_now;
  }
  return place->second;
}

std::optional<Event> TopicWatch::Mark(Topic& t_topic, const std::size_t t_bytes, const SteadyTime t_now) const {
  const auto gap = t_topic.last ? t_now - *t_topic.last : Duration::zero();
  t_topic.in_step = t_topic.last && gap < silence_ ? std::min(t_topic.in_step + 1, kSteady) : 0;
  t_topic.last = t_now;
  t_topic.longest_gap = std::max(t_topic.longest_gap, gap);
  t_topic.bytes += t_bytes;
  ++t_topic.messages;
  if (!std::exchange(t_topic.silent, false)) {
    return std::nullopt;
  }
  return About(t_topic, Level::kInfo, "topic_back",
               std::format("{} is back after {:.1f} s", t_topic.name, Seconds(gap)), Seconds(gap));
}

void TopicWatch::Number(Topic& t_topic, const PublisherId& t_publisher, const std::uint64_t t_number) {
  auto& known = t_topic.publishers;
  const auto place = std::ranges::find(known, t_publisher, &std::pair<PublisherId, std::uint64_t>::first);
  if (place == known.end()) {
    if (known.size() == kMostPublishers) {
      known.erase(known.begin());
    }
    known.emplace_back(t_publisher, t_number);
    return;
  }
  if (t_number > place->second) {
    t_topic.missed += t_number - place->second - 1;
    place->second = t_number;
  }
}

std::optional<Event> TopicWatch::Expect(Topic& t_topic, const bool t_is_offered, const SteadyTime t_now,
                                        const std::string_view t_usual_reason) const {
  if (!t_is_offered || t_topic.last) {
    t_topic.offered_since.reset();
    t_topic.told_unheard = false;
    return std::nullopt;
  }
  if (!t_topic.offered_since) {
    t_topic.offered_since = t_now;
  }
  const auto waited = t_now - *t_topic.offered_since;
  if (t_topic.told_unheard || waited < kFirstMessage * silence_) {
    return std::nullopt;
  }
  t_topic.told_unheard = true;
  return About(t_topic, t_usual_reason.empty() ? Level::kWarn : Level::kInfo, "topic_never_heard",
               std::format("{}: somebody offers it for {:.0f} s and nothing was ever heard{}{}", t_topic.name,
                           Seconds(waited), t_usual_reason.empty() ? "" : ": ", t_usual_reason),
               Seconds(waited));
}

std::vector<Event> TopicWatch::Check(const SteadyTime t_now) {
  std::vector<Event> events;
  for (auto& [name, topic] : topics_) {
    if (topic.silent || topic.in_step < kSteady || irregular_.contains(name) || t_now - *topic.last < silence_) {
      continue;
    }
    topic.silent = true;
    const double age_s = Seconds(t_now - *topic.last);
    events.push_back(About(topic, Level::kWarn, "topic_silent",
                           std::format("{} fell silent, last heard {:.1f} s ago", name, age_s), age_s));
  }
  return events;
}

std::vector<TopicRate> TopicWatch::TakeRates(const SteadyTime t_now) {
  std::vector<TopicRate> rates;
  rates.reserve(topics_.size());
  for (auto& [name, topic] : topics_) {
    const double period_s = Seconds(t_now - topic.counted_since);
    const auto age = topic.last ? std::optional{t_now - *topic.last} : std::nullopt;
    if (period_s > 0.0) {
      rates.push_back({.topic = name,
                       .hz = static_cast<double>(topic.messages) / period_s,
                       // A pause that has not ended yet counts too.
                       .longest_gap_s = Seconds(std::max(topic.longest_gap, age.value_or(Duration::zero()))),
                       .age_s = age ? std::optional{Seconds(*age)} : std::nullopt,
                       .kilobytes_s = static_cast<double>(topic.bytes) / kBytesInKilobyte / period_s,
                       .missed = topic.missed});
    }
    topic.counted_since = t_now;
    topic.messages = 0;
    topic.bytes = 0;
    topic.missed = 0;
    topic.longest_gap = Duration::zero();
  }
  return rates;
}

}  // namespace hexapod::logger

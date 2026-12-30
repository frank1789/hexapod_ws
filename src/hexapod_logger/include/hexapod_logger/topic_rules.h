/**
 * @file topic_rules.h
 * @brief Which topics of the graph the logger must not listen to.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_LOGGER_TOPIC_RULES_H_
#define HEXAPOD_LOGGER_TOPIC_RULES_H_

#include <optional>
#include <string_view>

namespace hexapod::logger {

/** @brief The one topic the logger publishes. */
inline constexpr std::string_view kFeedTopic{"/dashboard/log"};

/**
 * @brief Why a topic is not listened to, not even to count it; nothing when it may be.
 *
 * To listen is not harmless everywhere on this robot. A reader of `write_interval`, under any
 * namespace, is a servo node to the bridge, until the bridge restarts. Pictures are megabytes a
 * second, and the nodes that make the light ones start working as soon as somebody reads them.
 */
[[nodiscard]] std::optional<std::string_view> WhyNotCounted(std::string_view t_topic, std::string_view t_type) noexcept;

}  // namespace hexapod::logger

#endif  // HEXAPOD_LOGGER_TOPIC_RULES_H_

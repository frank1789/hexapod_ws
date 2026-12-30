/**
 * @file servo_presence.h
 * @brief Whether this robot has a servo node, for whoever must not move real legs.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_BRIDGE_SERVO_PRESENCE_H_
#define HEXAPOD_BRIDGE_SERVO_PRESENCE_H_

#include <chrono>
#include <cstdint>
#include <string_view>

namespace hexapod::bridge {

/** @brief What is known of the servo node. Only `kAbsent` is a promise. */
enum class Servos : std::uint8_t {
  kUnknown, /**< None was seen, but one may still come. */
  kAbsent,  /**< The robot was started without one, and none was ever seen. */
  kPresent  /**< One was seen since the bridge started, whatever became of it. */
};

/** @brief The word for it on the wire: `unknown`, `absent` or `present`. */
[[nodiscard]] std::string_view NameOf(Servos t_servos) noexcept;

/**
 * @brief Tells "there is no servo node" from "it is not ready", "not yet" and "gone".
 *
 * Silence proves nothing: a servo node without its boards ends and is started again until they
 * answer. So `kAbsent` takes three things: whoever started the robot said that it starts none,
 * the graph was watched for `kWatch`, and no servo node was ever seen on it. One that was seen
 * counts as present until the bridge ends. Every doubt is `kUnknown`.
 *
 * Free of ROS, like @ref MotionGate, which this neither asks nor changes.
 */
class ServoPresence {
 public:
  using Clock = std::chrono::steady_clock;
  using TimePoint = Clock::time_point;

  /** @brief How long the nodes of a graph may take to find each other. */
  static constexpr std::chrono::seconds kWatch{5};

  /**
   * @param t_started_without whether the robot was started without a servo node on purpose
   * @param t_now when the bridge began to look
   */
  ServoPresence(bool t_started_without, TimePoint t_now) noexcept;

  /** @brief A servo node was heard, or is on the graph. There is no way back. */
  void NoteSeen() noexcept;

  [[nodiscard]] Servos Now(TimePoint t_now) const noexcept;

 private:
  TimePoint since_;
  bool started_without_;
  bool seen_{false};
};

}  // namespace hexapod::bridge

#endif  // HEXAPOD_BRIDGE_SERVO_PRESENCE_H_

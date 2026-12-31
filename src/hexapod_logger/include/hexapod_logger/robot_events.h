/**
 * @file robot_events.h
 * @brief What happened to the robot, worked out from the messages that say how it is.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_LOGGER_ROBOT_EVENTS_H_
#define HEXAPOD_LOGGER_ROBOT_EVENTS_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "hexapod_logger/line.h"

namespace hexapod::logger {

/** @brief The buttons of `joypad/state`, by the names of its fields. */
inline constexpr std::array<std::string_view, 15> kButtons{"cross", "circle", "triangle", "square", "l1",
                                                           "r1",    "select", "start",    "l3",     "playstation",
                                                           "r3",    "up",     "down",     "left",   "right"};

using Buttons = std::array<bool, kButtons.size()>;

/** @brief What of `gait/state` makes an event. */
struct WalkReading {
  std::string gait;
  std::string selected;
  double speed{};
  double step_length{};
  double step_height{};
  bool walking{};
  double base_x{};
  double base_y{};
  bool body_at_rest{};
  bool tilt_from_joypad{};
  std::string frozen_by;
};

/**
 * @brief Turns states that are repeated into the changes between them.
 *
 * Every message of the robot is a state, sent again and again. This keeps the last one of each
 * and says what changed. What it has not heard, or not any more, it does not know: Forget() is
 * for a topic that fell silent, and State() then says null for it.
 */
class RobotEvents {
 public:
  using Events = std::vector<Event>;

  /** @brief How long the bridge has to say why it stopped, before the stop is told without a reason. */
  static constexpr std::chrono::milliseconds kReasonWait{1000};
  /** @brief How long the settings of the walk must stand still: a slider sends many. */
  static constexpr std::chrono::milliseconds kSettled{500};
  /** @brief How long before a recentred body its button counts as the cause. */
  static constexpr std::chrono::milliseconds kCauseWithin{300};
  /** @brief Metres. The base goes further between two messages only when the walk was started again. */
  static constexpr double kJump{0.1};

  /** @brief The topics whose silence is to be told here. */
  enum class Part { kMotion, kPoseSource, kWalk, kJoypad, kServoReady };

  Events OnMotion(bool t_armed, const Moment& t_now);
  Events OnPoseSource(const std::string& t_source);
  Events OnWalk(const WalkReading& t_walk, const Moment& t_now);
  Events OnButtons(const Buttons& t_buttons, const Moment& t_now);
  Events OnServoReady(bool t_ready);

  /** @brief A line the bridge wrote to `/rosout`: the only place that says why the robot stopped. */
  Events OnBridgeSaid(std::string_view t_text, const Moment& t_now);

  /** @brief Who publishes the camera_info of the camera: another one is a camera node that was started again. */
  Events OnCameraPublisher(const std::string& t_publisher);

  /** @brief Whether anything on the graph looks like a servo node, as the bridge looks for one. */
  Events SeeServoNode(bool t_seen);

  Events SeeNodes(const std::set<std::string>& t_nodes);

  /** @brief What was waiting for its time. To be called several times a second. */
  Events Tick(const Moment& t_now);

  /** @brief The log ends: a stop that still waits for its reason is told without one. */
  Events End();

  void Forget(Part t_part);

  [[nodiscard]] std::optional<bool> armed() const noexcept { return armed_; }

  /** @brief How the robot is, as far as it is known: null is unknown. */
  [[nodiscard]] Json State() const;

 private:
  struct Settings {
    double speed{};
    double step_length{};
    double step_height{};
    bool operator==(const Settings&) const = default;
  };

  /** @brief One walk, from the first step until every foot stands. */
  struct Way {
    SteadyTime since;
    double metres{};
  };

  void FollowWay(const WalkReading& t_walk, const Moment& t_now, Events& t_events);
  void FollowFreeze(const WalkReading& t_walk, const Moment& t_now, Events& t_events);
  void FollowBody(const WalkReading& t_walk, const Moment& t_now, Events& t_events);
  void FollowTilt(const WalkReading& t_walk, Events& t_events) const;

  struct Reason {
    std::string text;
    SteadyTime at;
  };

  std::optional<bool> armed_;
  std::optional<Moment> unexplained_stop_;
  std::optional<Reason> reason_;
  std::optional<std::string> source_;
  std::optional<bool> ready_;
  std::optional<bool> servo_node_;
  std::optional<std::string> camera_;
  std::optional<std::set<std::string>> nodes_;
  Buttons held_{};
  std::array<std::optional<SteadyTime>, kButtons.size()> held_at_{};

  std::optional<WalkReading> walk_;
  std::optional<Way> way_;
  std::optional<SteadyTime> frozen_since_;
  std::optional<Settings> told_;
  std::optional<Moment> settings_changed_;
};

}  // namespace hexapod::logger

#endif  // HEXAPOD_LOGGER_ROBOT_EVENTS_H_

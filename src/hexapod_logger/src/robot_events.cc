/**
 * @file robot_events.cc
 * @brief What happened to the robot, worked out from the messages that say how it is.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_logger/robot_events.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>
#include <utility>

namespace hexapod::logger {

namespace {

const std::string kMotion{"motion"};
const std::string kWalk{"walk"};
const std::string kServos{"servos"};

/**
 * The words of ReportStop(), HandleStop() and ReportArm() in bridge_node.cc. A test reads them
 * there, so that a new wording over there does not take the reasons away here.
 */
constexpr std::string_view kStoppedBecause{"stopped: "};
constexpr std::string_view kStoppedOnRequest{"stopped on request"};
constexpr std::string_view kNotArmed{"not armed: "};
constexpr std::string_view kArmAgain{". Arm again to move"};

/** @brief Decimals of a second. */
constexpr int kTenths{1};
constexpr int kMillimetres{3};

double Seconds(const std::chrono::steady_clock::duration t_time) {
  return std::chrono::duration<double>{t_time}.count();
}

std::string Joined(const std::vector<std::string>& t_names) {
  std::string joined;
  for (const std::string& name : t_names) {
    joined += (joined.empty() ? "" : ", ") + name;
  }
  return joined;
}

Event Stopped(const std::string& t_why, const Moment& t_at) {
  return {.level = Level::kWarn,
          .what = "stopped",
          .source = kMotion,
          .text = "the robot stopped: " + t_why,
          .data = {{"why", t_why}},
          .at = t_at.wall};
}

/** @brief Why the bridge says it stopped the robot; nothing when it says something else. */
std::optional<std::string> ReasonIn(const std::string_view t_text) {
  if (t_text.starts_with(kStoppedOnRequest)) {
    return "on request, by a client or by ~/stop";
  }
  if (!t_text.starts_with(kStoppedBecause)) {
    return std::nullopt;
  }
  const auto cause = t_text.substr(kStoppedBecause.size());
  return std::string{cause.substr(0, cause.find(kArmAgain))};
}

template <typename Value>
Json OrNull(const std::optional<Value>& t_value) {
  return t_value ? Json(*t_value) : Json(nullptr);
}

}  // namespace

RobotEvents::Events RobotEvents::OnMotion(const bool t_armed, const Moment& t_now) {
  if (armed_ == t_armed) {
    return {};
  }
  Events events;
  if (unexplained_stop_) {
    events.push_back(Stopped("the bridge gave no reason", *std::exchange(unexplained_stop_, std::nullopt)));
  }
  const bool is_first = !armed_;
  armed_ = t_armed;
  if (t_armed) {
    reason_.reset();
    events.push_back({.level = Level::kWarn,
                      .what = "armed",
                      .source = kMotion,
                      .text = is_first ? "the robot is armed, and was before it was heard" : "the robot was armed",
                      .data = {{"first_heard", is_first}, {"pose_source", OrNull(source_)}}});
  } else if (is_first) {
    events.push_back({.what = "first_heard_stopped", .source = kMotion, .text = "the robot is stopped"});
  } else if (const auto reason = std::exchange(reason_, std::nullopt);
             reason && t_now.steady - reason->at < kReasonWait) {
    events.push_back(Stopped(reason->text, t_now));
  } else {
    unexplained_stop_ = t_now;
  }
  return events;
}

RobotEvents::Events RobotEvents::OnBridgeSaid(const std::string_view t_text, const Moment& t_now) {
  if (const auto reason = ReasonIn(t_text)) {
    if (unexplained_stop_) {
      return {Stopped(*reason, *std::exchange(unexplained_stop_, std::nullopt))};
    }
    // It may arrive before the state it explains.
    reason_ = Reason{.text = *reason, .at = t_now.steady};
    return {};
  }
  if (t_text.starts_with(kNotArmed)) {
    const std::string why{t_text.substr(kNotArmed.size())};
    return {{.level = Level::kWarn,
             .what = "arm_refused",
             .source = kMotion,
             .text = "the robot was not armed: " + why,
             .data = {{"why", why}}}};
  }
  return {};
}

RobotEvents::Events RobotEvents::OnPoseSource(const std::string& t_source) {
  if (source_ == t_source) {
    return {};
  }
  const auto before = std::exchange(source_, t_source);
  // With the robot armed it is a jump in the pose it is asked for.
  return {{.level = armed_.value_or(false) ? Level::kWarn : Level::kInfo,
           .what = "pose_source",
           .source = kMotion,
           .text = std::format("the poses come from: {}, before: {}", t_source, before.value_or("not heard")),
           .data = {{"now", t_source}, {"before", OrNull(before)}, {"armed", OrNull(armed_)}}}};
}

void RobotEvents::FollowWay(const WalkReading& t_walk, const Moment& t_now, Events& t_events) {
  const bool walked = walk_ && walk_->walking;
  if (way_ && walk_) {
    const double metres = std::hypot(t_walk.base_x - walk_->base_x, t_walk.base_y - walk_->base_y);
    way_->metres += metres < kJump ? metres : 0.0;
  }
  if (t_walk.walking && !walked) {
    way_ = Way{.since = t_now.steady};
    t_events.push_back({.what = "walking_started",
                        .source = kWalk,
                        .text = "the walk begins, gait " + t_walk.gait,
                        .data = {{"gait", t_walk.gait}, {"armed", OrNull(armed_)}}});
  } else if (!t_walk.walking && walked && way_) {
    const double seconds = Rounded(Seconds(t_now.steady - way_->since), kTenths);
    const double metres = Rounded(way_->metres, kMillimetres);
    way_.reset();
    t_events.push_back({.what = "came_to_rest",
                        .source = kWalk,
                        .text = std::format("every foot stands, after {:.1f} s and {:.2f} m counted", seconds, metres),
                        .data = {{"seconds", seconds}, {"counted_m", metres}}});
  }
}

void RobotEvents::FollowFreeze(const WalkReading& t_walk, const Moment& t_now, Events& t_events) {
  const std::string before = walk_ ? walk_->frozen_by : "";
  if (t_walk.frozen_by == before) {
    return;
  }
  if (!t_walk.frozen_by.empty()) {
    if (before.empty()) {
      frozen_since_ = t_now.steady;
    }
    t_events.push_back({.level = Level::kWarn,
                        .what = "walk_frozen",
                        .source = kWalk,
                        .text = "the walk is frozen: " + t_walk.frozen_by + " would not reach its next place",
                        .data = {{"leg", t_walk.frozen_by}}});
    return;
  }
  const double seconds = frozen_since_ ? Rounded(Seconds(t_now.steady - *frozen_since_), kTenths) : 0.0;
  frozen_since_.reset();
  t_events.push_back({.what = "walk_goes_on",
                      .source = kWalk,
                      .text = std::format("the walk is no longer frozen by {}, after {:.1f} s", before, seconds),
                      .data = {{"leg", before}, {"seconds", seconds}}});
}

void RobotEvents::FollowBody(const WalkReading& t_walk, const Moment& t_now, Events& t_events) {
  if (!walk_ || walk_->body_at_rest || !t_walk.body_at_rest) {
    return;
  }
  Json buttons = Json::array();
  std::string held;
  for (std::size_t i = 0; i < kButtons.size(); ++i) {
    if (held_at_.at(i) && t_now.steady - *held_at_.at(i) < kCauseWithin) {
      buttons.push_back(kButtons.at(i));
      held += (held.empty() ? "" : ", ") + std::string{kButtons.at(i)};
    }
  }
  t_events.push_back({.what = "body_recentred",
                      .source = kWalk,
                      .text = "the body is back at its rest" + (held.empty() ? "" : ", with held: " + held),
                      .data = {{"held", buttons}}});
}

void RobotEvents::FollowTilt(const WalkReading& t_walk, Events& t_events) const {
  // Heard for the first time, it is told only when it is on.
  if (t_walk.tilt_from_joypad == (walk_ && walk_->tilt_from_joypad)) {
    return;
  }
  t_events.push_back({.what = t_walk.tilt_from_joypad ? "tilt_on" : "tilt_off",
                      .source = kWalk,
                      .text = t_walk.tilt_from_joypad ? "the body follows the tilt of the joypad"
                                                      : "the body no longer follows the tilt of the joypad"});
}

RobotEvents::Events RobotEvents::OnWalk(const WalkReading& t_walk, const Moment& t_now) {
  Events events;
  FollowWay(t_walk, t_now, events);
  FollowFreeze(t_walk, t_now, events);
  FollowBody(t_walk, t_now, events);
  FollowTilt(t_walk, events);
  if (walk_ && walk_->selected != t_walk.selected) {
    events.push_back({.what = "gait_selected",
                      .source = kWalk,
                      .text = std::format("the gait asked for is {}, walking is {}", t_walk.selected, t_walk.gait),
                      .data = {{"selected", t_walk.selected}, {"gait", t_walk.gait}}});
  }
  if (walk_ && walk_->gait != t_walk.gait) {
    events.push_back({.what = "gait_changed",
                      .source = kWalk,
                      .text = std::format("the gait is {}, before: {}", t_walk.gait, walk_->gait),
                      .data = {{"now", t_walk.gait}, {"before", walk_->gait}}});
  }
  const Settings now{.speed = t_walk.speed, .step_length = t_walk.step_length, .step_height = t_walk.step_height};
  if (!told_) {
    told_ = now;
  }
  if (walk_ &&
      now != Settings{.speed = walk_->speed, .step_length = walk_->step_length, .step_height = walk_->step_height}) {
    settings_changed_ = t_now;
  }
  walk_ = t_walk;
  return events;
}

RobotEvents::Events RobotEvents::OnButtons(const Buttons& t_buttons, const Moment& t_now) {
  Events events;
  for (std::size_t i = 0; i < kButtons.size(); ++i) {
    const bool is_down = t_buttons.at(i);
    if (is_down) {
      held_at_.at(i) = t_now.steady;
    }
    if (is_down != held_.at(i)) {
      events.push_back({.what = "button",
                        .source = "joypad",
                        .text = std::format("{} {}", kButtons.at(i), is_down ? "pressed" : "released"),
                        .data = {{"button", kButtons.at(i)}, {"down", is_down}}});
    }
  }
  held_ = t_buttons;
  return events;
}

RobotEvents::Events RobotEvents::OnServoReady(const bool t_ready) {
  if (ready_ == t_ready) {
    return {};
  }
  ready_ = t_ready;
  return {{.level = t_ready ? Level::kInfo : Level::kWarn,
           .what = t_ready ? "servos_ready" : "servos_not_ready",
           .source = kServos,
           .text = t_ready ? "the servo node is ready" : "the servo node says it is not ready"}};
}

RobotEvents::Events RobotEvents::OnCameraPublisher(const std::string& t_publisher) {
  const auto before = std::exchange(camera_, t_publisher);
  if (!before || *before == t_publisher) {
    return {};
  }
  return {{.level = Level::kWarn,
           .what = "camera_restarted",
           .source = "camera",
           .text = "the camera node was started again"}};
}

RobotEvents::Events RobotEvents::SeeServoNode(const bool t_seen) {
  if (servo_node_ == t_seen) {
    return {};
  }
  const bool is_first = !std::exchange(servo_node_, t_seen);
  return {{.level = t_seen || !is_first ? Level::kWarn : Level::kInfo,
           .what = t_seen ? "servo_node_seen" : "servo_node_absent",
           .source = kServos,
           .text = t_seen ? "there is a servo node on the graph" : "no servo node is seen on the graph"}};
}

RobotEvents::Events RobotEvents::SeeNodes(const std::set<std::string>& t_nodes) {
  const auto before = std::exchange(nodes_, t_nodes).value_or(std::set<std::string>{});
  std::vector<std::string> came;
  std::vector<std::string> left;
  std::ranges::set_difference(t_nodes, before, std::back_inserter(came));
  std::ranges::set_difference(before, t_nodes, std::back_inserter(left));
  Events events;
  if (!came.empty()) {
    events.push_back(
        {.what = "nodes_appeared", .source = "nodes", .text = "appeared: " + Joined(came), .data = {{"nodes", came}}});
  }
  if (!left.empty()) {
    events.push_back({.level = Level::kWarn,
                      .what = "nodes_gone",
                      .source = "nodes",
                      .text = "gone: " + Joined(left),
                      .data = {{"nodes", left}}});
  }
  return events;
}

RobotEvents::Events RobotEvents::End() {
  if (!unexplained_stop_) {
    return {};
  }
  return {Stopped("the log ended before the bridge gave a reason", *std::exchange(unexplained_stop_, std::nullopt))};
}

RobotEvents::Events RobotEvents::Tick(const Moment& t_now) {
  Events events;
  if (unexplained_stop_ && t_now.steady - unexplained_stop_->steady >= kReasonWait) {
    events.push_back(Stopped("the bridge gave no reason", *std::exchange(unexplained_stop_, std::nullopt)));
  }
  if (walk_ && settings_changed_ && t_now.steady - settings_changed_->steady >= kSettled) {
    const auto changed_at = *std::exchange(settings_changed_, std::nullopt);
    const Settings now{.speed = walk_->speed, .step_length = walk_->step_length, .step_height = walk_->step_height};
    if (const auto before = std::exchange(told_, now); before && *before != now) {
      events.push_back(
          {.what = "walk_settings",
           .source = kWalk,
           .text = std::format("speed {:.2f}, step {:.3f} m long and {:.3f} m high; before {:.2f}, {:.3f} and {:.3f}",
                               now.speed, now.step_length, now.step_height, before->speed, before->step_length,
                               before->step_height),
           .data = {{"speed", now.speed}, {"step_length", now.step_length}, {"step_height", now.step_height}},
           .at = changed_at.wall});
    }
  }
  return events;
}

void RobotEvents::Forget(const Part t_part) {
  switch (t_part) {
    case Part::kMotion:
      armed_.reset();
      break;
    case Part::kPoseSource:
      source_.reset();
      break;
    case Part::kWalk:
      walk_.reset();
      way_.reset();
      frozen_since_.reset();
      settings_changed_.reset();
      break;
    case Part::kJoypad:
      // Nobody released them: it is only not known any more.
      held_ = {};
      break;
    case Part::kServoReady:
      ready_.reset();
      break;
  }
}

Json RobotEvents::State() const {
  Json state{{"armed", OrNull(armed_)},
             {"pose_source", OrNull(source_)},
             {"servo_node", OrNull(servo_node_)},
             {"servo_ready", OrNull(ready_)},
             {"walk", nullptr}};
  if (walk_) {
    state["walk"] = {{"gait", walk_->gait},
                     {"walking", walk_->walking},
                     {"frozen_by", walk_->frozen_by},
                     {"speed", walk_->speed},
                     {"step_length", walk_->step_length},
                     {"step_height", walk_->step_height},
                     {"body_at_rest", walk_->body_at_rest},
                     {"tilt_from_joypad", walk_->tilt_from_joypad}};
  }
  return state;
}

}  // namespace hexapod::logger

/**
 * @file command.cc
 * @brief What a client may ask of the robot, and the answer it gets: see doc/gateway-protocol.md.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gateway/command.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <system_error>
#include <utility>

#include "hexapod_gait/gait_engine.h"
#include "hexapod_gait/gait_table.h"
#include "hexapod_gait/step_limits.h"

namespace hexapod::gateway {

namespace {

using Json = nlohmann::ordered_json;
using Content = std::variant<Refusal, Order, WatchRequest>;
using gait::GaitEngine;

// The largest whole number every client can hold: JavaScript and GDScript read a double.
constexpr std::int64_t kHighestId = (std::int64_t{1} << 53U) - 1;

constexpr std::string_view kStop = "stop";
constexpr std::string_view kWatch = "watch";
constexpr std::string_view kUnwatch = "unwatch";
constexpr std::string_view kType = "type";
constexpr std::string_view kId = "id";
constexpr std::string_view kGait = "gait";
constexpr std::string_view kSpeed = "speed";
constexpr std::string_view kStepLength = "step_length";
constexpr std::string_view kStepHeight = "step_height";
constexpr std::string_view kInterval = "interval_ms";
constexpr std::string_view kTicket = "ticket";
constexpr std::string_view kTopic = "topic";

// What the largest number of 64 bits takes.
constexpr std::size_t kLongestTicket = std::numeric_limits<std::uint64_t>::digits10 + 1;

/** @brief Whether the frame has no field beside `type`, `id` and these. */
bool HasOnly(const Json& t_frame, const std::initializer_list<std::string_view> t_fields) {
  return std::ranges::all_of(t_frame.get_ref<const Json::object_t&>(), [&t_fields](const auto& t_field) {
    const std::string_view name = t_field.first;
    return name == kType || name == kId || std::ranges::find(t_fields, name) != t_fields.end();
  });
}

// Whatever else is in the frame, and whatever is wrong with its id: nothing is worth not
// stopping for.
Content ReadStop(const Json& /*frame*/) { return Order(Stop{}); }

// As text, because a JSON number of that size is rounded by a client that reads doubles.
Content ReadArm(const Json& t_frame) {
  const auto field = t_frame.find(kTicket);
  if (!HasOnly(t_frame, {kTicket}) || field == t_frame.end() || !field->is_string()) {
    return Refusal::kMalformed;
  }
  const auto& digits = field->get_ref<const std::string&>();
  Arm arm;
  const char* const end = digits.data() + digits.size();
  const auto read = std::from_chars(digits.data(), end, arm.ticket);
  if (digits.size() > kLongestTicket || read.ec != std::errc{} || read.ptr != end) {
    return Refusal::kMalformed;
  }
  return Order(arm);
}

/** @brief A number of GaitChange: where it is on the wire, and what is refused whoever the robot is. */
struct WalkNumber {
  std::string_view name;
  double GaitChange::* value;
  bool (*is_possible)(double t_value);
};

constexpr std::array kWalkNumbers{
    WalkNumber{
        .name = kSpeed,
        .value = &GaitChange::speed,
        .is_possible =
            [](const double t_pace) { return t_pace >= GaitEngine::kMinPace && t_pace <= GaitEngine::kMaxPace; }},
    WalkNumber{.name = kStepLength,
               .value = &GaitChange::step_length,
               .is_possible = [](const double t_length) { return t_length > 0.0 && t_length <= gait::kLongestStep; }},
    WalkNumber{.name = kStepHeight, .value = &GaitChange::step_height, .is_possible = [](const double t_height) {
                 return t_height > 0.0 && t_height <= gait::kHighestStep;
               }}};

Content ReadGaitChange(const Json& t_frame) {
  const auto name = t_frame.find(kGait);
  const bool has_name = name != t_frame.end();
  const auto is_wrong = [&t_frame](const WalkNumber& t_number) {
    const auto field = t_frame.find(t_number.name);
    return field != t_frame.end() && !field->is_number();
  };
  const bool has_number = std::ranges::any_of(
      kWalkNumbers, [&t_frame](const WalkNumber& t_number) { return t_frame.contains(t_number.name); });
  if (!HasOnly(t_frame, {kGait, kSpeed, kStepLength, kStepHeight}) || (!has_name && !has_number) ||
      (has_name && !name->is_string()) || std::ranges::any_of(kWalkNumbers, is_wrong)) {
    return Refusal::kMalformed;
  }
  GaitChange change;
  if (has_name) {
    change.gait = name->get<std::string>();
    if (!gait::FindGait(change.gait)) {
      return Refusal::kOutOfRange;
    }
  }
  for (const WalkNumber& number : kWalkNumbers) {
    if (const auto field = t_frame.find(number.name); field != t_frame.end()) {
      change.*number.value = field->get<double>();
      if (!number.is_possible(change.*number.value)) {
        return Refusal::kOutOfRange;
      }
    }
  }
  return Order(std::move(change));
}

Content ReadServoSpeed(const Json& t_frame) {
  const auto interval = t_frame.find(kInterval);
  if (!HasOnly(t_frame, {kInterval}) || interval == t_frame.end() || !interval->is_number_integer()) {
    return Refusal::kMalformed;
  }
  // The servo node knows its bounds and keeps to them. This is only what the message can hold.
  if (!interval->is_number_unsigned() || interval->get<std::uint64_t>() > std::numeric_limits<std::uint32_t>::max()) {
    return Refusal::kOutOfRange;
  }
  return Order(ServoSpeed{.interval_ms = interval->get<std::uint32_t>()});
}

Content ReadWatchRequest(const Json& t_frame, const bool t_wanted) {
  const auto topic = t_frame.find(kTopic);
  if (!HasOnly(t_frame, {kTopic}) || topic == t_frame.end() || !topic->is_string()) {
    return Refusal::kMalformed;
  }
  return WatchRequest{.topic = topic->get<std::string>(), .wanted = t_wanted};
}

Content ReadWatch(const Json& t_frame) { return ReadWatchRequest(t_frame, true); }

Content ReadUnwatch(const Json& t_frame) { return ReadWatchRequest(t_frame, false); }

Content ReadReserved(const Json& /*frame*/) { return Refusal::kNotImplemented; }

struct CommandType {
  std::string_view name;
  Content (*read)(const Json& t_frame);
};

/** @brief The whole list. What is not in it does not exist. */
constexpr std::array kCommandTypes{CommandType{.name = kStop, .read = ReadStop},
                                   CommandType{.name = "arm", .read = ReadArm},
                                   CommandType{.name = "gait_settings", .read = ReadGaitChange},
                                   CommandType{.name = "servo_speed", .read = ReadServoSpeed},
                                   CommandType{.name = "goal", .read = ReadReserved},
                                   CommandType{.name = kWatch, .read = ReadWatch},
                                   CommandType{.name = kUnwatch, .read = ReadUnwatch}};

std::optional<std::int64_t> ReadId(const Json& t_frame) {
  const auto field = t_frame.find(kId);
  if (field == t_frame.end() || !field->is_number_unsigned() ||
      field->get<std::uint64_t>() > std::uint64_t{kHighestId}) {
    return std::nullopt;
  }
  return field->get<std::int64_t>();
}

}  // namespace

std::string_view NameOf(const Refusal t_refusal) {
  switch (t_refusal) {
    case Refusal::kMalformed:
      return "malformed";
    case Refusal::kUnknownCommand:
      return "unknown_command";
    case Refusal::kNotImplemented:
      return "not_implemented";
    case Refusal::kOutOfRange:
      return "out_of_range";
    case Refusal::kCommandsOff:
      return "commands_off";
    case Refusal::kAddressNotAllowed:
      return "address_not_allowed";
    case Refusal::kRateLimited:
      return "rate_limited";
    case Refusal::kRobotUnreachable:
      return "robot_unreachable";
    case Refusal::kNoAnswer:
      return "no_answer";
    case Refusal::kRobotRefused:
      return "robot_refused";
    case Refusal::kStopped:
      return "stopped";
  }
  return "malformed";
}

CommandFrame ParseCommand(const std::string_view t_bytes) {
  CommandFrame frame;
  const auto json = Json::parse(t_bytes, nullptr, false);
  if (!json.is_object()) {
    return frame;
  }
  frame.id = ReadId(json);
  const auto type = json.find(kType);
  if (type == json.end() || !type->is_string()) {
    return frame;
  }
  const auto* const known =
      std::ranges::find(kCommandTypes, std::string_view(type->get_ref<const std::string&>()), &CommandType::name);
  if (known != kCommandTypes.end()) {
    frame.command = known->name;
  }
  if (!frame.id && frame.command != kStop) {
    return frame;
  }
  frame.content = known == kCommandTypes.end() ? Content(Refusal::kUnknownCommand) : known->read(json);
  return frame;
}

bool IsAboutWatching(const CommandFrame& t_frame) { return t_frame.command == kWatch || t_frame.command == kUnwatch; }

std::string EncodeAnswer(const std::optional<std::int64_t> t_id, const std::string_view t_command,
                         const std::optional<Refusal> t_refusal, const std::string_view t_detail) {
  Json answer{{"type", "answer"}, {"id", nullptr}, {"command", nullptr}};
  if (t_id) {
    answer["id"] = *t_id;
  }
  if (!t_command.empty()) {
    answer["command"] = t_command;
  }
  answer["result"] = t_refusal ? "refused" : "accepted";
  if (t_refusal) {
    answer["reason"] = NameOf(*t_refusal);
  }
  if (!t_detail.empty()) {
    answer["detail"] = t_detail;
  }
  return answer.dump(-1, ' ', false, Json::error_handler_t::replace);
}

nlohmann::ordered_json CommandsOffered() {
  Json gaits = Json::array();
  for (const auto& gait : gait::kGaits) {
    gaits.push_back(gait.name);
  }
  return Json{{"allowed", true},
              {"types", Json::array({Json{{"name", kStop}}, Json{{"name", "arm"}},
                                     Json{{"name", "gait_settings"},
                                          {"fields", Json::array({kGait, kSpeed, kStepLength, kStepHeight})},
                                          {"gaits", std::move(gaits)},
                                          {"speed_min", GaitEngine::kMinPace},
                                          {"speed_max", GaitEngine::kMaxPace}},
                                     Json{{"name", "servo_speed"}}})}};
}

nlohmann::ordered_json CommandsRefused(const Refusal t_reason) {
  return Json{{"allowed", false}, {"reason", NameOf(t_reason)}};
}

}  // namespace hexapod::gateway

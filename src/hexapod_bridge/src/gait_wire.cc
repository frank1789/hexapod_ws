/**
 * @file gait_wire.cc
 * @brief The walk sent to the animation package, and the changes it asks for.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_bridge/gait_wire.h"

#include <algorithm>
#include <cmath>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace hexapod::bridge {

namespace {

/** @brief Longer than any gait has a name. */
constexpr std::size_t kLongestName{32};

template <typename Numbers>
void RequireFinite(const Numbers& t_numbers) {
  if (!std::ranges::all_of(t_numbers, [](const double t_value) { return std::isfinite(t_value); })) {
    throw std::invalid_argument("the walk holds a number that is not finite");
  }
}

/** @brief A field that may be missing, and then is 0: as it is. */
double ReadAboveZero(const nlohmann::json& t_document, const std::string& t_name) {
  const auto field = t_document.find(t_name);
  if (field == t_document.end()) {
    return 0.0;
  }
  if (!field->is_number() || !std::isfinite(field->get<double>()) || field->get<double>() <= 0.0) {
    throw std::invalid_argument(t_name + " is not a number above zero");
  }
  return field->get<double>();
}

}  // namespace

std::string GaitWire::Encode(const GaitSnapshot& t_snapshot) {
  RequireFinite(std::array{t_snapshot.speed, t_snapshot.step_length, t_snapshot.step_height, t_snapshot.step_length_min,
                           t_snapshot.step_length_max, t_snapshot.step_height_min, t_snapshot.step_height_max});
  RequireFinite(t_snapshot.base);

  nlohmann::json document;
  document["schema"] = kSchemaVersion;
  document["type"] = "gait";
  document["seq"] = t_snapshot.sequence;
  document["gait"] = t_snapshot.gait;
  document["selected"] = t_snapshot.selected;
  document["speed"] = t_snapshot.speed;
  document["step_length"] = t_snapshot.step_length;
  document["step_height"] = t_snapshot.step_height;
  document["step_length_min"] = t_snapshot.step_length_min;
  document["step_length_max"] = t_snapshot.step_length_max;
  document["step_height_min"] = t_snapshot.step_height_min;
  document["step_height_max"] = t_snapshot.step_height_max;
  document["walking"] = t_snapshot.walking;
  document["servos"] = NameOf(t_snapshot.servos);
  document["base"] = t_snapshot.base;
  for (std::size_t leg = 0; leg < kLegNames.size(); ++leg) {
    RequireFinite(t_snapshot.feet.at(leg));
    document["feet"][std::string{kLegNames.at(leg)}] = t_snapshot.feet.at(leg);
  }
  return document.dump();
}

GaitRequest GaitWire::DecodeSettings(const std::string_view t_payload) {
  const auto document = nlohmann::json::parse(t_payload, nullptr, false);
  if (document.is_discarded() || !document.is_object()) {
    throw std::invalid_argument("the gait settings are not a JSON object");
  }
  const auto schema = document.find("schema");
  if (schema == document.end() || !schema->is_number_unsigned() || *schema != kSchemaVersion) {
    throw std::invalid_argument("the gait settings have an unknown schema");
  }
  if (const auto type = document.find("type"); type == document.end() || *type != "gait_settings") {
    throw std::invalid_argument("type is not gait_settings");
  }

  GaitRequest request;
  const auto gait = document.find("gait");
  if (gait == document.end() && !document.contains("speed") && !document.contains("step_length") &&
      !document.contains("step_height")) {
    throw std::invalid_argument("the gait settings change nothing");
  }
  if (gait != document.end()) {
    if (!gait->is_string() || gait->get_ref<const std::string&>().empty() ||
        gait->get_ref<const std::string&>().size() > kLongestName) {
      throw std::invalid_argument("gait is not the name of a gait");
    }
    request.gait = gait->get<std::string>();
  }
  request.speed = ReadAboveZero(document, "speed");
  request.step_length = ReadAboveZero(document, "step_length");
  request.step_height = ReadAboveZero(document, "step_height");
  return request;
}

}  // namespace hexapod::bridge

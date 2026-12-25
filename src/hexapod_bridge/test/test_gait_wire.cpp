/**
 * @file test_gait_wire.cpp
 * @brief The two gait formats.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <limits>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>

#include "hexapod_bridge/gait_wire.h"

namespace {

using hexapod::bridge::GaitSnapshot;
using hexapod::bridge::GaitWire;

GaitSnapshot Walking() {
  GaitSnapshot snapshot{
      .sequence = 42, .gait = "tripod", .selected = "wave", .speed = 0.5, .walking = true, .base = {0.1, -0.2, 0.3}};
  for (std::size_t leg = 0; leg < GaitSnapshot::kLegCount; ++leg) {
    snapshot.feet.at(leg) = {0.25 * static_cast<double>(leg), 0.5, 0.125};
  }
  return snapshot;
}

TEST(GaitWire, WritesTheAgreedMessage) {
  const auto expected = nlohmann::json::parse(R"({
    "schema": 1, "type": "gait", "seq": 42, "gait": "tripod", "selected": "wave",
    "speed": 0.5, "walking": true, "base": [0.1, -0.2, 0.3],
    "feet": {"L_front": [0.0, 0.5, 0.125], "L_mid": [0.25, 0.5, 0.125], "L_back": [0.5, 0.5, 0.125],
             "R_front": [0.75, 0.5, 0.125], "R_mid": [1.0, 0.5, 0.125], "R_back": [1.25, 0.5, 0.125]}
  })");
  EXPECT_EQ(nlohmann::json::parse(GaitWire::Encode(Walking())), expected);
}

TEST(GaitWire, RefusesToSendANumberThatIsNotFinite) {
  constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();
  auto snapshot = Walking();
  snapshot.speed = kNaN;
  EXPECT_THROW((void)GaitWire::Encode(snapshot), std::invalid_argument);
  snapshot = Walking();
  snapshot.base.at(2) = kNaN;
  EXPECT_THROW((void)GaitWire::Encode(snapshot), std::invalid_argument);
  snapshot = Walking();
  snapshot.feet.at(5).at(1) = std::numeric_limits<double>::infinity();
  EXPECT_THROW((void)GaitWire::Encode(snapshot), std::invalid_argument);
}

TEST(GaitWire, ReadsEitherChangeOrBoth) {
  const auto both = GaitWire::DecodeSettings(R"({"schema": 1, "type": "gait_settings", "gait": "wave", "speed": 0.5})");
  EXPECT_EQ(both.gait, "wave");
  EXPECT_DOUBLE_EQ(both.speed, 0.5);
  const auto gait = GaitWire::DecodeSettings(R"({"schema": 1, "type": "gait_settings", "gait": "ripple"})");
  EXPECT_EQ(gait.gait, "ripple");
  EXPECT_EQ(gait.speed, 0.0);
  const auto speed = GaitWire::DecodeSettings(R"({"schema": 1, "type": "gait_settings", "speed": 2})");
  EXPECT_TRUE(speed.gait.empty());
  EXPECT_DOUBLE_EQ(speed.speed, 2.0);
}

TEST(GaitWire, RefusesAnythingElse) {
  const std::string long_name(200, 'a');
  for (const std::string& payload :
       {std::string{""}, std::string{"walk"}, std::string{"[1]"},
        std::string{R"({"type": "gait_settings", "speed": 1})"},
        std::string{R"({"schema": 2, "type": "gait_settings", "speed": 1})"},
        std::string{R"({"schema": "1", "type": "gait_settings", "speed": 1})"},
        std::string{R"({"schema": 1, "speed": 1})"}, std::string{R"({"schema": 1, "type": "joypad", "speed": 1})"},
        std::string{R"({"schema": 1, "type": "gait_settings"})"},
        std::string{R"({"schema": 1, "type": "gait_settings", "gait": ""})"},
        std::string{R"({"schema": 1, "type": "gait_settings", "gait": 3})"},
        std::string{R"({"schema": 1, "type": "gait_settings", "gait": ")"} + long_name + R"("})",
        std::string{R"({"schema": 1, "type": "gait_settings", "speed": 0})"},
        std::string{R"({"schema": 1, "type": "gait_settings", "speed": -1})"},
        std::string{R"({"schema": 1, "type": "gait_settings", "speed": "fast"})"},
        std::string{R"({"schema": 1, "type": "gait_settings", "speed": true})"}}) {
    EXPECT_THROW((void)GaitWire::DecodeSettings(payload), std::invalid_argument) << payload;
  }
}

}  // namespace

/**
 * @file test_joypad_wire.cpp
 * @brief Pins the joypad message to the contract in doc/maya-claude-brief.md.
 *
 * @copyright Copyright (c) 2021-2026 Francesco Argentieri
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <limits>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <utility>
#include <vector>

#include "hexapod_bridge/joypad_wire.h"

using hexapod::bridge::JoypadSnapshot;
using hexapod::bridge::JoypadWire;
using nlohmann::json;

TEST(JoypadWire, AnUntouchedJoypadMatchesTheContract) {
  JoypadSnapshot snapshot;
  snapshot.sequence = 42;

  // The example message of the brief, field by field.
  const auto expected = json::parse(R"({
    "schema": 1, "type": "joypad", "seq": 42,
    "sticks": {"L3": [0.0, 0.0], "R3": [0.0, 0.0]},
    "triggers": {"L2": 0.0, "R2": 0.0},
    "buttons": {"Cross": 0, "Circle": 0, "Triangle": 0, "Square": 0,
                "L1": 0, "R1": 0, "Select": 0, "Start": 0, "Playstation": 0,
                "L3": 0, "R3": 0,
                "Up": 0, "Down": 0, "Left": 0, "Right": 0}})");
  EXPECT_EQ(json::parse(JoypadWire::Encode(snapshot)), expected);
}

TEST(JoypadWire, KeepsEveryAxisApart) {
  JoypadSnapshot snapshot;
  snapshot.left_stick = {.x = 0.1, .y = 0.2};
  snapshot.right_stick = {.x = -0.3, .y = -0.4};
  snapshot.l2 = 0.5;
  snapshot.r2 = 0.6;

  const auto document = json::parse(JoypadWire::Encode(snapshot));
  EXPECT_EQ(document["sticks"], json::parse(R"({"L3": [0.1, 0.2], "R3": [-0.3, -0.4]})"));
  EXPECT_EQ(document["triggers"], json::parse(R"({"L2": 0.5, "R2": 0.6})"));
}

TEST(JoypadWire, EachButtonSetsOnlyItsOwnName) {
  const std::vector<std::pair<bool JoypadSnapshot::*, const char*>> buttons{
      {&JoypadSnapshot::cross, "Cross"},
      {&JoypadSnapshot::circle, "Circle"},
      {&JoypadSnapshot::triangle, "Triangle"},
      {&JoypadSnapshot::square, "Square"},
      {&JoypadSnapshot::l1, "L1"},
      {&JoypadSnapshot::r1, "R1"},
      {&JoypadSnapshot::select, "Select"},
      {&JoypadSnapshot::start, "Start"},
      {&JoypadSnapshot::playstation, "Playstation"},
      {&JoypadSnapshot::l3, "L3"},
      {&JoypadSnapshot::r3, "R3"},
      {&JoypadSnapshot::up, "Up"},
      {&JoypadSnapshot::down, "Down"},
      {&JoypadSnapshot::left, "Left"},
      {&JoypadSnapshot::right, "Right"}};

  for (const auto& [field, name] : buttons) {
    JoypadSnapshot snapshot;
    snapshot.*field = true;
    const auto document = json::parse(JoypadWire::Encode(snapshot));
    for (const auto& [key, value] : document["buttons"].items()) {
      EXPECT_EQ(value.get<int>(), key == name ? 1 : 0) << name << " against " << key;
    }
  }
}

TEST(JoypadWire, RefusesValuesJsonCannotCarry) {
  JoypadSnapshot snapshot;
  snapshot.right_stick.y = std::numeric_limits<double>::quiet_NaN();
  EXPECT_THROW(static_cast<void>(JoypadWire::Encode(snapshot)), std::invalid_argument);

  snapshot.right_stick.y = 0.0;
  snapshot.l2 = std::numeric_limits<double>::infinity();
  EXPECT_THROW(static_cast<void>(JoypadWire::Encode(snapshot)), std::invalid_argument);
}

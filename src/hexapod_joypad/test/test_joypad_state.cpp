/**
 * @file test_joypad_state.cpp
 * @brief Checks that a raw /joy button array becomes the right joypad state.
 *
 * @copyright Copyright (c) 2021-2026 Francesco Argentieri
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "joypad_state.h"

namespace {

using hexapod_msgs::msg::JoypadState;

/** @brief Buttons a PS3 controller reports through the joy node. */
constexpr std::size_t kButtonCount{17};

/** @brief Build the state with a single raw button held, or none. */
JoypadState StateWith(const std::vector<std::int32_t>& t_buttons) {
  return makeJoypadState(ThumbStick{"L3", 0.0, 0.0}, ThumbStick{"R3", 0.0, 0.0}, Trigger{"L2", 1.0}, Trigger{"R2", 1.0},
                         t_buttons);
}

/** @brief How many buttons the state reports as held. */
int HeldCount(const JoypadState& t_state) {
  int held{0};
  for (const bool value : {t_state.cross, t_state.circle, t_state.triangle, t_state.square, t_state.l1, t_state.r1,
                           t_state.select, t_state.start, t_state.playstation, t_state.l3, t_state.r3, t_state.up,
                           t_state.down, t_state.left, t_state.right}) {
    held += value ? 1 : 0;
  }
  return held;
}

struct ButtonCase {
  std::size_t index;
  bool JoypadState::* field;
};

class EachButton : public testing::TestWithParam<ButtonCase> {};

}  // namespace

TEST_P(EachButton, SetsItsOwnFieldAndNoOther) {
  std::vector<std::int32_t> buttons(kButtonCount, 0);
  buttons.at(GetParam().index) = 1;

  const auto state = StateWith(buttons);
  EXPECT_TRUE(state.*(GetParam().field));
  EXPECT_EQ(HeldCount(state), 1);
}

// The indices are written out rather than taken from buttonsmap_ps3joy.h: a
// slip in that file would move STOP to another button, and has to fail here.
// They are the order in which the Linux driver of the controller lists its keys
// (JSIOCGBTNMAP), checked on the robot on 25 December 2026.
INSTANTIATE_TEST_SUITE_P(Ps3, EachButton,
                         testing::Values(ButtonCase{0, &JoypadState::cross}, ButtonCase{1, &JoypadState::circle},
                                         ButtonCase{2, &JoypadState::triangle}, ButtonCase{3, &JoypadState::square},
                                         ButtonCase{4, &JoypadState::l1}, ButtonCase{5, &JoypadState::r1},
                                         ButtonCase{8, &JoypadState::select}, ButtonCase{9, &JoypadState::start},
                                         ButtonCase{10, &JoypadState::playstation}, ButtonCase{11, &JoypadState::l3},
                                         ButtonCase{12, &JoypadState::r3}, ButtonCase{13, &JoypadState::up},
                                         ButtonCase{14, &JoypadState::down}, ButtonCase{15, &JoypadState::left},
                                         ButtonCase{16, &JoypadState::right}));

TEST(JoypadStateFactory, ReportsAReleaseAsFalse) {
  EXPECT_EQ(HeldCount(StateWith(std::vector<std::int32_t>(kButtonCount, 0))), 0);
}

TEST(JoypadStateFactory, KeepsTheRemappedAxesApart) {
  // Raw x is positive to the left, a raw trigger runs from 1 to -1.
  const auto state = makeJoypadState(ThumbStick{"L3", -0.5, 0.25}, ThumbStick{"R3", 0.75, -1.0}, Trigger{"L2", 0.0},
                                     Trigger{"R2", -1.0}, std::vector<std::int32_t>(kButtonCount, 0));
  EXPECT_DOUBLE_EQ(state.left_x, 0.5);
  EXPECT_DOUBLE_EQ(state.left_y, 0.25);
  EXPECT_DOUBLE_EQ(state.right_x, -0.75);
  EXPECT_DOUBLE_EQ(state.right_y, -1.0);
  EXPECT_DOUBLE_EQ(state.l2, 0.5);
  EXPECT_DOUBLE_EQ(state.r2, 1.0);
}

TEST(JoypadStateFactory, RefusesTooFewButtons) {
  EXPECT_THROW(StateWith(std::vector<std::int32_t>(kButtonCount - 1, 0)), std::invalid_argument);
  EXPECT_THROW(StateWith({}), std::invalid_argument);
}

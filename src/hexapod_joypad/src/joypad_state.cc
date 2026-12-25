#include "joypad_state.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <tuple>

#include "buttonsmap_ps3joy.h"

namespace {

/** @brief One more than the highest button index the state reads. */
constexpr std::size_t kRequiredButtons{
    std::max({PS3_BUTTON_ACTION_CROSS, PS3_BUTTON_ACTION_CIRCLE, PS3_BUTTON_ACTION_TRIANGLE, PS3_BUTTON_ACTION_SQUARE,
              PS3_BUTTON_L1, PS3_BUTTON_R1, PS3_BUTTON_SELECT, PS3_BUTTON_START, PS3_BUTTON_PAIRING, PS3_BUTTON_L3,
              PS3_BUTTON_R3, PS3_BUTTON_CROSS_UP, PS3_BUTTON_CROSS_DOWN, PS3_BUTTON_CROSS_LEFT,
              PS3_BUTTON_CROSS_RIGHT}) +
    1};

}  // namespace

hexapod_msgs::msg::JoypadState makeJoypadState(const ThumbStick& left, const ThumbStick& right,
                                               const Trigger& left_trigger, const Trigger& right_trigger,
                                               const std::vector<std::int32_t>& buttons) {
  if (buttons.size() < kRequiredButtons) {
    throw std::invalid_argument("joy message carries " + std::to_string(buttons.size()) + " buttons, at least " +
                                std::to_string(kRequiredButtons) + " are required");
  }

  const auto pressed = [&buttons](const int index) { return buttons.at(static_cast<std::size_t>(index)) != 0; };

  hexapod_msgs::msg::JoypadState state;
  std::tie(state.left_x, state.left_y) = left.getAxesValues();
  std::tie(state.right_x, state.right_y) = right.getAxesValues();
  state.l2 = left_trigger.getValue();
  state.r2 = right_trigger.getValue();
  state.cross = pressed(PS3_BUTTON_ACTION_CROSS);
  state.circle = pressed(PS3_BUTTON_ACTION_CIRCLE);
  state.triangle = pressed(PS3_BUTTON_ACTION_TRIANGLE);
  state.square = pressed(PS3_BUTTON_ACTION_SQUARE);
  state.l1 = pressed(PS3_BUTTON_L1);
  state.r1 = pressed(PS3_BUTTON_R1);
  state.select = pressed(PS3_BUTTON_SELECT);
  state.start = pressed(PS3_BUTTON_START);
  state.playstation = pressed(PS3_BUTTON_PAIRING);
  state.l3 = pressed(PS3_BUTTON_L3);
  state.r3 = pressed(PS3_BUTTON_R3);
  state.up = pressed(PS3_BUTTON_CROSS_UP);
  state.down = pressed(PS3_BUTTON_CROSS_DOWN);
  state.left = pressed(PS3_BUTTON_CROSS_LEFT);
  state.right = pressed(PS3_BUTTON_CROSS_RIGHT);
  return state;
}

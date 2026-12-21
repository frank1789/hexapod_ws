#ifndef JOYPAD_STATE_H
#define JOYPAD_STATE_H

#include <cstdint>
#include <vector>

#include "hexapod_msgs/msg/joypad_state.hpp"
#include "joypad_thumbstick.h"
#include "joypad_trigger.h"

/**
 * @brief Collect the whole joypad into one message.
 *
 * @param left left stick, already remapped
 * @param right right stick, already remapped
 * @param left_trigger left trigger, already remapped
 * @param right_trigger right trigger, already remapped
 * @param buttons raw button array of the /joy message
 *
 * @throws std::invalid_argument if the array is too short to hold every button
 * the map in buttonsmap_ps3joy.h refers to.
 */
hexapod_msgs::msg::JoypadState makeJoypadState(const ThumbStick& left, const ThumbStick& right,
                                               const Trigger& left_trigger, const Trigger& right_trigger,
                                               const std::vector<std::int32_t>& buttons);

#endif  // JOYPAD_STATE_H

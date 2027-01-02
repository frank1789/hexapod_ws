/**
 * @file joypad_wire.h
 * @author Francesco Argentieri (francesco.argentieri89@gmail.com)
 * @brief The joypad message sent to the animation package.
 * @version 0.3.0
 * @date 2026-12-21
 *
 * @copyright Copyright (c) 2021-2026 Francesco Argentieri
 *
 * SPDX-License-Identifier: MIT
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

#ifndef HEXAPOD_BRIDGE_JOYPAD_WIRE_H_
#define HEXAPOD_BRIDGE_JOYPAD_WIRE_H_

#include <cstdint>
#include <string>

namespace hexapod::bridge {

/** @brief One thumbstick, -1 to 1 on both axes, x positive to the right. */
struct StickPosition {
  double x{0.0};
  double y{0.0};
};

/**
 * @brief How the joypad is held, by its motion sensor. Radians, with the signs of `JoypadState.msg`.
 *
 * Without @ref known the two angles say nothing.
 */
struct JoypadTilt {
  bool known{false};
  double roll{0.0};
  double pitch{0.0};
};

/** @brief The whole joypad at one instant, free of ROS types. */
struct JoypadSnapshot {
  std::uint64_t sequence{0}; /**< Counter of the messages sent. */
  StickPosition left_stick;
  StickPosition right_stick;
  double l2{0.0}; /**< 0 released, 1 fully pressed. */
  double r2{0.0}; /**< 0 released, 1 fully pressed. */
  bool cross{false};
  bool circle{false};
  bool triangle{false};
  bool square{false};
  bool l1{false};
  bool r1{false};
  bool select{false};
  bool start{false};
  bool playstation{false};
  bool l3{false}; /**< The left stick pressed in. */
  bool r3{false}; /**< The right stick pressed in. */
  bool up{false};
  bool down{false};
  bool left{false};
  bool right{false};
  JoypadTilt tilt;
};

/**
 * @brief The joypad format spoken over the second ZeroMQ socket.
 *
 * ```
 * {"schema": 1, "type": "joypad", "seq": 42,
 *  "sticks": {"L3": [0.0, 0.0], "R3": [0.0, 0.0]},
 *  "triggers": {"L2": 0.0, "R2": 0.0},
 *  "buttons": {"Cross": 0, "Start": 1, ...},
 *  "tilt": {"known": true, "roll": 0.1, "pitch": -0.05}}
 * ```
 *
 * The tilt is in radians. Where it is not known both angles are sent as 0, which does not mean level.
 *
 * Every message is the complete state, so losing one does no harm: the next
 * carries everything the lost one did.
 */
class JoypadWire {
 public:
  /** @brief Schema version this build produces. */
  static constexpr std::uint32_t kSchemaVersion{1};

  /**
   * @brief Encode one snapshot.
   *
   * @throws std::invalid_argument if an axis or a trigger is not finite, which
   * JSON cannot express: it would reach the receiver as a null. A tilt that is not
   * finite is sent as not known instead: the motion sensor must not silence the buttons.
   */
  [[nodiscard]] static std::string Encode(const JoypadSnapshot& t_snapshot);
};

}  // namespace hexapod::bridge

#endif  // HEXAPOD_BRIDGE_JOYPAD_WIRE_H_

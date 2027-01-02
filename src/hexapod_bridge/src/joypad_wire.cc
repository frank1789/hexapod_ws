/**
 * @file joypad_wire.cc
 * @author Francesco Argentieri (francesco.argentieri89@gmail.com)
 * @brief Encoding of the joypad message.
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

#include "hexapod_bridge/joypad_wire.h"

#include <cmath>
#include <nlohmann/json.hpp>
#include <stdexcept>

namespace hexapod::bridge {

std::string JoypadWire::Encode(const JoypadSnapshot& t_snapshot) {
  for (const auto value : {t_snapshot.left_stick.x, t_snapshot.left_stick.y, t_snapshot.right_stick.x,
                           t_snapshot.right_stick.y, t_snapshot.l2, t_snapshot.r2}) {
    if (!std::isfinite(value)) {
      throw std::invalid_argument("a joypad axis is not a finite number");
    }
  }

  // Buttons travel as 0 or 1, as they do in sensor_msgs/msg/Joy.
  const auto as_number = [](const bool t_held) { return t_held ? 1 : 0; };

  nlohmann::json document;
  document["schema"] = kSchemaVersion;
  document["type"] = "joypad";
  document["seq"] = t_snapshot.sequence;
  document["sticks"]["L3"] = nlohmann::json::array({t_snapshot.left_stick.x, t_snapshot.left_stick.y});
  document["sticks"]["R3"] = nlohmann::json::array({t_snapshot.right_stick.x, t_snapshot.right_stick.y});
  document["triggers"]["L2"] = t_snapshot.l2;
  document["triggers"]["R2"] = t_snapshot.r2;

  auto& buttons = document["buttons"];
  buttons["Cross"] = as_number(t_snapshot.cross);
  buttons["Circle"] = as_number(t_snapshot.circle);
  buttons["Triangle"] = as_number(t_snapshot.triangle);
  buttons["Square"] = as_number(t_snapshot.square);
  buttons["L1"] = as_number(t_snapshot.l1);
  buttons["R1"] = as_number(t_snapshot.r1);
  buttons["Select"] = as_number(t_snapshot.select);
  buttons["Start"] = as_number(t_snapshot.start);
  buttons["Playstation"] = as_number(t_snapshot.playstation);
  buttons["L3"] = as_number(t_snapshot.l3);
  buttons["R3"] = as_number(t_snapshot.r3);
  buttons["Up"] = as_number(t_snapshot.up);
  buttons["Down"] = as_number(t_snapshot.down);
  buttons["Left"] = as_number(t_snapshot.left);
  buttons["Right"] = as_number(t_snapshot.right);

  const JoypadTilt& tilt = t_snapshot.tilt;
  const bool is_known = tilt.known && std::isfinite(tilt.roll) && std::isfinite(tilt.pitch);
  document["tilt"]["known"] = is_known;
  document["tilt"]["roll"] = is_known ? tilt.roll : 0.0;
  document["tilt"]["pitch"] = is_known ? tilt.pitch : 0.0;

  return document.dump();
}

}  // namespace hexapod::bridge

/**
 * @file gait_wire.h
 * @brief The walk sent to the animation package, and the changes it asks for.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_BRIDGE_GAIT_WIRE_H_
#define HEXAPOD_BRIDGE_GAIT_WIRE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "hexapod_bridge/servo_presence.h"

namespace hexapod::bridge {

/** @brief The walk at one moment. Metres and radians, as in `GaitState.msg`. */
struct GaitSnapshot {
  static constexpr std::size_t kLegCount{6};

  std::uint64_t sequence{0};
  std::string gait;
  std::string selected;
  double speed{1.0};
  double step_length{};
  double step_height{};
  double step_length_min{}; /**< What the walk accepts, ends included. */
  double step_length_max{};
  double step_height_min{};
  double step_height_max{};
  bool walking{false};
  Servos servos{Servos::kUnknown};                     /**< Of the robot, not of the walk: it goes along. */
  std::array<double, 3> base{};                        /**< x, y, yaw. */
  std::array<std::array<double, 3>, kLegCount> feet{}; /**< x, y, z of each leg. */
};

/** @brief A change to the walk. An empty name or a zero leaves it as it is. */
struct GaitRequest {
  std::string gait;
  double speed{0.0};
  double step_length{0.0};
  double step_height{0.0};
};

/**
 * @brief The two gait formats spoken over ZeroMQ.
 *
 * Out, every message being complete, so that losing one does no harm:
 *
 * ```
 * {"schema": 1, "type": "gait", "seq": 42, "gait": "tripod", "selected": "wave",
 *  "speed": 1.0, "step_length": 0.1, "step_height": 0.03,
 *  "step_length_min": 0.02, "step_length_max": 0.1, "step_height_min": 0.02,
 *  "step_height_max": 0.05, "walking": true, "servos": "absent",
 *  "base": [0.12, 0.0, 0.0], "feet": {"L_front": [0.14, 0.139, 0.0], ...}}
 * ```
 *
 * In, with at least one of the four, the step in metres:
 *
 * ```
 * {"schema": 1, "type": "gait_settings", "gait": "wave", "speed": 0.5,
 *  "step_length": 0.06, "step_height": 0.04}
 * ```
 */
class GaitWire {
 public:
  static constexpr std::uint32_t kSchemaVersion{1};

  /** @brief Names of the legs, in the order of `GaitState.msg`. */
  static constexpr std::array<std::string_view, GaitSnapshot::kLegCount> kLegNames{"L_front", "L_mid", "L_back",
                                                                                   "R_front", "R_mid", "R_back"};

  /**
   * @brief Encode one message.
   * @throws std::invalid_argument if a number is not finite
   */
  [[nodiscard]] static std::string Encode(const GaitSnapshot& t_snapshot);

  /**
   * @brief Decode and check one change.
   *
   * Whether the gait exists, how fast it may go and which steps it takes is for the
   * gait node to say.
   *
   * @throws std::invalid_argument naming the field that is wrong
   */
  [[nodiscard]] static GaitRequest DecodeSettings(std::string_view t_payload);
};

}  // namespace hexapod::bridge

#endif  // HEXAPOD_BRIDGE_GAIT_WIRE_H_

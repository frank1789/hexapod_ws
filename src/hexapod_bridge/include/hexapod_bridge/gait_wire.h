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

namespace hexapod::bridge {

/** @brief The walk at one moment. Metres and radians, as in `GaitState.msg`. */
struct GaitSnapshot {
  static constexpr std::size_t kLegCount{6};

  std::uint64_t sequence{0};
  std::string gait;
  std::string selected;
  double speed{1.0};
  bool walking{false};
  std::array<double, 3> base{};                        /**< x, y, yaw. */
  std::array<std::array<double, 3>, kLegCount> feet{}; /**< x, y, z of each leg. */
};

/** @brief A change to the walk. An empty name or a zero speed leaves it as it is. */
struct GaitRequest {
  std::string gait;
  double speed{0.0};
};

/**
 * @brief The two gait formats spoken over ZeroMQ.
 *
 * Out, every message being complete, so that losing one does no harm:
 *
 * ```
 * {"schema": 1, "type": "gait", "seq": 42, "gait": "tripod", "selected": "wave",
 *  "speed": 1.0, "walking": true, "base": [0.12, 0.0, 0.0],
 *  "feet": {"L_front": [0.14, 0.139, 0.0], ...}}
 * ```
 *
 * In, with at least one of the two:
 *
 * ```
 * {"schema": 1, "type": "gait_settings", "gait": "wave", "speed": 0.5}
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
   * Whether the gait exists and how fast it may go is for the gait node to say.
   *
   * @throws std::invalid_argument naming the field that is wrong
   */
  [[nodiscard]] static GaitRequest DecodeSettings(std::string_view t_payload);
};

}  // namespace hexapod::bridge

#endif  // HEXAPOD_BRIDGE_GAIT_WIRE_H_

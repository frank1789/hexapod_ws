/**
 * @file footholds.h
 * @brief Where the walk says the feet are, and which of them stand.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_DASHBOARD_FOOTHOLDS_H_
#define HEXAPOD_DASHBOARD_FOOTHOLDS_H_

#include <array>
#include <cstddef>
#include <span>
#include <string_view>

namespace hexapod::dashboard {

/** @brief Red, green, blue and opacity, each from 0 to 1. */
struct Colour {
  double r{};
  double g{};
  double b{};
  double a{1.0};
};

inline constexpr std::size_t kLegCount{6};

/**
 * @brief The legs in the order of `gait/state`, under the names its message gives them.
 *
 * Front is the end the walk calls ahead. Which motors that end has is not
 * settled, so these names say nothing about the servos or the URDF.
 */
inline constexpr std::array<std::string_view, kLegCount> kLegNames{"L_front", "L_mid", "L_back",
                                                                   "R_front", "R_mid", "R_back"};

/** @brief A foot that stands on the ground. */
inline constexpr Colour kFootOnGround{.r = 0.2, .g = 1.0, .b = 0.4};
/** @brief A foot in the air. */
inline constexpr Colour kFootInAir{.r = 1.0, .g = 0.75, .b = 0.1};

/** @brief Across the ball drawn at a foot, in metres. */
inline constexpr double kFootholdDiameterM{0.02};
/** @brief Height of the letters of the name of a leg, in metres. */
inline constexpr double kFootholdLabelSizeM{0.015};
/** @brief How far above its foot the name of a leg is written, in metres. */
inline constexpr double kFootholdLabelRiseM{0.03};

/** @brief One foot, seen from the base: metres ahead, to the left and above the ground. */
struct Foothold {
  std::string_view leg;
  double x{};
  double y{};
  double z{};
  bool on_ground{};
  Colour colour;
};

/**
 * @brief Read the six feet of a `gait/state`.
 *
 * A foot is on the ground when its height is at or below the tolerance. These
 * are the places the walk asks for: no foot reports where it is, nor whether
 * it carries weight.
 *
 * @param t_x metres ahead of the base, one for each leg in the order of `kLegNames`
 * @param t_y metres to the left of the base
 * @param t_z metres above the ground
 * @param t_ground_tolerance_m height up to which a foot counts as standing
 * @throws std::invalid_argument unless there are six of each, every one a number, and the tolerance is a number
 *         that is not negative
 */
[[nodiscard]] std::array<Foothold, kLegCount> ComposeFootholds(std::span<const double> t_x, std::span<const double> t_y,
                                                               std::span<const double> t_z,
                                                               double t_ground_tolerance_m);

}  // namespace hexapod::dashboard

#endif  // HEXAPOD_DASHBOARD_FOOTHOLDS_H_

/**
 * @file gait_table.h
 * @brief The gaits: how long each leg is in the air, and when it lifts.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GAIT_GAIT_TABLE_H_
#define HEXAPOD_GAIT_GAIT_TABLE_H_

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

namespace hexapod::gait {

inline constexpr std::size_t kLegCount{6};

/** @brief The legs, in the order every array of this package uses. Ahead is where the robot walks to. */
inline constexpr std::array<std::string_view, kLegCount> kLegNames{"L_front", "L_mid", "L_back",
                                                                   "R_front", "R_mid", "R_back"};

/**
 * @brief One gait.
 *
 * Each leg repeats a cycle: it steps through the air, then stands while the
 * base moves over it.
 */
struct Gait {
  std::string_view name;
  /** @brief The share of the cycle a leg is in the air. */
  double swing;
  /** @brief The moment of the cycle, from 0 to 1, at which each leg lifts. */
  std::array<double, kLegCount> lifts;
};

/**
 * @brief Every gait, from the fastest to the steadiest: the order L3 goes through them.
 *
 * - tripod: three legs step together. They are in the air for less than half
 *   of the cycle, so that for a moment all six stand.
 * - ripple: two legs in the air.
 * - wave: one leg in the air.
 *
 * In the last two the legs of a side step from the back to the front, and the
 * sides are half a cycle apart.
 */
inline constexpr std::array<Gait, 3> kGaits{{
    {.name = "tripod", .swing = 0.4, .lifts = {0.5, 0.0, 0.5, 0.0, 0.5, 0.0}},
    {.name = "ripple", .swing = 1.0 / 3.0, .lifts = {1.0 / 6.0, 5.0 / 6.0, 0.5, 2.0 / 3.0, 1.0 / 3.0, 0.0}},
    {.name = "wave", .swing = 1.0 / 6.0, .lifts = {5.0 / 6.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 1.0 / 6.0, 0.0}},
}};

/** @brief The gait a walk starts with when no setting names one. */
inline constexpr std::string_view kDefaultGait{"ripple"};

/** @brief The place of a gait in @ref kGaits, or nothing for an unknown name. */
[[nodiscard]] std::optional<std::size_t> FindGait(std::string_view t_name) noexcept;

/** @brief The gait after this one, going round. */
[[nodiscard]] constexpr std::size_t FollowingGait(const std::size_t t_gait) noexcept {
  return (t_gait + 1) % kGaits.size();
}

}  // namespace hexapod::gait

#endif  // HEXAPOD_GAIT_GAIT_TABLE_H_

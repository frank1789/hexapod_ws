/**
 * @file step_limits.h
 * @brief How long and how high a step may be.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GAIT_STEP_LIMITS_H_
#define HEXAPOD_GAIT_STEP_LIMITS_H_

namespace hexapod::gait {

/**
 * @brief No range may go beyond these, in metres, whatever the configuration says.
 *
 * They keep out nonsense, a length in centimetres for one, and are no advice. By the lengths
 * in legs.lua no foot has a step longer than 0.2 m around its rest, at any height of the
 * body, and 0.1 m is nearly the height of the hips at rest.
 */
inline constexpr double kLongestStep{0.2};
inline constexpr double kHighestStep{0.1};

/** @brief From the least to the most, both allowed. */
struct Range {
  double least{};
  double most{};

  /** @brief False for a number that is not finite, too. */
  [[nodiscard]] constexpr bool Holds(const double t_value) const noexcept {
    return t_value >= least && t_value <= most;
  }

  /** @brief Whether it is a range above zero that ends at `t_limit` or before. */
  [[nodiscard]] constexpr bool IsWithin(const double t_limit) const noexcept {
    return least > 0.0 && least <= most && most <= t_limit;
  }
};

/** @brief How long and how high a step is, in metres. */
struct StepSize {
  double length{};
  double height{};
};

/** @brief The steps a walk accepts, in metres. */
struct StepLimits {
  Range length;
  Range height;

  [[nodiscard]] constexpr StepSize Largest() const noexcept { return {.length = length.most, .height = height.most}; }

  [[nodiscard]] constexpr bool AreUsable() const noexcept {
    return length.IsWithin(kLongestStep) && height.IsWithin(kHighestStep);
  }
};

}  // namespace hexapod::gait

#endif  // HEXAPOD_GAIT_STEP_LIMITS_H_

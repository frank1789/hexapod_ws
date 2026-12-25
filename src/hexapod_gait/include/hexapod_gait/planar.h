/**
 * @file planar.h
 * @brief Places and movements on the ground: x ahead, y to the left, yaw towards the left.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GAIT_PLANAR_H_
#define HEXAPOD_GAIT_PLANAR_H_

namespace hexapod::gait {

/** @brief A point on the ground, or a speed over it. Metres. */
struct Vector2 {
  double x{0.0};
  double y{0.0};
};

/** @brief A place on the ground with a heading, or a movement seen from one. Metres and radians. */
struct Pose2 {
  double x{0.0};
  double y{0.0};
  double yaw{0.0};
};

/** @brief Constant speeds of the base, along its own axes. Metres and radians a second. */
struct Twist2 {
  double ahead{0.0};
  double left{0.0};
  double turn{0.0};
};

/** @brief Where `t_place` ends up after a movement seen from it. */
[[nodiscard]] Pose2 Compose(const Pose2& t_place, const Pose2& t_moved) noexcept;

/** @brief A fixed point of the ground, as seen from the base after it moved. */
[[nodiscard]] Vector2 SeenAfter(const Pose2& t_moved, const Vector2& t_point) noexcept;

/** @brief The arc covered at constant speeds. */
[[nodiscard]] Pose2 Travel(const Twist2& t_twist, double t_seconds) noexcept;

}  // namespace hexapod::gait

#endif  // HEXAPOD_GAIT_PLANAR_H_

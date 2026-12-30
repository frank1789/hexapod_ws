/**
 * @file walk_angles.h
 * @brief Checks a pose of the walk before it may move the robot.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_BRIDGE_WALK_ANGLES_H_
#define HEXAPOD_BRIDGE_WALK_ANGLES_H_

#include <cstddef>
#include <span>
#include <string>

namespace hexapod::bridge {

/** @brief Every servo of the robot: a step of the walk always names them all. */
inline constexpr std::size_t kWalkJoints{18};

/**
 * @brief Refuse what is no whole pose of the walk.
 *
 * It comes from a topic, and any program on the ROS graph can publish on one.
 *
 * @param t_names the motors
 * @param t_radians their angles as `joint_command` counts them, 0 to π
 * @throws std::invalid_argument unless there are eighteen different motors, each with an angle in range
 */
void CheckWalkAngles(std::span<const std::string> t_names, std::span<const double> t_radians);

}  // namespace hexapod::bridge

#endif  // HEXAPOD_BRIDGE_WALK_ANGLES_H_

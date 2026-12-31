/**
 * @file shipped_walk.h
 * @brief The walk and the body of the gait.yaml that is shipped, for the tests.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GAIT_TEST_SHIPPED_WALK_H_
#define HEXAPOD_GAIT_TEST_SHIPPED_WALK_H_

#include <array>
#include <cstddef>
#include <map>
#include <numbers>
#include <rclcpp/parameter_map.hpp>
#include <string>

#include "configuration_loader.h"
#include "hexapod_gait/body_moves.h"
#include "hexapod_gait/gait_engine.h"
#include "hexapod_gait/walk_reach.h"
#include "hexapod_model/walk_pose.h"

namespace hexapod::gait::test {

using Signs = std::array<double, model::kJointCount>;

inline Signs Same() {
  Signs signs{};
  signs.fill(1.0);
  return signs;
}

inline std::map<std::string, rclcpp::Parameter> Shipped() {
  std::map<std::string, rclcpp::Parameter> given;
  for (const auto& [node, parameters] : rclcpp::parameter_map_from_yaml_file(CONFIGURATION)) {
    for (const auto& parameter : parameters) {
      given[parameter.get_name()] = parameter;
    }
  }
  return given;
}

/** @brief The walk that is shipped, with the longest and the highest step it may be told to take. */
inline WalkSettings LargestStep() {
  const auto given = Shipped();
  const auto number = [&given](const std::string& t_name) { return given.at(t_name).as_double(); };
  WalkSettings settings{.step_length = number("step_length_max"),
                        .step_height = number("step_height_max"),
                        .limits = {.length = {.least = number("step_length_min"), .most = number("step_length_max")},
                                   .height = {.least = number("step_height_min"), .most = number("step_height_max")}},
                        .swing_time = number("swing_time")};
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    settings.rests.at(leg) = {.x = given.at("rest_x").as_double_array().at(leg),
                              .y = given.at("rest_y").as_double_array().at(leg)};
  }
  return settings;
}

/** @brief The body that is shipped. */
inline BodySettings ShippedBody() {
  const auto given = Shipped();
  const auto number = [&given](const std::string& t_name) { return given.at(t_name).as_double(); };
  constexpr double kDegree{std::numbers::pi / 180.0};
  return {.shift_rate = number("body_shift_rate"),
          .shift_most = number("body_shift_max"),
          .up_rate = number("body_height_rate"),
          .up = {.least = number("body_height_min"), .most = number("body_height_max")},
          .yaw_rate = number("body_yaw_rate_deg_s") * kDegree,
          .yaw_most = number("body_yaw_max_deg") * kDegree,
          .tilt_rate = number("body_tilt_rate_deg_s") * kDegree,
          .tilt_most = number("body_tilt_max_deg") * kDegree};
}

/** @brief The legs that are shipped. */
inline model::WalkPoseSolver Solver(const Signs& t_signs = Same()) {
  static const std::string kLegs = model::ConfigurationPath("legs.lua");
  static const model::HexapodModel kModel{model::LoadRobotConfiguration(kLegs)};
  static const double kPivot = model::LoadBodyPivot(kLegs);
  return model::WalkPoseSolver{kModel, model::JointConvention{t_signs}, kPivot};
}

inline WalkReach Reach() { return WalkReach{LargestStep().rests, LargestStep().limits.Largest(), Solver()}; }

/** @brief The body that is shipped, over the legs that are. */
inline BodyMoves Body() { return BodyMoves{ShippedBody(), Reach()}; }

/** @brief The walk that is shipped, with the step from the factory. */
inline WalkSettings FactoryStep() {
  const auto given = Shipped();
  WalkSettings settings = LargestStep();
  settings.step_length = given.at("step_length").as_double();
  settings.step_height = given.at("step_height").as_double();
  return settings;
}

inline model::FootArray Feet(const GaitEngine& t_engine) {
  model::FootArray feet;
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    const FootOffset foot = t_engine.FootInBase(leg);
    feet.at(leg) = {foot.x, foot.y, foot.z};
  }
  return feet;
}

/** @brief The same move for the kinematics. */
inline model::BodyMove ForTheModel(const BodyMove& t_move) {
  return {.ahead = t_move.ahead,
          .left = t_move.left,
          .up = t_move.up,
          .roll = t_move.roll,
          .pitch = t_move.pitch,
          .yaw = t_move.yaw};
}

/**
 * @brief Every way to hold the four pairs of controls beside the arrows at once: 81.
 *
 * Each comes with one of the nine ways to hold the arrows, so that every pair of moves is seen together; all
 * 729 take minutes.
 */
template <typename Visitor>
void ForEveryCombination(const Visitor& t_visit) {
  constexpr std::array<double, 3> kWays{0.0, 1.0, -1.0};
  std::size_t turn = 0;
  for (const double up : kWays) {
    for (const double roll : kWays) {
      for (const double pitch : kWays) {
        for (const double yaw : kWays) {
          const std::size_t arrows = (turn + (turn / 9)) % 9;
          t_visit(BodyDrive{.ahead = kWays.at(arrows / 3),
                            .left = kWays.at(arrows % 3),
                            .up = up,
                            .roll = roll,
                            .pitch = pitch,
                            .yaw = yaw});
          ++turn;
        }
      }
    }
  }
}

}  // namespace hexapod::gait::test

#endif  // HEXAPOD_GAIT_TEST_SHIPPED_WALK_H_

/**
 * @file joint_map.cc
 * @brief Which servo turns which joint of the URDF, and how their angles compare.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_model/joint_map.h"

#include <algorithm>
#include <stdexcept>

namespace hexapod::model {

const std::array<ModelJoint, kJointCount> kModelJoints{{
    {.motor = "L_coxaA", .joint = "L_front_coxa_jnt"},
    {.motor = "L_femurA", .joint = "L_front_femur_jnt"},
    {.motor = "L_tibiaA", .joint = "L_front_tibia_jnt"},
    {.motor = "L_coxaB", .joint = "L_mid_coxa_jnt"},
    {.motor = "L_femurB", .joint = "L_mid_femur_jnt"},
    {.motor = "L_tibiaB", .joint = "L_mid_tibia_jnt"},
    {.motor = "L_coxaC", .joint = "L_back_coxa_jnt"},
    {.motor = "L_femurC", .joint = "L_back_femur_jnt"},
    {.motor = "L_tibiaC", .joint = "L_back_tibia_jnt"},
    {.motor = "R_coxaA", .joint = "R_front_coxa_jnt"},
    {.motor = "R_femurA", .joint = "R_front_femur_jnt"},
    {.motor = "R_tibiaA", .joint = "R_front_tibia_jnt"},
    {.motor = "R_coxaB", .joint = "R_mid_coxa_jnt"},
    {.motor = "R_femurB", .joint = "R_mid_femur_jnt"},
    {.motor = "R_tibiaB", .joint = "R_mid_tibia_jnt"},
    {.motor = "R_coxaC", .joint = "R_back_coxa_jnt"},
    {.motor = "R_femurC", .joint = "R_back_femur_jnt"},
    {.motor = "R_tibiaC", .joint = "R_back_tibia_jnt"},
}};

JointConvention::JointConvention(const std::span<const double> t_signs) {
  if (t_signs.size() != kJointCount) {
    throw std::invalid_argument("the signs need one number for each of the eighteen joints");
  }
  if (!std::ranges::all_of(t_signs, [](const double t_sign) { return t_sign == 1.0 || t_sign == -1.0; })) {
    throw std::invalid_argument("a sign is +1 or -1");
  }
  std::ranges::copy(t_signs, signs_.begin());
}

double JointConvention::ToModel(const std::size_t t_joint, const double t_command) const {
  return signs_.at(t_joint) * (t_command - kRestRadians);
}

double JointConvention::ToCommand(const std::size_t t_joint, const double t_model) const {
  return kRestRadians + (signs_.at(t_joint) * t_model);
}

}  // namespace hexapod::model

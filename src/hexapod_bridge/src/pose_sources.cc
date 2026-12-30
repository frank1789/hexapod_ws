/**
 * @file pose_sources.cc
 * @brief Whose poses the robot follows: those of Maya, or those of the walk.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_bridge/pose_sources.h"

#include <stdexcept>

namespace hexapod::bridge {

std::string_view NameOf(const PoseSource t_source) noexcept {
  switch (t_source) {
    case PoseSource::kNone:
      return "none";
    case PoseSource::kMaya:
      return "maya";
    case PoseSource::kWalk:
      return "walk";
  }
  return "unknown";
}

PoseSources::PoseSources(const std::chrono::milliseconds t_timeout) : timeout_{t_timeout} {
  if (t_timeout <= std::chrono::milliseconds::zero()) {
    throw std::invalid_argument("the timeout of a source of poses must be greater than zero");
  }
}

bool PoseSources::Note(const PoseSource t_source, const TimePoint t_now) noexcept {
  if (t_source == PoseSource::kMaya) {
    if (!Alive(last_maya_, t_now)) {
      maya_since_ = t_now;
    }
    last_maya_ = t_now;
  } else if (t_source == PoseSource::kWalk) {
    last_walk_ = t_now;
  }
  return t_source != PoseSource::kNone && Update(t_now) == t_source;
}

PoseSource PoseSources::Update(const TimePoint t_now) noexcept {
  const bool walk = Alive(last_walk_, t_now);
  if (!Alive(last_maya_, t_now)) {
    followed_ = walk ? PoseSource::kWalk : PoseSource::kNone;
  } else if (followed_ != PoseSource::kWalk || !walk || *last_maya_ - maya_since_ >= timeout_) {
    followed_ = PoseSource::kMaya;
  }
  return followed_;
}

bool PoseSources::Alive(const std::optional<TimePoint>& t_last, const TimePoint t_now) const noexcept {
  return t_last.has_value() && t_now - *t_last <= timeout_;
}

}  // namespace hexapod::bridge

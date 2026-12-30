/**
 * @file pose_sources.h
 * @brief Whose poses the robot follows: those of Maya, or those of the walk.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_BRIDGE_POSE_SOURCES_H_
#define HEXAPOD_BRIDGE_POSE_SOURCES_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

namespace hexapod::bridge {

/** @brief Who sends poses. */
enum class PoseSource : std::uint8_t {
  kNone, /**< Nobody is alive. */
  kMaya, /**< The ZeroMQ stream, from Maya or Blender. */
  kWalk  /**< The walk of the joypad, worked out by hexapod_model. */
};

/** @brief As `pose_source` says it: `none`, `maya` or `walk`. */
[[nodiscard]] std::string_view NameOf(PoseSource t_source) noexcept;

/**
 * @brief Chooses between two sources of poses. It arms and stops nothing.
 *
 * Maya wins while its stream is alive, and the walk is followed when it is not:
 * the rule of the owner of the robot, 30 December 2026. A source is alive until it
 * has sent no valid pose for longer than the timeout, the one that closes the
 * @ref MotionGate.
 *
 * A stream that comes and goes must not make the robot swing between two poses.
 * So Maya is left only once it is silent for longer than the timeout, and takes over from a
 * living walk only after it has streamed for the timeout without such a gap.
 *
 * Free of ROS and of ZeroMQ, and holds no clock.
 */
class PoseSources {
 public:
  using TimePoint = std::chrono::steady_clock::time_point;

  /** @throws std::invalid_argument if the timeout is not positive. */
  explicit PoseSources(std::chrono::milliseconds t_timeout);

  /**
   * @brief A valid pose arrived.
   *
   * @return whether it is one to follow
   */
  bool Note(PoseSource t_source, TimePoint t_now) noexcept;

  /** @brief Look again who is alive, and say who is followed. */
  PoseSource Update(TimePoint t_now) noexcept;

  /** @brief Who is followed, as of the last call. */
  [[nodiscard]] PoseSource followed() const noexcept { return followed_; }

 private:
  [[nodiscard]] bool Alive(const std::optional<TimePoint>& t_last, TimePoint t_now) const noexcept;

  std::chrono::milliseconds timeout_;
  std::optional<TimePoint> last_maya_;
  std::optional<TimePoint> last_walk_;
  TimePoint maya_since_{}; /**< Since when Maya streams without a gap. */
  PoseSource followed_{PoseSource::kNone};
};

}  // namespace hexapod::bridge

#endif  // HEXAPOD_BRIDGE_POSE_SOURCES_H_

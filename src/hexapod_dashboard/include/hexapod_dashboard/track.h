/**
 * @file track.h
 * @brief Where the walk says the base has been.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_DASHBOARD_TRACK_H_
#define HEXAPOD_DASHBOARD_TRACK_H_

#include <cstddef>
#include <deque>
#include <optional>

namespace hexapod::dashboard {

/** @brief The base as `gait/state` counts it: metres ahead and to the left, radians turned to the left. */
struct BasePose {
  double x{};
  double y{};
  double yaw{};
};

/** @brief A turn about the axis that points up, as the two parts of a quaternion that are not zero. */
struct YawRotation {
  double z{};
  double w{1.0};
};

/** @brief The quaternion of a turn about the axis that points up; x and y are zero. */
[[nodiscard]] YawRotation RotationOfYaw(double t_yaw);

/** @brief When a pose is kept, and how many are. */
struct TrackSettings {
  double step_m{};      /**< a pose is kept once the base is further than this from the one kept last */
  double turn_rad{};    /**< or has turned more than this since */
  double jump_m{};      /**< a pose further than this from the one before it is another walk */
  std::size_t length{}; /**< poses kept; the oldest goes first */
};

/**
 * @brief The way walked, thinned out and of a bounded length.
 *
 * It is drawn from the steps the walk counted, so it is where the robot would
 * be if no foot slipped: the way walked according to the gait, neither a
 * measurement nor a plan.
 *
 * Between two poses that follow one another the base moves by millimetres. A
 * pose that is far from the one before it means the walk started again, or
 * that what lies between was not heard: the track cannot say what happened
 * there, so it starts again as well.
 */
class Track {
 public:
  /**
   * @throws std::invalid_argument unless the step and the turn are above zero, the turn at most half a turn,
   *         the jump above the step, and the length from 2 to 10000
   */
  explicit Track(const TrackSettings& t_settings);

  /**
   * @brief Take the newest pose of the base.
   *
   * @throws std::invalid_argument on a pose that is not made of numbers; the track is left as it was
   */
  void Add(const BasePose& t_pose);

  /** @brief The poses kept, oldest first. */
  [[nodiscard]] const std::deque<BasePose>& poses() const { return poses_; }

 private:
  TrackSettings settings_;
  std::deque<BasePose> poses_;
  std::optional<BasePose> newest_;
};

}  // namespace hexapod::dashboard

#endif  // HEXAPOD_DASHBOARD_TRACK_H_

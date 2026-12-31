/**
 * @file gait_engine.h
 * @brief The walking cycle: which feet move, where to, and how far the base goes.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GAIT_GAIT_ENGINE_H_
#define HEXAPOD_GAIT_GAIT_ENGINE_H_

#include <array>
#include <cstddef>
#include <optional>

#include "hexapod_gait/gait_table.h"
#include "hexapod_gait/planar.h"
#include "hexapod_gait/step_limits.h"

namespace hexapod::gait {

/** @brief What shapes the walk. Metres and seconds. */
struct WalkSettings {
  /** @brief How far the base goes while a foot stands. */
  double step_length{};
  /** @brief How high a foot is lifted. */
  double step_height{};
  /** @brief The steps it may be told to take while it walks. */
  StepLimits limits{};
  /** @brief How long a foot is in the air at full speed. */
  double swing_time{};
  /** @brief Where the feet rest, seen from the base, in the order of @ref kLegNames. */
  std::array<Vector2, kLegCount> rests{};
};

/** @brief How much of the full speed is asked for, from -1 to 1 each. */
struct Drive {
  double ahead{0.0};
  double left{0.0};
  double turn{0.0}; /**< Positive to the left. */
};

/** @brief Whether nothing at all is asked for. */
[[nodiscard]] constexpr bool IsNothing(const Drive& t_drive) noexcept {
  return t_drive.ahead == 0.0 && t_drive.left == 0.0 && t_drive.turn == 0.0;
}

/** @brief How far a foot is from where it rests, along the axes of the base. Metres. */
struct FootOffset {
  double x{0.0};
  double y{0.0};
  double z{0.0};
};

/** @brief Where the six feet are, seen from the base, z above the ground, in the order of @ref kLegNames. */
using FootPlaces = std::array<FootOffset, kLegCount>;

/**
 * @brief Turns a direction into feet and a moving base. No ROS and no joints.
 *
 * A foot on the ground keeps its place in the world. A foot in the air leaves
 * and meets the ground at the speed of the ground, so that it does not drag.
 *
 * Steps have the length asked for and a variable pace. When a foot would leave the
 * end of its step before the cycle lifts it, the base waits.
 *
 * Another length does not stop the walk. Each leg takes it at its own next lift, and the base
 * comes to the speed of the new length gradually, going no faster than the legs that still
 * stand, or will land, with a shorter step can bear until they lift again.
 */
class GaitEngine {
 public:
  /** @brief The slowest and the quickest pace that may be asked for. */
  static constexpr double kMinPace{0.05};
  static constexpr double kMaxPace{2.0};

  /**
   * @param t_settings lengths, times and resting places
   * @throws std::invalid_argument if a length or a time is not above zero, the
   * limits are not usable or do not hold the step, or a resting place is not finite or is the centre of the base
   */
  explicit GaitEngine(const WalkSettings& t_settings);

  /**
   * @brief Walk for a while.
   *
   * Once nothing is asked for, a walk that has begun goes on until every foot
   * is down at rest.
   *
   * @param t_wanted the direction, anything outside -1 to 1 counts as the limit
   * @param t_seconds time since the last call; a stall counts as 0.1 s at most
   */
  void Advance(const Drive& t_wanted, double t_seconds);

  /**
   * @brief Let time pass with every foot and the base where they are.
   *
   * Only the direction follows what is wanted, as fast as in @ref Advance: the walk goes on with that one. At
   * rest it does nothing.
   */
  void Hold(const Drive& t_wanted, double t_seconds);

  /**
   * @brief Walk with another gait from now on.
   *
   * It begins once the feet in the air are down.
   *
   * @throws std::out_of_range if there is no such gait
   */
  void Select(std::size_t t_gait);

  /**
   * @brief How fast the steps are, 1 being the settings. Their length stays the same.
   *
   * It counts at once, under a foot in the air too: every foot and the base go on along the way they
   * were on, faster or slower.
   *
   * @throws std::invalid_argument outside `kMinPace` to `kMaxPace`
   */
  void SetPace(double t_pace);

  /**
   * @brief How far the base goes while a foot stands, from now on.
   *
   * It counts from the next foot that lifts, and the walk goes on. A foot in the air lands where it was
   * going, as far from its rest as the length it was lifted with says. The speed of the base follows
   * gradually: down to a shorter step in the time of a step at most, up to a longer one once every leg
   * has lifted with it. Asked for again and again, it is the newest that counts.
   *
   * @throws std::invalid_argument outside the limits; the step stays as it was
   */
  void SetStepLength(double t_length);

  /**
   * @brief How high a foot is lifted, from the next one that lifts.
   *
   * A foot in the air goes on to the height it was lifted for, and the walk does not wait.
   *
   * @throws std::invalid_argument outside the limits; the step stays as it was
   */
  void SetStepHeight(double t_height);

  /** @brief The length the next foot is lifted for: the one asked for last. */
  [[nodiscard]] double step_length() const noexcept { return settings_.step_length; }
  /** @brief The height the next foot is lifted to. */
  [[nodiscard]] double step_height() const noexcept { return settings_.step_height; }
  [[nodiscard]] const StepLimits& limits() const noexcept { return settings_.limits; }

  /** @brief The gait asked for last. */
  [[nodiscard]] std::size_t selected() const noexcept { return selected_; }
  /** @brief The gait being walked: the old one until its feet are down. */
  [[nodiscard]] std::size_t current() const noexcept { return walking_ ? current_ : selected_; }
  [[nodiscard]] double pace() const noexcept { return pace_; }
  /** @brief Whether a foot is still away from its rest, or something is asked for. */
  [[nodiscard]] bool walking() const noexcept { return walking_; }
  /** @brief Whether the base has a direction: false while only the last feet come down. */
  [[nodiscard]] bool moving() const noexcept;
  /** @brief Where the base is, from where it was when the engine was built. */
  [[nodiscard]] const Pose2& base() const noexcept { return base_; }
  [[nodiscard]] const std::array<FootOffset, kLegCount>& feet() const noexcept { return feet_; }
  /** @brief Whether a leg is in the air. */
  [[nodiscard]] bool stepping(const std::size_t t_leg) const { return steps_.at(t_leg).has_value(); }
  /** @brief Where a foot is, seen from the base: its rest and its offset. */
  [[nodiscard]] FootOffset FootInBase(std::size_t t_leg) const;
  [[nodiscard]] FootPlaces FeetInBase() const;

 private:
  /** @brief Speed and acceleration of a foot in the air, along one axis. */
  struct Motion {
    double speed{0.0};
    double acceleration{0.0};
  };

  /** @brief A foot in the air. */
  struct Step {
    Motion x;
    Motion y;
    double lifted_from{0.0};       /**< Height at which it began. */
    double height{0.0};            /**< How high it goes. */
    std::optional<Vector2> target; /**< Where it comes down, as an offset from its rest. */
  };

  /** @brief The lengths a leg has to do with, from one lift to the next. */
  struct Stride {
    double lifted_with{0.0}; /**< The length when it lifted: where it lands follows from it. */
    double longest{0.0};     /**< The longest walked with since: how far from its rest it may stand follows from it. */
  };

  /** @brief The speeds for one gait, and what follows from them. */
  struct Flow {
    Twist2 twist;                            /**< Speed of the base. */
    std::array<Vector2, kLegCount> ground{}; /**< How the ground runs under each foot. */
    double quickest{0.0};                    /**< Cycles a second at full speed. */
    double usual{0.0};                       /**< Cycles a second for full steps at this speed. */
    double ahead{0.0};                       /**< Seconds before its rest at which a foot comes down. */
  };

  /** @brief How long a call lasts for the walk: the pace is how fast its time passes, and nothing else knows it. */
  [[nodiscard]] double Passed(double t_seconds) const;
  void Approach(const Drive& t_wanted, double t_passed);
  [[nodiscard]] Flow FlowFor(const Gait& t_gait) const;
  [[nodiscard]] double BestPhase(const Gait& t_gait, const Flow& t_flow) const;
  [[nodiscard]] double PhaseToSettle(const Gait& t_gait, double t_otherwise) const;
  [[nodiscard]] double StandingTime(std::size_t t_leg, const Flow& t_flow) const;
  void LiftFeet(const std::array<double, kLegCount>& t_since, const Flow& t_flow);
  [[nodiscard]] double NeededRate(const std::array<double, kLegCount>& t_since, const Flow& t_flow) const;
  void MoveFoot(std::size_t t_leg, const Pose2& t_moved);
  void SwingFoot(std::size_t t_leg, const Flow& t_flow, double t_swing, double t_since, double t_rate, double t_slowed,
                 double t_seconds);
  [[nodiscard]] bool AnyInTheAir() const noexcept;
  [[nodiscard]] bool AtRest(std::size_t t_leg) const;
  /** @brief Whether a new gait waits for the feet in the air. */
  [[nodiscard]] bool Changing() const noexcept { return current_ != selected_; }
  /** @brief The longest step whose speed every leg can bear until it lifts again, up to the one asked for. */
  [[nodiscard]] double LengthToGoBy(const std::array<double, kLegCount>& t_since, const Flow& t_flow) const;
  /** @brief One stretch of the walk with no foot lifting or landing inside it; returns its length. */
  double AdvanceStretch(double t_left);

  WalkSettings settings_;
  double widest_{0.0}; /**< Distance of the furthest resting foot. */

  std::array<FootOffset, kLegCount> feet_{};
  std::array<std::optional<Step>, kLegCount> steps_{};
  Pose2 base_{};
  Drive drive_{};
  double phase_{0.0};
  double pace_{1.0};
  std::size_t current_{0};
  std::size_t selected_{0};
  std::array<Stride, kLegCount> strides_{};
  double base_length_{0.0}; /**< The length the speed of the base belongs to: on its way to the one asked for. */
  bool walking_{false};
  bool fresh_{true}; /**< A gait that has not lifted a foot yet. */
};

}  // namespace hexapod::gait

#endif  // HEXAPOD_GAIT_GAIT_ENGINE_H_

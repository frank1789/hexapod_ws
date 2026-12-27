/**
 * @file obstacles.h
 * @brief The nearest things in each part of a depth picture.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_PERCEPTION_OBSTACLES_H_
#define HEXAPOD_PERCEPTION_OBSTACLES_H_

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "hexapod_perception/frame.h"

namespace hexapod::perception {

inline constexpr double kDefaultObstacleDistanceM{0.60};
inline constexpr double kDefaultObstacleFraction{0.10};
inline constexpr std::size_t kDefaultObstacleFields{8};
inline constexpr std::size_t kDefaultObstacleRows{6};

/** @brief What makes a part of the picture an obstacle. */
struct ObstacleSettings {
  /** @brief A pixel nearer than this is near. */
  double distance_m{kDefaultObstacleDistanceM};
  /** @brief The share of the pixels of a cell that must be near, above 0 and at most 1. */
  double fraction{kDefaultObstacleFraction};
  /** @brief Cells across the picture. */
  std::size_t columns{kDefaultObstacleFields};
  /** @brief Cells down the picture. */
  std::size_t rows{kDefaultObstacleRows};
};

/** @brief One cell of the grid with something near in it, in pixels of the picture it was found in. */
struct Obstacle {
  /** @brief The left edge: the first column of pixels of the cell. */
  std::size_t x{};
  /** @brief The top edge: the first row of pixels of the cell. */
  std::size_t y{};
  std::size_t width{};
  std::size_t height{};
  /** @brief How near, see ObstacleGrid. */
  double distance_m{};
};

/**
 * @brief Divides a depth picture into a grid and says which cells hold something near.
 *
 * This is the depth picture read in pieces and nothing more. A cell is a
 * rectangle of the depth picture, so it lies over the depth picture and not
 * over the colour one, whose lens is elsewhere on the camera and sees another
 * field: that needs the depth aligned to colour, which the camera does not
 * publish by default. It is not a map either: nothing is remembered from one
 * picture to the next, nothing is placed in the room, and what the camera
 * cannot resolve (0, no data) is not there for it, however near it stands.
 *
 * A cell is an obstacle when at least `fraction` of its pixels hold a distance
 * and that distance is below `distance_m`. A pixel of 0 is never near.
 *
 * Its distance is that of the pixel which completes the share: with the near
 * pixels in order, the nearest first, the one at the place `fraction` of the
 * cell asks for. That is the shortest `distance_m` at which the cell would
 * still be an obstacle, so the box and its figure are decided by one rule.
 * The nearest pixel alone was not taken, because a stereo camera gives
 * speckles of a few millimetres in front of nothing; a percentile of the near
 * pixels was not taken, because in a cell with few of them it comes down to
 * the nearest again. Here fewer speckles than the share cannot make a cell an
 * obstacle, and cannot set its distance either.
 */
class ObstacleGrid {
 public:
  /**
   * @throws std::invalid_argument for a grid without a column or a row, a
   *         fraction outside (0, 1], or a distance that is not above zero
   */
  explicit ObstacleGrid(const ObstacleSettings& t_settings);

  /**
   * @brief The cells with something near, row by row from the top left.
   *
   * @param t_picture a little-endian `16UC1` picture in millimetres
   * @throws std::invalid_argument for another encoding, a big-endian picture,
   *         a picture shorter than its size says, or one with fewer pixels
   *         across or down than the grid has cells
   */
  [[nodiscard]] std::vector<Obstacle> Find(const PictureView& t_picture);

 private:
  std::size_t columns_;
  std::size_t rows_;
  double fraction_;
  /** @brief The first distance in millimetres that is not near. */
  std::uint32_t limit_mm_;
  /** @brief The near pixels of the cell at hand, kept between cells so it is allocated once. */
  std::vector<std::uint16_t> near_;
};

/** @brief Obstacles as one array for each field, all of one length: entry i of each is obstacle i. */
struct ObstacleFields {
  std::vector<std::uint32_t> x;
  std::vector<std::uint32_t> y;
  std::vector<std::uint32_t> width;
  std::vector<std::uint32_t> height;
  std::vector<float> distance_m;
};

/** @brief The same obstacles in the same order, laid out as `DashboardObstacles` carries them. */
[[nodiscard]] ObstacleFields ToFields(std::span<const Obstacle> t_obstacles);

}  // namespace hexapod::perception

#endif  // HEXAPOD_PERCEPTION_OBSTACLES_H_

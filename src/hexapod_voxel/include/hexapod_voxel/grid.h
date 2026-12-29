/**
 * @file grid.h
 * @brief Where the voxels are, and one value for each of them.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_VOXEL_GRID_H_
#define HEXAPOD_VOXEL_GRID_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace hexapod::voxel {

/** @brief A point or a length along x, y and z, in metres and in the frame of the splat. */
using Vector3 = std::array<double, 3>;

/** @brief A voxel, or a number of voxels, along x, y and z. */
using Cell = std::array<std::int32_t, 3>;

/** @brief The axis of the splat that points away from the ground. */
enum class UpAxis { kPlusY, kMinusY, kPlusZ };

struct Box {
  Vector3 min{};
  Vector3 max{};
};

/** @brief How many voxels a grid of this size holds. */
std::size_t CountOf(const Cell& t_size);

/** @brief Whether a cell lies in a grid of this size. */
bool Contains(const Cell& t_size, const Cell& t_cell);

/**
 * @brief How many voxels it takes to cover a length: rounded up.
 * @throws std::invalid_argument if the length is negative, not a number or huge
 */
std::int32_t VoxelsIn(double t_length, double t_voxel);

/**
 * @brief Places a grid in the splat.
 *
 * Voxel borders are whole multiples of the voxel size, whatever box was asked
 * for: two grids with the same voxel size line up.
 */
struct GridFrame {
  double voxel{};
  /** @brief The first voxel, counted in voxels from the origin of the splat. */
  Cell first{};
  Cell size{};

  /**
   * @brief The smallest grid that covers a box.
   * @throws std::invalid_argument if the voxel size is not above zero, the box
   * is empty or not finite, or the grid would hold more than t_max_voxels
   */
  static GridFrame Covering(const Box& t_box, double t_voxel, std::uint64_t t_max_voxels);

  /** @brief The cell a point is in. It may lie outside of the grid. */
  [[nodiscard]] Cell CellAt(const Vector3& t_point) const;

  /** @brief The corner of a cell nearest to minus infinity. */
  [[nodiscard]] Vector3 CornerOf(const Cell& t_cell) const;
};

/** @brief One value for each voxel, x running fastest and z slowest. */
template <typename Value>
class Grid {
 public:
  explicit Grid(const Cell& t_size, Value t_value = Value{}) : size_{t_size}, values_(CountOf(t_size), t_value) {}

  [[nodiscard]] const Cell& size() const { return size_; }
  [[nodiscard]] std::size_t count() const { return values_.size(); }
  [[nodiscard]] std::vector<Value>& values() { return values_; }
  [[nodiscard]] const std::vector<Value>& values() const { return values_; }

  [[nodiscard]] std::size_t IndexOf(const Cell& t_cell) const {
    const auto [x, y, z] = t_cell;
    const auto width = static_cast<std::size_t>(size_[0]);
    const auto depth = static_cast<std::size_t>(size_[1]);
    return static_cast<std::size_t>(x) + (width * (static_cast<std::size_t>(y) + depth * static_cast<std::size_t>(z)));
  }

  /** @brief The value of a cell. @throws std::out_of_range past the last value */
  [[nodiscard]] Value& At(const Cell& t_cell) { return values_.at(IndexOf(t_cell)); }
  [[nodiscard]] const Value& At(const Cell& t_cell) const { return values_.at(IndexOf(t_cell)); }

 private:
  Cell size_;
  std::vector<Value> values_;
};

/** @brief A yes, 1, or a no, 0, for each voxel. */
using Mask = Grid<std::uint8_t>;

/** @brief How many voxels of a mask are set. */
std::size_t CountSet(const Mask& t_mask);

}  // namespace hexapod::voxel

#endif  // HEXAPOD_VOXEL_GRID_H_

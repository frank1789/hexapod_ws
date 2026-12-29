/**
 * @file scene.h
 * @brief Grids and splats made up for the tests, whose result is known by construction.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_VOXEL_TEST_SCENE_H_
#define HEXAPOD_VOXEL_TEST_SCENE_H_

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "hexapod_voxel/grid.h"
#include "hexapod_voxel/mesh.h"
#include "hexapod_voxel/splat_ply.h"

namespace hexapod::voxel::test {

/** @brief Give every cell from t_from up to but not including t_to the same value. */
inline void Fill(Mask& t_mask, const Cell& t_from, const Cell& t_to, std::uint8_t t_value) {
  for (std::int32_t z = t_from[2]; z < t_to[2]; ++z) {
    for (std::int32_t y = t_from[1]; y < t_to[1]; ++y) {
      for (std::int32_t x = t_from[0]; x < t_to[0]; ++x) {
        t_mask.At({x, y, z}) = t_value;
      }
    }
  }
}

/** @brief Every cell of a grid of this size, x fastest. */
inline std::vector<Cell> CellsOf(const Cell& t_size) {
  std::vector<Cell> cells;
  for (std::int32_t z = 0; z < t_size[2]; ++z) {
    for (std::int32_t y = 0; y < t_size[1]; ++y) {
      for (std::int32_t x = 0; x < t_size[0]; ++x) {
        cells.push_back({x, y, z});
      }
    }
  }
  return cells;
}

/** @brief A grid that is solid with a room of air in it, one voxel of wall all around. */
inline Mask ClosedRoom(const Cell& t_size) {
  Mask solid{t_size, 1};
  Fill(solid, {1, 1, 1}, {t_size[0] - 1, t_size[1] - 1, t_size[2] - 1}, 0);
  return solid;
}

/** @brief The first room of @ref TwoRooms, and the second: 12 and 10 long, 11 wide, 8 high. */
inline constexpr std::size_t kFirstRoom{12U * 11U * 8U};
inline constexpr std::size_t kSecondRoom{10U * 11U * 8U};
inline constexpr std::int32_t kDoorHeight{6};

/** @brief Two rooms behind each other along x, with a doorway in the wall between them. */
inline Mask TwoRooms(std::int32_t t_door_width) {
  Mask solid = ClosedRoom({25, 13, 10});
  Fill(solid, {13, 0, 0}, {14, 13, 10}, 1);
  Fill(solid, {13, 4, 1}, {14, 4 + t_door_width, 1 + kDoorHeight}, 0);
  return solid;
}

/** @brief A Gaussian so small that it makes solid only the voxel it is in the middle of. */
inline Gaussian Dot(const Cell& t_cell, double t_voxel) {
  const auto middle = [&](std::int32_t t_at) { return static_cast<float>((t_at + 0.5) * t_voxel); };
  const auto scale = static_cast<float>(t_voxel / 8.0);
  return {.centre = {middle(t_cell[0]), middle(t_cell[1]), middle(t_cell[2])},
          .scale = {scale, scale, scale},
          .rotation = {1.0F, 0.0F, 0.0F, 0.0F},
          .opacity = 0.99F};
}

/** @brief A splat that turns into this grid, its first cell being t_first. */
inline std::vector<Gaussian> SplatOf(const Mask& t_solid, const Cell& t_first, double t_voxel) {
  std::vector<Gaussian> splat;
  for (const auto& cell : CellsOf(t_solid.size())) {
    if (t_solid.At(cell) != 0) {
      splat.push_back(Dot({t_first[0] + cell[0], t_first[1] + cell[1], t_first[2] + cell[2]}, t_voxel));
    }
  }
  return splat;
}

/** @brief Area and enclosed volume. The volume is positive if the triangles face away from it. */
struct Extent {
  double area{};
  double volume{};
};

inline Extent Measure(const TriangleMesh& t_mesh) {
  Extent extent;
  for (std::size_t at = 0; at + 2 < t_mesh.indices.size(); at += 3) {
    const auto& one = t_mesh.vertices.at(t_mesh.indices.at(at));
    const auto& two = t_mesh.vertices.at(t_mesh.indices.at(at + 1));
    const auto& three = t_mesh.vertices.at(t_mesh.indices.at(at + 2));
    const Vector3 along{two[0] - one[0], two[1] - one[1], two[2] - one[2]};
    const Vector3 across{three[0] - one[0], three[1] - one[1], three[2] - one[2]};
    const Vector3 normal{(along[1] * across[2]) - (along[2] * across[1]),
                         (along[2] * across[0]) - (along[0] * across[2]),
                         (along[0] * across[1]) - (along[1] * across[0])};
    extent.area += std::sqrt((normal[0] * normal[0]) + (normal[1] * normal[1]) + (normal[2] * normal[2])) / 2.0;
    extent.volume += (one[0] * normal[0] + one[1] * normal[1] + one[2] * normal[2]) / 6.0;
  }
  return extent;
}

/** @brief What a file has to say of a Gaussian, in the order trainers write it. */
std::string PlyOf(const std::vector<Gaussian>& t_splat);

}  // namespace hexapod::voxel::test

#endif  // HEXAPOD_VOXEL_TEST_SCENE_H_

/**
 * @file mesh.cc
 * @brief Implementation of the mesh.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_voxel/mesh.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <unordered_map>

namespace hexapod::voxel {

namespace {

enum class Face : std::uint8_t { kNone, kSeen, kInvented };

/** @brief A part of the mesh that shares the vertices of its rectangles. */
class Part {
 public:
  explicit Part(const GridFrame& t_frame) : frame_{t_frame} {}

  /** @brief Two triangles over four corners given counter-clockwise. */
  void AddRectangle(const std::array<Cell, 4>& t_corners) {
    std::array<std::uint32_t, 4> numbers{};
    std::ranges::transform(t_corners, numbers.begin(), [this](const Cell& t_corner) { return VertexAt(t_corner); });
    mesh_.indices.insert(mesh_.indices.end(), {numbers[0], numbers[1], numbers[2], numbers[0], numbers[2], numbers[3]});
  }

  TriangleMesh Take() { return std::move(mesh_); }

 private:
  std::uint32_t VertexAt(const Cell& t_corner) {
    // There is one more corner than voxels along each axis.
    const auto width = static_cast<std::uint64_t>(frame_.size[0]) + 1;
    const auto depth = static_cast<std::uint64_t>(frame_.size[1]) + 1;
    const std::uint64_t key =
        static_cast<std::uint64_t>(t_corner[0]) +
        (width * (static_cast<std::uint64_t>(t_corner[1]) + depth * static_cast<std::uint64_t>(t_corner[2])));
    const auto [entry, is_new] = numbers_.try_emplace(key, static_cast<std::uint32_t>(mesh_.vertices.size()));
    if (is_new) {
      const Vector3 point = frame_.CornerOf(t_corner);
      mesh_.vertices.push_back(
          {static_cast<float>(point[0]), static_cast<float>(point[1]), static_cast<float>(point[2])});
    }
    return entry->second;
  }

  GridFrame frame_;
  TriangleMesh mesh_;
  std::unordered_map<std::uint64_t, std::uint32_t> numbers_;
};

/** @brief The faces that look one way out of one layer of voxels. */
class Layer {
 public:
  /** @param t_far_side whether the faces lie on the far side of their voxel along the axis, or the near one */
  Layer(const Mask& t_free, const Mask& t_seen, std::size_t t_axis, bool t_far_side)
      : free_{&t_free},
        seen_{&t_seen},
        axis_{t_axis},
        far_side_{t_far_side},
        width_{t_free.size().at(across_)},
        height_{t_free.size().at(along_)},
        faces_(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_)) {}

  void Mesh(std::int32_t t_layer, Part& t_seen, Part& t_invented) {
    Find(t_layer);
    const std::int32_t plane = t_layer + (far_side_ ? 1 : 0);
    for (std::int32_t top = 0; top < height_; ++top) {
      for (std::int32_t left = 0; left < width_;) {
        const Face kind = At(left, top);
        if (kind == Face::kNone) {
          ++left;
          continue;
        }
        const std::int32_t right = EndOfRow(left, top, kind);
        const std::int32_t bottom = EndOfRows(left, right, top, kind);
        Part& part = kind == Face::kSeen ? t_seen : t_invented;
        part.AddRectangle(Corners(plane, {left, top}, {right, bottom}));
        left = right;
      }
    }
  }

 private:
  using Place = std::array<std::int32_t, 2>;

  Face& At(std::int32_t t_across, std::int32_t t_along) {
    return faces_[(static_cast<std::size_t>(t_along) * static_cast<std::size_t>(width_)) +
                  static_cast<std::size_t>(t_across)];
  }

  void Find(std::int32_t t_layer) {
    const std::int32_t beside = t_layer + (far_side_ ? 1 : -1);
    const bool inside = beside >= 0 && beside < free_->size().at(axis_);
    // Steps through the values, which is quicker than an index for every cell.
    const std::array<std::size_t, 3> steps{free_->IndexOf({1, 0, 0}), free_->IndexOf({0, 1, 0}),
                                           free_->IndexOf({0, 0, 1})};
    const std::size_t here = static_cast<std::size_t>(t_layer) * steps.at(axis_);
    const std::size_t there = inside ? static_cast<std::size_t>(beside) * steps.at(axis_) : 0;
    const std::size_t step = steps.at(across_);
    for (std::int32_t along = 0; along < height_; ++along) {
      std::size_t offset = static_cast<std::size_t>(along) * steps.at(along_);
      for (std::int32_t across = 0; across < width_; ++across, offset += step) {
        Face face = Face::kNone;
        if (free_->values()[here + offset] != 0 && (!inside || free_->values()[there + offset] == 0)) {
          face = inside && seen_->values()[there + offset] != 0 ? Face::kSeen : Face::kInvented;
        }
        At(across, along) = face;
      }
    }
  }

  std::int32_t EndOfRow(std::int32_t t_left, std::int32_t t_top, Face t_kind) {
    std::int32_t right = t_left + 1;
    while (right < width_ && At(right, t_top) == t_kind) {
      ++right;
    }
    return right;
  }

  /** @brief How far the row goes on unchanged, taking away the faces it covers. */
  std::int32_t EndOfRows(std::int32_t t_left, std::int32_t t_right, std::int32_t t_top, Face t_kind) {
    const auto unchanged = [&](std::int32_t t_row) {
      return std::all_of(&At(t_left, t_row), &At(t_left, t_row) + (t_right - t_left),
                         [t_kind](Face t_face) { return t_face == t_kind; });
    };
    std::int32_t bottom = t_top;
    while (bottom < height_ && unchanged(bottom)) {
      std::fill_n(&At(t_left, bottom), t_right - t_left, Face::kNone);
      ++bottom;
    }
    return bottom;
  }

  /** @brief Counter-clockwise when seen from the free space. */
  [[nodiscard]] std::array<Cell, 4> Corners(std::int32_t t_plane, const Place& t_from, const Place& t_to) const {
    const auto corner = [&](std::int32_t t_across, std::int32_t t_along) {
      Cell cell{};
      cell.at(axis_) = t_plane;
      cell.at(across_) = t_across;
      cell.at(along_) = t_along;
      return cell;
    };
    std::array<Cell, 4> corners{corner(t_from[0], t_from[1]), corner(t_to[0], t_from[1]), corner(t_to[0], t_to[1]),
                                corner(t_from[0], t_to[1])};
    if (far_side_) {
      std::swap(corners[1], corners[3]);
    }
    return corners;
  }

  const Mask* free_;
  const Mask* seen_;
  std::size_t axis_;
  std::size_t across_{(axis_ + 1) % 3};
  std::size_t along_{(axis_ + 2) % 3};
  bool far_side_;
  std::int32_t width_;
  std::int32_t height_;
  std::vector<Face> faces_;
};

}  // namespace

CollisionMesh BuildMesh(const Mask& t_free, const Mask& t_seen, const GridFrame& t_frame) {
  if (t_free.size() != t_seen.size() || t_free.size() != t_frame.size) {
    throw std::invalid_argument("the grids of the mesh do not have the same size");
  }
  Part seen{t_frame};
  Part invented{t_frame};
  for (std::size_t axis = 0; axis < 3; ++axis) {
    for (const bool far_side : {false, true}) {
      Layer layer{t_free, t_seen, axis, far_side};
      for (std::int32_t number = 0; number < t_free.size().at(axis); ++number) {
        layer.Mesh(number, seen, invented);
      }
    }
  }
  return {.seen = seen.Take(), .invented = invented.Take()};
}

}  // namespace hexapod::voxel

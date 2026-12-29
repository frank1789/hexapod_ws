/**
 * @file test_mesh.cpp
 * @brief Where the faces are, which way they look, and that the .glb says the same.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <nlohmann/json.hpp>
#include <random>
#include <stdexcept>
#include <string>

#include "hexapod_voxel/glb.h"
#include "hexapod_voxel/mesh.h"
#include "scene.h"

namespace {

using hexapod::voxel::BuildMesh;
using hexapod::voxel::Cell;
using hexapod::voxel::CollisionMesh;
using hexapod::voxel::Contains;
using hexapod::voxel::EncodeGlb;
using hexapod::voxel::GridFrame;
using hexapod::voxel::Mask;
using hexapod::voxel::TriangleMesh;
using hexapod::voxel::UpAxis;
using hexapod::voxel::test::CellsOf;
using hexapod::voxel::test::Fill;
using hexapod::voxel::test::Measure;

constexpr std::size_t kCuboid{12U * 3U};  // indices of twelve triangles

GridFrame Unit(const Cell& t_size) { return {.voxel = 1.0, .first = {0, 0, 0}, .size = t_size}; }

/** @brief A free cuboid of 4 by 3 by 2 inside of something seen. */
CollisionMesh FreeCuboid(const GridFrame& t_frame) {
  Mask free{t_frame.size};
  Fill(free, {1, 1, 1}, {5, 4, 3}, 1);
  Mask seen{t_frame.size, 1};
  Fill(seen, {1, 1, 1}, {5, 4, 3}, 0);
  return BuildMesh(free, seen, t_frame);
}

TEST(Mesh, ACuboidIsTwelveTrianglesFacingTheFreeSpace) {
  const CollisionMesh mesh = FreeCuboid(Unit({6, 5, 4}));
  EXPECT_EQ(mesh.seen.indices.size(), kCuboid);
  EXPECT_EQ(mesh.seen.vertices.size(), 8U);
  EXPECT_TRUE(mesh.invented.indices.empty());
  EXPECT_TRUE(mesh.invented.vertices.empty());
  EXPECT_NEAR(Measure(mesh.seen).area, 2.0 * (12 + 8 + 6), 1e-6);
  EXPECT_NEAR(Measure(mesh.seen).volume, -24.0, 1e-6);  // they look inwards, at the free space
}

TEST(Mesh, StandsWhereTheGridStands) {
  const CollisionMesh mesh = FreeCuboid({.voxel = 0.5, .first = {-4, 2, 10}, .size = {6, 5, 4}});
  std::array<float, 3> low{};
  std::array<float, 3> high{};
  for (std::size_t axis = 0; axis < 3; ++axis) {
    const auto by_axis = [&](const auto& t_vertex) { return t_vertex.at(axis); };
    low.at(axis) = std::ranges::min(mesh.seen.vertices, {}, by_axis).at(axis);
    high.at(axis) = std::ranges::max(mesh.seen.vertices, {}, by_axis).at(axis);
  }
  EXPECT_EQ(low, (std::array<float, 3>{-1.5F, 1.5F, 5.5F}));
  EXPECT_EQ(high, (std::array<float, 3>{0.5F, 3.0F, 6.5F}));
}

TEST(Mesh, KeepsWhatWasSeenApartFromWhatWasNot) {
  // A free voxel that rests on something seen, with nothing known around it.
  Mask free{{3, 3, 3}};
  free.At({1, 1, 1}) = 1;
  Mask seen{{3, 3, 3}};
  seen.At({1, 1, 0}) = 1;
  const CollisionMesh mesh = BuildMesh(free, seen, Unit({3, 3, 3}));
  ASSERT_EQ(mesh.seen.indices.size(), 6U);
  EXPECT_EQ(mesh.invented.indices.size(), 30U);
  for (const auto& vertex : mesh.seen.vertices) {
    EXPECT_EQ(vertex[2], 1.0F);
  }
}

TEST(Mesh, TheEdgeOfTheGridIsInvented) {
  const CollisionMesh mesh = BuildMesh(Mask{{4, 3, 2}, 1}, Mask{{4, 3, 2}}, Unit({4, 3, 2}));
  EXPECT_TRUE(mesh.seen.indices.empty());
  EXPECT_EQ(mesh.invented.indices.size(), kCuboid);
  EXPECT_NEAR(Measure(mesh.invented).volume, -24.0, 1e-6);
}

TEST(Mesh, OneFaceOfTwoKindsIsNotMerged) {
  // A floor seen on the left half only.
  Mask free{{4, 1, 2}};
  Fill(free, {0, 0, 1}, {4, 1, 2}, 1);
  Mask seen{{4, 1, 2}};
  Fill(seen, {0, 0, 0}, {2, 1, 1}, 1);
  const CollisionMesh mesh = BuildMesh(free, seen, Unit({4, 1, 2}));
  EXPECT_EQ(mesh.seen.indices.size(), 6U);
  EXPECT_NEAR(Measure(mesh.seen).area, 2.0, 1e-6);
}

struct Faces {
  std::size_t seen{0};
  std::size_t invented{0};
};

/** @brief The faces between free voxels and others, looked for one by one. */
Faces CountFaces(const Mask& t_free, const Mask& t_seen) {
  Faces faces;
  for (const auto& cell : CellsOf(t_free.size())) {
    for (std::size_t side = 0; side < 6 && t_free.At(cell) != 0; ++side) {
      Cell beside = cell;
      beside.at(side / 2) += side % 2 == 0 ? -1 : 1;
      const bool inside = Contains(t_free.size(), beside);
      if (!inside || t_free.At(beside) == 0) {
        ++(inside && t_seen.At(beside) != 0 ? faces.seen : faces.invented);
      }
    }
  }
  return faces;
}

TEST(Mesh, HasEveryFaceOnceOnRandomGrids) {
  std::mt19937 random{5};
  std::bernoulli_distribution coin{0.5};
  const Cell size{7, 6, 5};
  for (int round = 0; round < 30; ++round) {
    Mask free{size};
    Mask seen{size};
    for (std::size_t index = 0; index < free.count(); ++index) {
      free.values().at(index) = coin(random) ? 1 : 0;
      seen.values().at(index) = free.values().at(index) == 0 && coin(random) ? 1 : 0;
    }
    const auto [seen_faces, invented_faces] = CountFaces(free, seen);
    const CollisionMesh mesh = BuildMesh(free, seen, Unit(size));
    ASSERT_NEAR(Measure(mesh.seen).area, static_cast<double>(seen_faces), 1e-6);
    ASSERT_NEAR(Measure(mesh.invented).area, static_cast<double>(invented_faces), 1e-6);
    ASSERT_NEAR(Measure(mesh.seen).volume + Measure(mesh.invented).volume, -static_cast<double>(CountSet(free)), 1e-4);
    ASSERT_LT(mesh.seen.indices.size(), seen_faces * 6);  // something was merged
  }
}

TEST(Mesh, RefusesGridsOfDifferentSizes) {
  EXPECT_THROW(BuildMesh(Mask{{2, 2, 2}}, Mask{{2, 2, 3}}, Unit({2, 2, 2})), std::invalid_argument);
  EXPECT_THROW(BuildMesh(Mask{{2, 2, 2}}, Mask{{2, 2, 2}}, Unit({3, 2, 2})), std::invalid_argument);
}

std::uint32_t Word(const std::string& t_bytes, std::size_t t_at) {
  std::uint32_t word = 0;
  for (std::size_t byte = 0; byte < 4; ++byte) {
    word |= static_cast<std::uint32_t>(static_cast<unsigned char>(t_bytes.at(t_at + byte))) << (8 * byte);
  }
  return word;
}

/** @brief A .glb taken apart by the rules of the format, without the writer's help. */
struct Glb {
  nlohmann::json json;
  std::string binary;

  explicit Glb(const std::string& t_bytes) {
    EXPECT_EQ(t_bytes.substr(0, 4), "glTF");
    EXPECT_EQ(Word(t_bytes, 4), 2U);
    EXPECT_EQ(Word(t_bytes, 8), t_bytes.size());
    const std::uint32_t json_size = Word(t_bytes, 12);
    EXPECT_EQ(json_size % 4, 0U);
    EXPECT_EQ(Word(t_bytes, 16), 0x4E4F534AU);
    json = nlohmann::json::parse(t_bytes.substr(20, json_size));
    const std::size_t next = 20U + json_size;
    const std::uint32_t binary_size = Word(t_bytes, next);
    EXPECT_EQ(binary_size % 4, 0U);
    EXPECT_EQ(Word(t_bytes, next + 4), 0x004E4942U);
    binary = t_bytes.substr(next + 8);
    EXPECT_EQ(binary.size(), binary_size);
    EXPECT_EQ(json.at("buffers").at(0).at("byteLength"), binary_size);
  }

  /** @brief The mesh the node of this name shows, checked against its declared bounds. */
  [[nodiscard]] TriangleMesh Named(const std::string& t_name) const {
    TriangleMesh mesh;
    for (const auto& number : json.at("scenes").at(json.at("scene").get<std::size_t>()).at("nodes")) {
      const auto& node = json.at("nodes").at(number.get<std::size_t>());
      if (node.at("name") != t_name) {
        continue;
      }
      const auto& shown = json.at("meshes").at(node.at("mesh").get<std::size_t>());
      EXPECT_EQ(shown.at("name"), t_name);
      const auto& primitive = shown.at("primitives").at(0);
      EXPECT_EQ(primitive.value("mode", 4), 4);
      const auto& positions = json.at("accessors").at(primitive.at("attributes").at("POSITION").get<std::size_t>());
      EXPECT_EQ(positions.at("componentType"), 5126);
      EXPECT_EQ(positions.at("type"), "VEC3");
      const auto& indices = json.at("accessors").at(primitive.at("indices").get<std::size_t>());
      EXPECT_EQ(indices.at("componentType"), 5125);
      EXPECT_EQ(indices.at("type"), "SCALAR");

      std::array<float, 3> low{};
      std::array<float, 3> high{};
      low.fill(std::numeric_limits<float>::max());
      high.fill(std::numeric_limits<float>::lowest());
      const auto& position_view = json.at("bufferViews").at(positions.at("bufferView").get<std::size_t>());
      EXPECT_EQ(position_view.at("target"), 34962);
      EXPECT_EQ(position_view.at("byteLength"), positions.at("count").get<std::size_t>() * 12);
      std::size_t byte = position_view.at("byteOffset");
      for (std::size_t vertex = 0; vertex < positions.at("count"); ++vertex) {
        std::array<float, 3> point{};
        for (std::size_t axis = 0; axis < 3; ++axis, byte += 4) {
          point.at(axis) = std::bit_cast<float>(Word(binary, byte));
          low.at(axis) = std::min(low.at(axis), point.at(axis));
          high.at(axis) = std::max(high.at(axis), point.at(axis));
        }
        mesh.vertices.push_back(point);
      }
      EXPECT_EQ((positions.at("min").get<std::array<float, 3>>()), low);
      EXPECT_EQ((positions.at("max").get<std::array<float, 3>>()), high);

      const auto& index_view = json.at("bufferViews").at(indices.at("bufferView").get<std::size_t>());
      EXPECT_EQ(index_view.at("target"), 34963);
      EXPECT_EQ(index_view.at("byteLength"), indices.at("count").get<std::size_t>() * 4);
      byte = index_view.at("byteOffset");
      for (std::size_t index = 0; index < indices.at("count"); ++index, byte += 4) {
        mesh.indices.push_back(Word(binary, byte));
      }
    }
    return mesh;
  }
};

/** @brief A room with a seen floor of 4 by 3 at a height of 0.7, 2 high, the rest invented. */
CollisionMesh Floor() {
  const GridFrame frame{.voxel = 0.1, .first = {10, 20, 6}, .size = {4, 3, 3}};
  Mask free{frame.size};
  Fill(free, {0, 0, 1}, {4, 3, 3}, 1);
  Mask seen{frame.size};
  Fill(seen, {0, 0, 0}, {4, 3, 1}, 1);
  return BuildMesh(free, seen, frame);
}

TEST(Glb, ReadsBackWithBothPartsUnderTheirNames) {
  const Glb glb{EncodeGlb(Floor(), UpAxis::kPlusZ)};
  EXPECT_EQ(glb.json.at("asset").at("version"), "2.0");
  EXPECT_EQ(glb.json.at("meshes").size(), 2U);
  EXPECT_EQ(glb.Named("seen").indices.size(), 6U);
  EXPECT_EQ(glb.Named("seen").vertices.size(), 4U);
  EXPECT_EQ(glb.Named("invented").indices.size(), 30U);
  EXPECT_EQ(glb.Named("invented").vertices.size(), 8U);
}

TEST(Glb, TurnsTheSplatSoThatYIsUpAndNothingIsMirrored) {
  const CollisionMesh mesh = Floor();
  const TriangleMesh floor = Glb{EncodeGlb(mesh, UpAxis::kPlusZ)}.Named("seen");
  for (std::size_t at = 0; at < floor.vertices.size(); ++at) {
    const std::array<float, 3> before = mesh.seen.vertices.at(at);
    EXPECT_EQ(floor.vertices.at(at), (std::array<float, 3>{before[0], before[2], -before[1]}));
    EXPECT_FLOAT_EQ(floor.vertices.at(at)[1], 0.7F);
  }
  for (const UpAxis up_axis : {UpAxis::kPlusZ, UpAxis::kPlusY, UpAxis::kMinusY}) {
    const Glb glb{EncodeGlb(mesh, up_axis)};
    const double volume = Measure(glb.Named("seen")).volume + Measure(glb.Named("invented")).volume;
    EXPECT_NEAR(volume, -4 * 3 * 2 * 0.001, 1e-6);
  }
}

TEST(Glb, KeepsOrTurnsOverASplatWithYUpOrDown) {
  const CollisionMesh mesh = Floor();
  const std::array<float, 3> before = mesh.seen.vertices.at(0);
  EXPECT_EQ(Glb{EncodeGlb(mesh, UpAxis::kPlusY)}.Named("seen").vertices.at(0), before);
  EXPECT_EQ(Glb{EncodeGlb(mesh, UpAxis::kMinusY)}.Named("seen").vertices.at(0),
            (std::array<float, 3>{before[0], -before[1], -before[2]}));
}

TEST(Glb, LeavesOutAPartWithoutTriangles) {
  const Glb glb{EncodeGlb(FreeCuboid(Unit({6, 5, 4})), UpAxis::kPlusZ)};
  EXPECT_EQ(glb.json.at("meshes").size(), 1U);
  EXPECT_EQ(glb.Named("seen").indices.size(), kCuboid);
  EXPECT_THROW(EncodeGlb({}, UpAxis::kPlusZ), std::invalid_argument);
}

TEST(Glb, SaysWhenItCannotWrite) {
  EXPECT_THROW(WriteGlb(std::filesystem::path{"/nowhere/at/all.glb"}, Floor(), UpAxis::kPlusZ), std::runtime_error);
}

}  // namespace

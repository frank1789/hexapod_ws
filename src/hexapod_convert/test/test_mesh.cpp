/**
 * @file test_mesh.cpp
 * @brief The solid a mesh encloses, and the meshes that enclose none.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <utility>

#include "hexapod_convert/mesh.h"
#include "hexapod_convert/mesh_loader.h"
#include "shapes.h"

namespace {

using hexapod::convert::LoadMesh;
using hexapod::convert::MassProperties;
using hexapod::convert::SolidOf;
using hexapod::convert::TriangleMesh;
using hexapod::convert::UnmatchedEdges;
using hexapod::convert::Volume;
using hexapod::convert::Welded;
using hexapod::convert::testing::Box;

constexpr double kAluminium{2700.0};
constexpr double kTight{1e-9};
constexpr std::uint32_t kNoSuchPoint{99};

/** @brief The same surface with three points of its own for every triangle, as exporters write it. */
TriangleMesh Unshared(const TriangleMesh& t_mesh) {
  TriangleMesh loose;
  for (const auto& triangle : t_mesh.triangles) {
    const auto first = static_cast<std::uint32_t>(loose.points.size());
    for (const std::uint32_t index : triangle) {
      loose.points.push_back(t_mesh.points[index]);
    }
    loose.triangles.push_back({first, first + 1, first + 2});
  }
  return loose;
}

TEST(Mesh, ABoxWeighsItsVolumeTimesItsDensity) {
  const Eigen::Vector3d size{0.1, 0.2, 0.3};
  const Eigen::Vector3d corner{1.0, -2.0, 0.5};

  const MassProperties solid = SolidOf(Box(size, corner), kAluminium);

  const double mass = kAluminium * 0.006;
  EXPECT_NEAR(solid.mass, mass, kTight);
  EXPECT_TRUE(solid.centre.isApprox(corner + (size / 2.0), kTight));
  // A box of sides a, b, c: m (b² + c²) / 12 about the axis along a, about its own centre
  // however far from the origin it lies.
  EXPECT_NEAR(solid.inertia(0, 0), mass * (0.04 + 0.09) / 12.0, kTight);
  EXPECT_NEAR(solid.inertia(1, 1), mass * (0.01 + 0.09) / 12.0, kTight);
  EXPECT_NEAR(solid.inertia(2, 2), mass * (0.01 + 0.04) / 12.0, kTight);
  EXPECT_NEAR(solid.inertia(0, 1), 0.0, kTight);
  EXPECT_NEAR(solid.inertia(0, 2), 0.0, kTight);
  EXPECT_NEAR(solid.inertia(1, 2), 0.0, kTight);
}

TEST(Mesh, PointsRepeatedByTheExporterAreWelded) {
  const TriangleMesh loose = Unshared(Box({1.0, 1.0, 1.0}));
  ASSERT_EQ(loose.points.size(), 36U);
  EXPECT_NE(UnmatchedEdges(loose), 0U);

  const TriangleMesh welded = Welded(loose);

  EXPECT_EQ(welded.points.size(), 8U);
  EXPECT_EQ(UnmatchedEdges(welded), 0U);
  EXPECT_NEAR(Volume(welded), 1.0, kTight);
  EXPECT_NEAR(SolidOf(loose, 1.0).mass, 1.0, kTight);
}

TEST(Mesh, TwoSeparateSolidsAddUp) {
  TriangleMesh pair = Box({1.0, 1.0, 1.0});
  const TriangleMesh other = Box({1.0, 1.0, 1.0}, {3.0, 0.0, 0.0});
  const auto offset = static_cast<std::uint32_t>(pair.points.size());
  pair.points.insert(pair.points.end(), other.points.begin(), other.points.end());
  for (const auto& triangle : other.triangles) {
    pair.triangles.push_back({triangle[0] + offset, triangle[1] + offset, triangle[2] + offset});
  }

  const MassProperties solid = SolidOf(pair, 1.0);

  EXPECT_NEAR(solid.mass, 2.0, kTight);
  EXPECT_TRUE(solid.centre.isApprox(Eigen::Vector3d{2.0, 0.5, 0.5}, kTight));
}

TEST(Mesh, AnOpenSurfaceHasNoVolumeToSpeakOf) {
  TriangleMesh open = Box({1.0, 1.0, 1.0});
  open.triangles.pop_back();
  EXPECT_EQ(UnmatchedEdges(open), 3U);
  EXPECT_THROW(std::ignore = SolidOf(open, kAluminium), std::runtime_error);
}

TEST(Mesh, AnInsideOutSurfaceIsRefused) {
  TriangleMesh inverted = Box({1.0, 1.0, 1.0});
  for (auto& triangle : inverted.triangles) {
    std::swap(triangle[1], triangle[2]);
  }
  EXPECT_THROW(std::ignore = SolidOf(inverted, kAluminium), std::runtime_error);
}

TEST(Mesh, ADensityThatIsNotPositiveIsRefused) {
  EXPECT_THROW(std::ignore = SolidOf(Box({1.0, 1.0, 1.0}), 0.0), std::invalid_argument);
}

TEST(Mesh, ATriangleNamingAMissingPointIsRefused) {
  TriangleMesh broken = Box({1.0, 1.0, 1.0});
  broken.triangles.front()[0] = kNoSuchPoint;
  EXPECT_THROW(std::ignore = Welded(broken), std::runtime_error);
}

class MeshFile : public ::testing::Test {
 protected:
  void SetUp() override {
    directory_ = std::filesystem::temp_directory_path() /
                 ("hexapod_convert_" + std::to_string(::testing::UnitTest::GetInstance()->random_seed()) + "_" +
                  ::testing::UnitTest::GetInstance()->current_test_info()->name());
    std::filesystem::create_directories(directory_);
  }
  void TearDown() override { std::filesystem::remove_all(directory_); }

  /** @brief Writes a box as a Wavefront file, one quad a face. */
  [[nodiscard]] std::filesystem::path WriteBox(const Eigen::Vector3d& t_size) const {
    const std::filesystem::path file = directory_ / "box.obj";
    std::ofstream stream{file};
    for (const Eigen::Vector3d& point : Box(t_size).points) {
      stream << "v " << point.x() << ' ' << point.y() << ' ' << point.z() << '\n';
    }
    stream << "f 1 3 4 2\nf 5 6 8 7\nf 1 2 6 5\nf 3 7 8 4\nf 1 5 7 3\nf 2 4 8 6\n";
    return file;
  }

  [[nodiscard]] const std::filesystem::path& directory() const noexcept { return directory_; }

 private:
  std::filesystem::path directory_;
};

TEST_F(MeshFile, AFileIsReadTriangulatedAndScaled) {
  const std::filesystem::path file = WriteBox({1.0, 2.0, 3.0});

  EXPECT_NEAR(SolidOf(LoadMesh(file), 1.0).mass, 6.0, kTight);
  // The scale of a URDF <mesh> multiplies each axis.
  EXPECT_NEAR(SolidOf(LoadMesh(file, {0.1, 0.1, 0.1}), 1.0).mass, 0.006, kTight);
}

TEST_F(MeshFile, AMirroringScaleDoesNotTurnTheSolidInsideOut) {
  const MassProperties solid = SolidOf(LoadMesh(WriteBox({1.0, 2.0, 3.0}), {1.0, -1.0, 1.0}), 1.0);
  EXPECT_NEAR(solid.mass, 6.0, kTight);
  EXPECT_NEAR(solid.centre.y(), -1.0, kTight);
}

TEST_F(MeshFile, AMissingFileIsAnError) {
  EXPECT_THROW(std::ignore = LoadMesh(directory() / "absent.dae"), std::runtime_error);
}

}  // namespace

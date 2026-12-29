/**
 * @file test_full_pass.cpp
 * @brief Whole scenes, from Gaussians to the mesh, and the program around them.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "hexapod_voxel/command_line.h"
#include "hexapod_voxel/full_pass.h"
#include "scene.h"

namespace {

using hexapod::voxel::Cell;
using hexapod::voxel::CollisionMesh;
using hexapod::voxel::Command;
using hexapod::voxel::FullPassResult;
using hexapod::voxel::FullPassSettings;
using hexapod::voxel::Mask;
using hexapod::voxel::ParseCommand;
using hexapod::voxel::RunFullPass;
using hexapod::voxel::RunVoxelise;
using hexapod::voxel::UpAxis;
using hexapod::voxel::Vector3;
using hexapod::voxel::test::ClosedRoom;
using hexapod::voxel::test::Fill;
using hexapod::voxel::test::kDoorHeight;
using hexapod::voxel::test::kFirstRoom;
using hexapod::voxel::test::kSecondRoom;
using hexapod::voxel::test::Measure;
using hexapod::voxel::test::PlyOf;
using hexapod::voxel::test::SplatOf;
using hexapod::voxel::test::TwoRooms;

constexpr double kVoxel{0.05};
constexpr double kFace{kVoxel * kVoxel};
constexpr Cell kFirst{-7, 3, -2};

/** @brief The middle of a cell of a scene, in metres. */
Vector3 Middle(const Cell& t_cell) {
  return {(kFirst[0] + t_cell[0] + 0.5) * kVoxel, (kFirst[1] + t_cell[1] + 0.5) * kVoxel,
          (kFirst[2] + t_cell[2] + 0.5) * kVoxel};
}

/** @brief A capsule 5 voxels wide and high that starts in the first room. */
FullPassSettings Settings() {
  FullPassSettings settings;
  settings.voxel = kVoxel;
  settings.seed = Middle({5, 5, 4});
  settings.capsule_radius = 0.1;
  settings.capsule_height = 0.2;
  return settings;
}

FullPassResult Pass(const Mask& t_scene, const FullPassSettings& t_settings) {
  return RunFullPass(SplatOf(t_scene, kFirst, kVoxel), t_settings, {});
}

TEST(FullPass, AClosedRoomComesOutAsItWent) {
  const Mask scene = ClosedRoom({14, 13, 10});
  const FullPassResult result = Pass(scene, Settings());
  EXPECT_EQ(result.frame.first, kFirst);
  EXPECT_EQ(result.frame.size, scene.size());
  EXPECT_EQ(result.seen.values(), scene.values());
  EXPECT_EQ(CountSet(result.free), kFirstRoom);
  EXPECT_EQ(result.mesh.seen.indices.size(), 36U);
  EXPECT_TRUE(result.mesh.invented.indices.empty());
}

TEST(FullPass, ANarrowDoorwayIsClosedByFacesMarkedInvented) {
  const FullPassResult result = Pass(TwoRooms(4), Settings());
  EXPECT_EQ(CountSet(result.free), kFirstRoom);
  EXPECT_EQ(result.mesh.invented.indices.size(), 6U);
  EXPECT_NEAR(Measure(result.mesh.invented).area, 4 * kDoorHeight * kFace, 1e-6);
  const auto wall = static_cast<float>((kFirst[0] + 13) * kVoxel);
  for (const auto& vertex : result.mesh.invented.vertices) {
    EXPECT_FLOAT_EQ(vertex[0], wall);
  }
}

TEST(FullPass, AWideDoorwayStaysOpenAndNothingIsInvented) {
  const FullPassResult result = Pass(TwoRooms(5), Settings());
  EXPECT_EQ(CountSet(result.free), kFirstRoom + kSecondRoom + (5U * kDoorHeight));
  EXPECT_TRUE(result.mesh.invented.indices.empty());
}

TEST(FullPass, APinHoleInAWallIsClosedAndMarked) {
  Mask scene = ClosedRoom({14, 13, 10});
  scene.At({0, 5, 5}) = 0;
  const FullPassResult result = Pass(scene, Settings());
  EXPECT_EQ(CountSet(result.free), kFirstRoom);
  EXPECT_NEAR(Measure(result.mesh.invented).area, kFace, 1e-7);
}

TEST(FullPass, AFloatingSpeckIsGoneUnlessTheCleanUpIsOff) {
  Mask scene = ClosedRoom({14, 13, 10});
  scene.At({9, 8, 6}) = 1;
  EXPECT_EQ(CountSet(Pass(scene, Settings()).free), kFirstRoom);
  FullPassSettings off = Settings();
  off.max_island = 0;
  EXPECT_LT(CountSet(Pass(scene, off).free), kFirstRoom);
}

TEST(FullPass, APillarIsSeenFromAllSides) {
  Mask scene = ClosedRoom({22, 21, 10});
  Fill(scene, {10, 9, 1}, {12, 11, 9}, 1);
  const FullPassResult result = Pass(scene, Settings());
  EXPECT_EQ(CountSet(result.free), (20U * 19U * 8U) - 32U);
  EXPECT_TRUE(result.mesh.invented.indices.empty());
  const double room = (2.0 * ((20 * 19) - 4)) + (2.0 * (20 + 19) * 8);
  EXPECT_NEAR(Measure(result.mesh.seen).area, (room + (4 * 2 * 8)) * kFace, 1e-5);
}

TEST(FullPass, ABoxCutsTheSceneAndTheCutIsInvented) {
  FullPassSettings settings = Settings();
  settings.box = {{.min = {kFirst[0] * kVoxel, kFirst[1] * kVoxel, kFirst[2] * kVoxel},
                   .max = {(kFirst[0] + 10) * kVoxel, (kFirst[1] + 13) * kVoxel, (kFirst[2] + 10) * kVoxel}}};
  const FullPassResult result = Pass(ClosedRoom({14, 13, 10}), settings);
  EXPECT_EQ(CountSet(result.free), 9U * 11U * 8U);
  EXPECT_NEAR(Measure(result.mesh.invented).area, 11 * 8 * kFace, 1e-6);
}

TEST(FullPass, TheExteriorIsTakenAwayAndMayNotReachTheSeed) {
  FullPassSettings settings = Settings();
  settings.exterior_thickness = 0.1;
  EXPECT_EQ(CountSet(Pass(ClosedRoom({14, 13, 10}), settings).free), kFirstRoom);

  Mask open = ClosedRoom({14, 13, 10});
  Fill(open, {0, 1, 1}, {1, 12, 9}, 0);  // a whole wall is missing
  try {
    Pass(open, settings);
    ADD_FAILURE() << "the outside reached the seed and nothing was said";
  } catch (const std::invalid_argument& error) {
    // The carve would only call the seed solid, which hides the reason.
    EXPECT_NE(std::string{error.what()}.find("from outside"), std::string::npos) << error.what();
  }
  EXPECT_NO_THROW(Pass(open, Settings()));
}

TEST(FullPass, TheHeightOfTheCapsuleStandsOnTheUpAxis) {
  // The doorway is 7 wide along y and 6 high along z, the capsule 5 wide and 7 high.
  FullPassSettings settings = Settings();
  settings.capsule_height = 0.3;
  EXPECT_EQ(CountSet(Pass(TwoRooms(7), settings).free), kFirstRoom);
  settings.up = UpAxis::kPlusY;
  EXPECT_GT(CountSet(Pass(TwoRooms(7), settings).free), kFirstRoom);
}

TEST(FullPass, ASeedThatCannotBeIsAnError) {
  const Mask scene = ClosedRoom({14, 13, 10});
  for (const Cell& cell : {Cell{0, 5, 4}, Cell{1, 5, 4}, Cell{50, 5, 4}}) {
    FullPassSettings settings = Settings();
    settings.seed = Middle(cell);
    EXPECT_THROW(Pass(scene, settings), std::invalid_argument) << cell[0];
  }
}

TEST(FullPass, AMapWithNothingSolidIsAnErrorAndNotAFreeSpace) {
  FullPassSettings beside = Settings();
  beside.box = {{.min = {5.0, 5.0, 5.0}, .max = {6.0, 6.0, 6.0}}};
  beside.seed = {5.5, 5.5, 5.5};
  EXPECT_THROW(Pass(ClosedRoom({14, 13, 10}), beside), std::invalid_argument);
}

TEST(FullPass, TellsAboutEveryStep) {
  std::vector<std::string> steps;
  RunFullPass(SplatOf(ClosedRoom({14, 13, 10}), kFirst, kVoxel), Settings(),
              [&](std::string_view t_step, double t_seconds, const std::string& t_outcome) {
                steps.emplace_back(t_step);
                EXPECT_GE(t_seconds, 0.0);
                EXPECT_FALSE(t_outcome.empty());
              });
  EXPECT_EQ(steps, (std::vector<std::string>{"grid", "density", "threshold", "clean-up", "exterior", "carve", "mesh"}));
}

/** @brief A folder of its own for a test, removed afterwards. */
class Program : public ::testing::Test {
 public:
  Program()
      : folder_{std::filesystem::path{::testing::TempDir()} /
                ("voxel_" + std::string{::testing::UnitTest::GetInstance()->current_test_info()->name()})} {
    std::filesystem::remove_all(folder_);
    std::filesystem::create_directories(folder_);
    std::ofstream{Input(), std::ios::binary} << PlyOf(SplatOf(TwoRooms(4), kFirst, kVoxel));
  }
  ~Program() override {
    std::error_code ignored;
    std::filesystem::remove_all(folder_, ignored);
  }
  Program(const Program&) = delete;
  Program(Program&&) = delete;
  Program& operator=(const Program&) = delete;
  Program& operator=(Program&&) = delete;

  [[nodiscard]] std::string Input() const { return (folder_ / "in.ply").string(); }
  [[nodiscard]] std::string Output() const { return (folder_ / "out.glb").string(); }

  /** @brief Run with a good input and the arguments of a good run, plus these. */
  int Run(const std::vector<std::string>& t_more) {
    std::vector<std::string> arguments{Input(), Output(),           "--voxel", "0.05", "--capsule-radius",
                                       "0.1",   "--capsule-height", "0.2"};
    arguments.insert(arguments.end(), t_more.begin(), t_more.end());
    return RunOnly(arguments);
  }

  int RunOnly(const std::vector<std::string>& t_arguments) {
    out_.str("");
    error_.str("");
    const std::vector<std::string_view> views{t_arguments.begin(), t_arguments.end()};
    return RunVoxelise(views, out_, error_);
  }

  [[nodiscard]] std::string out() const { return out_.str(); }
  [[nodiscard]] std::string error() const { return error_.str(); }

 private:
  std::filesystem::path folder_;
  std::ostringstream out_;
  std::ostringstream error_;
};

const std::vector<std::string> kGoodSeed{"--seed", "-0.075,0.425,0.125"};

TEST_F(Program, WritesTheMeshAndPrintsEveryStep) {
  ASSERT_EQ(Run(kGoodSeed), 0) << error();
  std::ifstream file{Output(), std::ios::binary};
  const std::string bytes{std::istreambuf_iterator<char>{file}, {}};
  EXPECT_EQ(bytes.substr(0, 4), "glTF");
  EXPECT_NE(bytes.find("\"invented\""), std::string::npos);
  for (const std::string_view step :
       {"read", "grid", "density", "threshold", "clean-up", "exterior", "carve", "mesh", "write"}) {
    EXPECT_NE(out().find(step), std::string::npos) << step;
  }
  EXPECT_TRUE(error().empty());
}

TEST_F(Program, AFailedRunSaysWhyAndLeavesTheOutputAlone) {
  std::ofstream{Output()} << "older";
  EXPECT_EQ(Run({"--seed", "-0.325,0.425,0.125"}), 1);  // in the wall
  EXPECT_NE(error().find("solid"), std::string::npos) << error();
  std::ifstream file{Output()};
  EXPECT_EQ(std::string(std::istreambuf_iterator<char>{file}, {}), "older");

  EXPECT_EQ(RunOnly({Input() + ".missing", Output(), "--seed", "0,0,0"}), 1);
  EXPECT_NE(error().find("in.ply.missing"), std::string::npos) << error();
}

TEST_F(Program, DoesNotWriteOverItsInput) {
  EXPECT_EQ(RunOnly({Input(), Input(), "--voxel", "0.05", "--capsule-radius", "0.1", "--capsule-height", "0.2",
                     kGoodSeed[0], kGoodSeed[1]}),
            1);
  std::ifstream file{Input(), std::ios::binary};
  EXPECT_EQ(std::string(std::istreambuf_iterator<char>{file}, {}).substr(0, 3), "ply");
}

TEST_F(Program, WrongArgumentsAreNotAFailedStep) {
  EXPECT_EQ(RunOnly({}), 2);
  EXPECT_NE(error().find("usage"), std::string::npos);
  EXPECT_EQ(Run({}), 2);
  EXPECT_NE(error().find("--seed"), std::string::npos);
  EXPECT_EQ(RunOnly({"--help"}), 0);
  EXPECT_NE(out().find("--capsule-radius"), std::string::npos);
}

TEST(CommandLine, TakesEveryOption) {
  const std::vector<std::string_view> arguments{"in.ply",
                                                "--voxel",
                                                "0.1",
                                                "--seed",
                                                "1,-2,3.5",
                                                "--capsule-radius",
                                                "0.3",
                                                "--capsule-height",
                                                "0.4",
                                                "--up",
                                                "-y",
                                                "--box",
                                                "-1,-2,-3,4,5,6",
                                                "--cutoff",
                                                "2.5",
                                                "--min-opacity",
                                                "0.02",
                                                "--opacity-threshold",
                                                "0.3",
                                                "--max-island",
                                                "20",
                                                "--max-hole",
                                                "30",
                                                "--exterior-thickness",
                                                "1.6",
                                                "--max-voxels",
                                                "1000",
                                                "out.glb"};
  const Command command = ParseCommand(arguments);
  EXPECT_EQ(command.input, "in.ply");
  EXPECT_EQ(command.output, "out.glb");
  const FullPassSettings& settings = command.settings;
  EXPECT_EQ(settings.voxel, 0.1);
  EXPECT_EQ(settings.seed, (Vector3{1.0, -2.0, 3.5}));
  EXPECT_EQ(settings.capsule_radius, 0.3);
  EXPECT_EQ(settings.capsule_height, 0.4);
  EXPECT_EQ(settings.up, UpAxis::kMinusY);
  ASSERT_TRUE(settings.box.has_value());
  EXPECT_EQ(settings.box->min, (Vector3{-1.0, -2.0, -3.0}));
  EXPECT_EQ(settings.box->max, (Vector3{4.0, 5.0, 6.0}));
  EXPECT_EQ(settings.density.cutoff, 2.5);
  EXPECT_EQ(settings.density.min_opacity, 0.02);
  EXPECT_EQ(settings.opacity_threshold, 0.3);
  EXPECT_EQ(settings.max_island, 20U);
  EXPECT_EQ(settings.max_hole, 30U);
  EXPECT_EQ(settings.exterior_thickness, 1.6);
  EXPECT_EQ(settings.max_voxels, 1000U);
}

TEST(CommandLine, DefaultsToTheHexapod) {
  const std::vector<std::string_view> arguments{"in.ply", "out.glb", "--seed", "0,0,0"};
  const FullPassSettings settings = ParseCommand(arguments).settings;
  EXPECT_EQ(settings.voxel, 0.02);
  EXPECT_EQ(settings.capsule_radius, 0.24);
  EXPECT_EQ(settings.capsule_height, 0.25);
  EXPECT_EQ(settings.up, UpAxis::kPlusZ);
  EXPECT_EQ(settings.opacity_threshold, 0.1);
}

TEST(CommandLine, RefusesWhatItDoesNotUnderstand) {
  const auto refuses = [](std::vector<std::string_view> t_more) {
    std::vector<std::string_view> arguments{"in.ply", "out.glb", "--seed", "0,0,0"};
    arguments.insert(arguments.end(), t_more.begin(), t_more.end());
    try {
      ParseCommand(arguments);
    } catch (const std::invalid_argument&) {
      return true;
    }
    return false;
  };
  EXPECT_FALSE(refuses({}));
  EXPECT_TRUE(refuses({"third"}));
  EXPECT_TRUE(refuses({"--unknown", "1"}));
  EXPECT_TRUE(refuses({"--voxel"}));
  EXPECT_TRUE(refuses({"--voxel", "2cm"}));
  EXPECT_TRUE(refuses({"--voxel", ""}));
  EXPECT_TRUE(refuses({"--voxel", "nan"}));
  EXPECT_TRUE(refuses({"--voxel", "inf"}));
  EXPECT_TRUE(refuses({"--voxel", "0.1", "--voxel", "0.2"}));
  EXPECT_TRUE(refuses({"--seed", "1,2,3"}));  // a second one
  EXPECT_TRUE(refuses({"--up", "x"}));
  EXPECT_TRUE(refuses({"--box", "1,2,3"}));
  EXPECT_TRUE(refuses({"--box", "1,2,3,4,5,6,7"}));
  EXPECT_TRUE(refuses({"--box", "1,2,3,4,5,"}));
  EXPECT_TRUE(refuses({"--max-island", "-1"}));
  EXPECT_TRUE(refuses({"--max-island", "1.5"}));
}

}  // namespace

/**
 * @file test_usda_text.cpp
 * @brief Numbers, strings, names and nesting of a USD text layer.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <limits>
#include <numbers>
#include <stdexcept>
#include <string>

#include "hexapod_convert/usda_text.h"

namespace {

namespace usda = hexapod::convert::usda;

constexpr double kTenth{0.1};
constexpr double kNoise{1e-17};
constexpr double kSmall{3e-5};
constexpr double kWhole{2.0};
constexpr double kQuarterTurn{std::numbers::pi / kWhole};

TEST(UsdaNumbers, AreTheShortestThatReadBackTheSame) {
  EXPECT_EQ(usda::Real(kTenth), "0.1");
  EXPECT_EQ(usda::Real(-kTenth), "-0.1");
  EXPECT_EQ(usda::Real(kWhole), "2");
  EXPECT_EQ(usda::Real(kSmall), "3e-05");
}

TEST(UsdaNumbers, ASingleIsWrittenFromTheFloatAndNotFromItsWidening) {
  // 0.1f widened to double prints as 0.10000000149011612.
  EXPECT_EQ(usda::Single(kTenth), "0.1");
  EXPECT_EQ(usda::Single(std::numbers::pi), "3.1415927");
}

TEST(UsdaNumbers, RoundingNoiseAndMinusZeroAreZero) {
  EXPECT_EQ(usda::Real(kNoise), "0");
  EXPECT_EQ(usda::Real(-kNoise), "0");
  EXPECT_EQ(usda::Real(-0.0), "0");
  EXPECT_EQ(usda::Single(kNoise), "0");
}

TEST(UsdaNumbers, InfinityIsSpelledAsUsdReadsIt) {
  EXPECT_EQ(usda::Real(std::numeric_limits<double>::infinity()), "inf");
  EXPECT_EQ(usda::Real(-std::numeric_limits<double>::infinity()), "-inf");
}

TEST(UsdaQuaternion, PutsTheRealPartFirst) {
  // A quarter turn about z: Eigen holds it as (x, y, z, w) = (0, 0, 0.707, 0.707).
  const Eigen::Quaterniond turn{Eigen::AngleAxisd{kQuarterTurn, Eigen::Vector3d::UnitZ()}};
  EXPECT_EQ(usda::Quaternion(turn), "(0.70710677, 0, 0, 0.70710677)");
  EXPECT_EQ(usda::Quaternion(Eigen::Quaterniond::Identity()), "(1, 0, 0, 0)");
}

TEST(UsdaQuaternion, OfTheTwoThatMeanOneRotationWritesThePositiveOne) {
  const Eigen::Quaterniond turn{Eigen::AngleAxisd{1.0, Eigen::Vector3d::UnitX()}};
  Eigen::Quaterniond same = turn;
  same.coeffs() = -same.coeffs();
  EXPECT_EQ(usda::Quaternion(turn), usda::Quaternion(same));
}

TEST(UsdaStrings, EscapeWhatWouldEndThem) {
  EXPECT_EQ(usda::Quoted("plain"), "\"plain\"");
  EXPECT_EQ(usda::Quoted("a \"b\" \\ c\n"), "\"a \\\"b\\\" \\\\ c\\n\"");
}

TEST(UsdaNames, KeepLegalNamesAndReplaceEveryOtherByte) {
  EXPECT_EQ(usda::PrimName("L_front_coxa_jnt"), "L_front_coxa_jnt");
  EXPECT_EQ(usda::PrimName("L_back_tibia.000"), "L_back_tibia_000");
  EXPECT_EQ(usda::PrimName("left leg-1"), "left_leg_1");
  EXPECT_EQ(usda::PrimName("3dof"), "_3dof");
  EXPECT_EQ(usda::PrimName(""), "_");
}

TEST(UsdaNames, DifferAmongSiblings) {
  usda::SiblingNames names;
  EXPECT_EQ(names.Take("foot"), "foot");
  EXPECT_EQ(names.Take("foot"), "foot_1");
  EXPECT_EQ(names.Take("foot.1"), "foot_1_1");
  EXPECT_EQ(names.Take("foot"), "foot_2");
}

TEST(UsdaLayer, NestsPrimsWithTheirMetadata) {
  usda::Layer layer{{"upAxis = \"Z\""}};
  layer.Open("def", "Xform", "robot", {"kind = \"component\""});
  layer.Open("def", "Scope", "Physics");
  layer.Line("float physics:mass = 1");
  layer.Close();
  layer.Close();
  EXPECT_EQ(layer.Text(),
            "#usda 1.0\n"
            "(\n"
            "    upAxis = \"Z\"\n"
            ")\n"
            "\n"
            "def Xform \"robot\" (\n"
            "    kind = \"component\"\n"
            ")\n"
            "{\n"
            "\n"
            "    def Scope \"Physics\"\n"
            "    {\n"
            "        float physics:mass = 1\n"
            "    }\n"
            "}\n");
}

TEST(UsdaLayer, WrapsAnArray) {
  usda::Layer layer{{}};
  layer.Open("def", "Mesh", "mesh");
  layer.Array("int[] faceVertexCounts", {"3", "3", "3"}, 2);
  layer.Close();
  EXPECT_NE(layer.Text().find("    int[] faceVertexCounts = [\n        3, 3,\n        3,\n    ]\n"), std::string::npos)
      << layer.Text();
}

TEST(UsdaLayer, RefusesBracesThatDoNotMatch) {
  usda::Layer layer{{}};
  EXPECT_THROW(layer.Close(), std::logic_error);
  layer.Open("def", "Xform", "open");
  EXPECT_THROW(static_cast<void>(layer.Text()), std::logic_error);
}

}  // namespace

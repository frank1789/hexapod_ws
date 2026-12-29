/**
 * @file test_splat_ply.cpp
 * @brief What the reader takes from a splat, and every way a file can be wrong.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "hexapod_voxel/splat_ply.h"
#include "scene.h"

namespace {

using hexapod::voxel::Gaussian;
using hexapod::voxel::ReadSplat;
using hexapod::voxel::test::PlyOf;

const Gaussian kOne{.centre = {1.5F, -2.0F, 0.25F},
                    .scale = {0.1F, 0.2F, 0.3F},
                    .rotation = {0.5F, 0.5F, -0.5F, 0.5F},
                    .opacity = 0.8F};
const Gaussian kOther{
    .centre = {3.0F, 4.0F, 5.0F}, .scale = {0.4F, 0.5F, 0.6F}, .rotation = {1.0F, 0.0F, 0.0F, 0.0F}, .opacity = 0.1F};

std::vector<Gaussian> Read(const std::string& t_bytes) {
  std::istringstream input{t_bytes};
  return ReadSplat(input);
}

/** @brief The complaint about a file, or nothing if it was read. */
std::string Complaint(const std::string& t_bytes) {
  try {
    Read(t_bytes);
  } catch (const std::runtime_error& error) {
    return error.what();
  }
  return {};
}

bool Names(const std::string& t_complaint, std::string_view t_word) {
  return t_complaint.find(t_word) != std::string::npos;
}

std::string Replaced(std::string t_text, std::string_view t_old, std::string_view t_new) {
  const std::size_t place = t_text.find(t_old);
  if (place == std::string::npos) {
    throw std::logic_error("the test replaces something that is not there");
  }
  return t_text.replace(place, t_old.size(), t_new);
}

TEST(SplatPly, ReadsEveryFieldAndUndoesItsEncoding) {
  const auto splat = Read(PlyOf({kOne, kOther}));
  ASSERT_EQ(splat.size(), 2U);
  for (std::size_t axis = 0; axis < 3; ++axis) {
    EXPECT_FLOAT_EQ(splat[0].centre.at(axis), kOne.centre.at(axis));
    EXPECT_NEAR(splat[0].scale.at(axis), kOne.scale.at(axis), 1e-6);
    EXPECT_FLOAT_EQ(splat[1].centre.at(axis), kOther.centre.at(axis));
  }
  for (std::size_t part = 0; part < 4; ++part) {
    EXPECT_FLOAT_EQ(splat[0].rotation.at(part), kOne.rotation.at(part));
  }
  EXPECT_NEAR(splat[0].opacity, 0.8, 1e-6);
  EXPECT_NEAR(splat[1].opacity, 0.1, 1e-6);
}

TEST(SplatPly, MakesTheRotationAUnitQuaternion) {
  Gaussian longer = kOne;
  longer.rotation = {0.0F, 0.0F, 3.0F, 4.0F};
  const auto splat = Read(PlyOf({longer}));
  EXPECT_FLOAT_EQ(splat.at(0).rotation[2], 0.6F);
  EXPECT_FLOAT_EQ(splat.at(0).rotation[3], 0.8F);
}

TEST(SplatPly, FindsThePropertiesByNameAndSkipsOthersOfAnySize) {
  // One byte before every other property moves all of them.
  std::string bytes =
      Replaced(PlyOf({kOne}), "property float x\n", "comment moved\nproperty uchar tag\nproperty float x\n");
  bytes.insert(bytes.find("end_header\n") + std::string_view{"end_header\n"}.size(), 1, '\xFF');
  EXPECT_FLOAT_EQ(Read(bytes).at(0).centre[0], 1.5F);
}

TEST(SplatPly, ReadsMoreThanOneBlock) {
  std::vector<Gaussian> many(20'001, kOne);
  many.back() = kOther;
  const auto splat = Read(PlyOf(many));
  ASSERT_EQ(splat.size(), many.size());
  EXPECT_FLOAT_EQ(splat[20'000].centre[0], 3.0F);
  EXPECT_FLOAT_EQ(splat[19'999].centre[0], 1.5F);
}

TEST(SplatPly, RefusesAHeaderItDoesNotKnow) {
  const std::string good = PlyOf({kOne});
  EXPECT_TRUE(Names(Complaint(""), "ply"));
  EXPECT_TRUE(Names(Complaint("PK\x03\x04 not a splat"), "ply"));
  EXPECT_TRUE(Names(Complaint(Replaced(good, "binary_little_endian", "ascii")), "ascii"));
  EXPECT_TRUE(Names(Complaint(Replaced(good, "binary_little_endian", "binary_big_endian")), "big_endian"));
  EXPECT_TRUE(Names(Complaint(Replaced(good, "format binary_little_endian 1.0\n", "")), "format"));
  EXPECT_TRUE(Names(Complaint(good.substr(0, good.find("end_header"))), "header"));
  EXPECT_TRUE(Names(Complaint(Replaced(good, "element vertex 1\n", "")), "vertex"));
  EXPECT_TRUE(Names(Complaint(Replaced(good, "element vertex", "element chunk")), "chunk"));
  EXPECT_TRUE(Names(Complaint(Replaced(good, "end_header", "element face 0\nend_header")), "face"));
  EXPECT_TRUE(Names(Complaint(Replaced(good, "end_header", "nonsense here\nend_header")), "nonsense"));
}

TEST(SplatPly, RefusesAnEndlessHeader) {
  EXPECT_TRUE(Names(Complaint("ply\n" + std::string(3'000'000, 'x')), "header"));
}

TEST(SplatPly, RefusesPropertiesThatAreMissingDoubledOrOfAnotherType) {
  const std::string good = PlyOf({kOne});
  for (const std::string_view name :
       {"x", "y", "z", "opacity", "scale_0", "scale_1", "scale_2", "rot_0", "rot_1", "rot_2", "rot_3"}) {
    const std::string line = "property float " + std::string{name} + "\n";
    EXPECT_TRUE(Names(Complaint(Replaced(good, line, "property float other\n")), name)) << name;
  }
  EXPECT_TRUE(Names(Complaint(Replaced(good, "property float nx\n", "property float x\n")), "x"));
  EXPECT_TRUE(Names(Complaint(Replaced(good, "property float opacity", "property double opacity")), "opacity"));
  EXPECT_TRUE(Names(Complaint(Replaced(good, "property float nx", "property quad nx")), "quad"));
  EXPECT_TRUE(Names(Complaint(Replaced(good, "property float nx", "property list uchar int nx")), "list"));
}

TEST(SplatPly, RefusesACountThatDoesNotMatchTheData) {
  const std::string good = PlyOf({kOne, kOther});
  EXPECT_TRUE(Names(Complaint(Replaced(good, "vertex 2", "vertex 3")), "end"));
  EXPECT_TRUE(Names(Complaint(good.substr(0, good.size() - 1)), "end"));
  EXPECT_TRUE(Names(Complaint(Replaced(good, "vertex 2", "vertex 1")), "more"));
  EXPECT_TRUE(Names(Complaint(good + '\0'), "more"));
  EXPECT_TRUE(Names(Complaint(PlyOf({})), "no Gaussian"));
  EXPECT_TRUE(Names(Complaint(Replaced(good, "vertex 2", "vertex -2")), "-2"));
  EXPECT_TRUE(Names(Complaint(Replaced(good, "vertex 2", "vertex 2x")), "2x"));
  // Must fail for want of data, not of memory.
  EXPECT_TRUE(Names(Complaint(Replaced(good, "vertex 2", "vertex 18446744073709551615")), "end"));
}

TEST(SplatPly, RefusesNumbersThatAreNotFinite) {
  const float nan = std::numeric_limits<float>::quiet_NaN();
  const float infinity = std::numeric_limits<float>::infinity();
  for (std::size_t axis = 0; axis < 3; ++axis) {
    Gaussian wrong = kOne;
    wrong.centre.at(axis) = nan;
    EXPECT_FALSE(Complaint(PlyOf({kOther, wrong})).empty()) << axis;
    wrong = kOne;
    wrong.scale.at(axis) = nan;
    EXPECT_FALSE(Complaint(PlyOf({wrong})).empty()) << axis;
  }
  Gaussian wrong = kOne;
  wrong.centre[1] = infinity;
  const std::string complaint = Complaint(PlyOf({kOther, wrong}));
  EXPECT_TRUE(Names(complaint, "Gaussian 1")) << complaint;
  EXPECT_TRUE(Names(complaint, "y")) << complaint;
  wrong = kOne;
  wrong.rotation[2] = nan;
  EXPECT_TRUE(Names(Complaint(PlyOf({wrong})), "rot_2"));
  wrong = kOne;
  wrong.opacity = 1.0F;  // its logit is infinite
  EXPECT_TRUE(Names(Complaint(PlyOf({wrong})), "opacity"));
}

TEST(SplatPly, RefusesAScaleOrARotationThatCannotBe) {
  Gaussian wrong = kOne;
  wrong.rotation = {0.0F, 0.0F, 0.0F, 0.0F};
  EXPECT_TRUE(Names(Complaint(PlyOf({wrong})), "rotation"));

  // Finite logarithms of scales that are not: exp(200) and exp(-200).
  const std::string good = PlyOf({kOne});
  const std::size_t scale_0 = good.size() - (7 * sizeof(float));
  std::string huge = good;
  huge.replace(scale_0, 4, std::string{"\x00\x00\x48\x43", 4});
  EXPECT_TRUE(Names(Complaint(huge), "scale"));
  std::string zero = good;
  zero.replace(scale_0, 4, std::string{"\x00\x00\x48\xC3", 4});
  EXPECT_TRUE(Names(Complaint(zero), "scale"));
}

TEST(SplatPly, RefusesAFileThatIsNotThere) {
  EXPECT_THROW(ReadSplat(std::filesystem::path{"/nowhere/at/all.ply"}), std::runtime_error);
}

}  // namespace

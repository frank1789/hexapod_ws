/**
 * @file test_depth_alignment.cpp
 * @brief The depth picture laid over the colour one, checked against places worked out by hand.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include "hexapod_perception/depth_alignment.h"
#include "hexapod_perception/depth_preview.h"

namespace {

using hexapod::perception::Bgr;
using hexapod::perception::Decimate;
using hexapod::perception::DepthAlignment;
using hexapod::perception::kNoPlaceColour;
using hexapod::perception::LensExtrinsics;
using hexapod::perception::LensIntrinsics;
using hexapod::perception::PictureView;
using hexapod::perception::PreviewShape;
using hexapod::perception::ReadExtrinsics;
using hexapod::perception::ReadIntrinsics;

constexpr unsigned kLowByte{0xFFU};
constexpr unsigned kBitsInByte{8U};

/** @brief A depth picture to fill by hand and to read by row and column. */
struct Depth {
  std::size_t width{};
  std::size_t height{};
  std::vector<std::uint8_t> bytes;

  Depth(const std::size_t t_width, const std::size_t t_height, const std::uint16_t t_millimetres = 0)
      : width{t_width}, height{t_height}, bytes(t_width * t_height * 2) {
    for (std::size_t row = 0; row < height; ++row) {
      for (std::size_t column = 0; column < width; ++column) {
        Set(column, row, t_millimetres);
      }
    }
  }

  void Set(const std::size_t t_column, const std::size_t t_row, const std::uint16_t t_millimetres) {
    bytes.at((t_row * width + t_column) * 2) = static_cast<std::uint8_t>(t_millimetres & kLowByte);
    bytes.at((t_row * width + t_column) * 2 + 1) = static_cast<std::uint8_t>(t_millimetres >> kBitsInByte);
  }

  [[nodiscard]] std::uint16_t At(const std::size_t t_column, const std::size_t t_row) const {
    return static_cast<std::uint16_t>(bytes.at((t_row * width + t_column) * 2) |
                                      (bytes.at((t_row * width + t_column) * 2 + 1) << kBitsInByte));
  }

  [[nodiscard]] PictureView View() const {
    return {
        .width = width, .height = height, .step = width * 2, .encoding = "16UC1", .big_endian = false, .data = bytes};
  }

  /** @brief How many pixels hold this distance. */
  [[nodiscard]] std::size_t Count(const std::uint16_t t_millimetres) const {
    std::size_t count = 0;
    for (std::size_t row = 0; row < height; ++row) {
      for (std::size_t column = 0; column < width; ++column) {
        count += At(column, row) == t_millimetres ? 1U : 0U;
      }
    }
    return count;
  }
};

/** @brief A lens of 100 by 60 pixels that looks straight ahead at pixel 50, 30. */
constexpr LensIntrinsics kLens{
    .width = 100, .height = 60, .fx = 100.0F, .fy = 100.0F, .ppx = 50.0F, .ppy = 30.0F, .distortion = {}};
constexpr LensExtrinsics kSamePlace{.rotation = {1, 0, 0, 0, 1, 0, 0, 0, 1}, .translation = {}};
constexpr std::array<double, 9> kNoRotation{1, 0, 0, 0, 1, 0, 0, 0, 1};
constexpr std::array<double, 9> kMatrix{100, 0, 50, 0, 100, 30, 0, 0, 1};
constexpr std::array<double, 3> kNowhere{};

Depth Aligned(const Depth& t_depth, const LensIntrinsics& t_from, const LensIntrinsics& t_to,
              const LensExtrinsics& t_extrinsics, const std::size_t t_decimation = 1) {
  DepthAlignment alignment{t_from, t_to, t_extrinsics, t_decimation};
  Depth out{0, 0};
  const PreviewShape shape = alignment.Align(t_depth.View(), out.bytes);
  EXPECT_EQ(shape.step, shape.width * 2);
  EXPECT_EQ(out.bytes.size(), shape.step * shape.height);
  out.width = shape.width;
  out.height = shape.height;
  return out;
}

/** @brief The left- and topmost pixel with data. The whole rectangle counts; this is its first corner. */
std::array<std::size_t, 2> FirstWithData(const Depth& t_depth) {
  for (std::size_t row = 0; row < t_depth.height; ++row) {
    for (std::size_t column = 0; column < t_depth.width; ++column) {
      if (t_depth.At(column, row) != 0) {
        return {column, row};
      }
    }
  }
  ADD_FAILURE() << "no pixel has data";
  return {};
}

// Every number below is a pixel or a distance worked out in the comment above it; a name would hide the sum.
// NOLINTBEGIN(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)

// The corners of pixel x are x - 0.5 and x + 0.5, which round to x and to x + 1: the source writes both,
// so a pixel grows to the right and down by one and the nearest keeps the place. A thing alone shows it.
TEST(DepthAlignment, IdenticalLensesInOnePlaceChangeNothing) {
  Depth wall{100, 60, 2000};
  wall.Set(0, 0, 0);
  const Depth out = Aligned(wall, kLens, kLens, kSamePlace);
  ASSERT_EQ(out.width, 100U);
  ASSERT_EQ(out.height, 60U);
  // The last column and row leave the picture with their second corner, and are what the pixel before writes.
  EXPECT_EQ(out.Count(2000), 100U * 60U - 1U);
  EXPECT_EQ(out.At(0, 0), 0U);

  Depth thing{100, 60};
  thing.Set(40, 20, 1500);
  const Depth alone = Aligned(thing, kLens, kLens, kSamePlace);
  EXPECT_EQ(FirstWithData(alone), (std::array<std::size_t, 2>{40, 20}));
  EXPECT_EQ(alone.Count(1500), 4U);
  EXPECT_EQ(alone.At(41, 21), 1500U);
}

// The colour camera sits 6 cm to the right, so a point is 6 cm further left for it: t = -0.06 on x.
// A focal length of 400 pixels moves it by 400 * 0.06 / z:
//   0.5 m  48 pixels,  1 m  24 pixels,  4 m  6 pixels.
TEST(DepthAlignment, ABaselineShiftsByFocalLengthOverDistance) {
  constexpr LensIntrinsics kLong{
      .width = 200, .height = 20, .fx = 400.0F, .fy = 400.0F, .ppx = 100.0F, .ppy = 10.0F, .distortion = {}};
  constexpr LensExtrinsics kBaseline{.rotation = kSamePlace.rotation, .translation = {-0.06F, 0.0F, 0.0F}};
  struct Wall {
    std::uint16_t millimetres;
    std::size_t shift;
  };
  for (const Wall& wall : {Wall{500, 48}, Wall{1000, 24}, Wall{4000, 6}}) {
    SCOPED_TRACE(wall.millimetres);
    // The left edge of the wall is at column 60, and has to be at 60 minus the shift.
    Depth picture{200, 20};
    for (std::size_t row = 0; row < picture.height; ++row) {
      for (std::size_t column = 60; column < picture.width; ++column) {
        picture.Set(column, row, wall.millimetres);
      }
    }
    const Depth out = Aligned(picture, kLong, kLong, kBaseline);
    EXPECT_EQ(out.At(60 - wall.shift - 1, 10), 0U);
    EXPECT_EQ(out.At(60 - wall.shift, 10), wall.millimetres);
    EXPECT_EQ(out.At(150 - wall.shift, 10), wall.millimetres);
    // What the depth lens does not see of the colour picture is no data: its last column went left as well.
    EXPECT_EQ(out.At(200 - wall.shift, 10), wall.millimetres);
    EXPECT_EQ(out.At(201 - wall.shift, 10), 0U);
  }
}

// From f = 100 to f = 200: 10 pixels right of the middle become 20, 5 above it become 10. The two
// corners, 9.5 and 10.5 off, land 19 and 21 off, and the pixels between are filled, without a hole.
TEST(DepthAlignment, ALongerLensSpreadsThePixels) {
  LensIntrinsics twice = kLens;
  twice.fx = 200.0F;
  twice.fy = 200.0F;
  Depth thing{100, 60};
  thing.Set(60, 25, 1000);
  const Depth out = Aligned(thing, kLens, twice, kSamePlace);
  EXPECT_EQ(FirstWithData(out), (std::array<std::size_t, 2>{69, 19}));
  EXPECT_EQ(out.Count(1000), 9U);
  EXPECT_EQ(out.At(71, 21), 1000U);

  const Depth wall = Aligned(Depth{100, 60, 1000}, kLens, twice, kSamePlace);
  EXPECT_EQ(wall.Count(0), 0U) << "a wall has no holes";
}

// Only the height is another: 10 rows below the middle become 15, the column stays.
TEST(DepthAlignment, TheTwoFocalLengthsAreKeptApart) {
  LensIntrinsics taller = kLens;
  taller.fy = 150.0F;
  Depth thing{100, 60};
  thing.Set(60, 40, 1000);
  // Corners at 9.5 and 10.5 rows below the middle: 14.25 and 15.75, pixels 44 and 46.
  EXPECT_EQ(FirstWithData(Aligned(thing, kLens, taller, kSamePlace)), (std::array<std::size_t, 2>{60, 44}));
}

// The near thing covers part of the wall whichever of the two is read first: with the camera to the right it
// moves onto pixels of the wall that come before it, and with the camera to the left onto later ones.
TEST(DepthAlignment, TheNearThingWinsOverTheWallBehindIt) {
  for (const float side : {-0.1F, 0.1F}) {
    SCOPED_TRACE(side);
    Depth scene{100, 60, 4000};
    for (std::size_t row = 20; row < 30; ++row) {
      for (std::size_t column = 45; column < 55; ++column) {
        scene.Set(column, row, 500);
      }
    }
    const Depth out =
        Aligned(scene, kLens, kLens, {.rotation = kSamePlace.rotation, .translation = {side, 0.0F, 0.0F}});
    // 100 * 0.1 / 0.5 is 20 pixels, for ten columns and the one a rectangle adds.
    const std::size_t left = side < 0.0F ? 25 : 65;
    for (std::size_t row = 20; row <= 30; ++row) {
      for (std::size_t column = left; column <= left + 10; ++column) {
        ASSERT_EQ(out.At(column, row), 500U) << column << ", " << row;
      }
    }
    EXPECT_EQ(out.Count(500), 11U * 11U);
    EXPECT_EQ(out.At(left - 1, 25), 4000U);
    // The shadow: the thing hid this part of the wall from the depth camera, and nobody knows it.
    EXPECT_EQ(out.At(50, 25), 0U);
  }
}

TEST(DepthAlignment, WhatLeavesThePictureIsDropped) {
  Depth edge{100, 60};
  edge.Set(99, 30, 1000);  // its second corner is column 100
  edge.Set(50, 59, 1000);  // and row 60
  EXPECT_EQ(Aligned(edge, kLens, kLens, kSamePlace).Count(1000), 0U);

  // 100 * 1 / 1: everything goes 100 pixels one way or the other, and out.
  for (const std::array<float, 3>& away :
       {std::array<float, 3>{-1.1F, 0.0F, 0.0F}, {1.1F, 0.0F, 0.0F}, {0.0F, -1.1F, 0.0F}, {0.0F, 1.1F, 0.0F}}) {
    const Depth out =
        Aligned(Depth{100, 60, 1000}, kLens, kLens, {.rotation = kSamePlace.rotation, .translation = away});
    EXPECT_EQ(out.Count(0), 100U * 60U);
  }
}

// The colour camera is 1 m further on: what is nearer than that is behind it, or beside it at no distance.
TEST(DepthAlignment, WhatIsBehindTheColourCameraIsDropped) {
  const LensExtrinsics ahead{.rotation = kSamePlace.rotation, .translation = {0.0F, 0.0F, -1.0F}};
  for (const std::uint16_t millimetres : {std::uint16_t{1}, std::uint16_t{500}, std::uint16_t{1000}}) {
    EXPECT_EQ(Aligned(Depth{100, 60, millimetres}, kLens, kLens, ahead).Count(0), 100U * 60U) << millimetres;
  }
  EXPECT_NE(Aligned(Depth{100, 60, 2000}, kLens, kLens, ahead).Count(2000), 0U);
}

TEST(DepthAlignment, NoDataStaysNoData) {
  const LensExtrinsics baseline{.rotation = kSamePlace.rotation, .translation = {-0.06F, 0.0F, 0.0F}};
  EXPECT_EQ(Aligned(Depth{100, 60}, kLens, kLens, baseline).Count(0), 100U * 60U);

  // The picture before must not show through either.
  DepthAlignment alignment{kLens, kLens, kSamePlace, 1};
  Depth out{100, 60};
  alignment.Align(Depth{100, 60, 1000}.View(), out.bytes);
  ASSERT_NE(out.Count(1000), 0U);
  alignment.Align(Depth{100, 60}.View(), out.bytes);
  EXPECT_EQ(out.Count(0), 100U * 60U);
}

// Two lenses are apart by a small turn. This one is about y, sin 0.1 and cos 0.1 radians, and by columns it takes
// what is ahead, z, to +x: 100 * tan(0.1) = 10.03 pixels right. Read by rows, which is the transposed matrix and
// a rotation too, it would come out 10 pixels left. Seen askew the pixel is a little larger, so its first corner,
// 0.5 pixels up, is 0.503 up and rounds to row 49.
TEST(DepthAlignment, TheRotationIsReadByColumns) {
  constexpr LensIntrinsics kSquare{
      .width = 100, .height = 100, .fx = 100.0F, .fy = 100.0F, .ppx = 50.0F, .ppy = 50.0F, .distortion = {}};
  constexpr double kSin{0.0998334166};
  constexpr double kCos{0.9950041653};
  Depth ahead{100, 100};
  ahead.Set(50, 50, 1000);
  LensExtrinsics turn = ReadExtrinsics(std::array<double, 9>{kCos, 0, -kSin, 0, 1, 0, kSin, 0, kCos}, kNowhere);
  EXPECT_EQ(FirstWithData(Aligned(ahead, kSquare, kSquare, turn)), (std::array<std::size_t, 2>{60, 49}));

  // The same about x takes z to -y, up: 100 * tan(0.105) = 10.54 for the first corner, to 39.46, row 39.
  turn = ReadExtrinsics(std::array<double, 9>{1, 0, 0, 0, kCos, kSin, 0, -kSin, kCos}, kNowhere);
  EXPECT_EQ(FirstWithData(Aligned(ahead, kSquare, kSquare, turn)), (std::array<std::size_t, 2>{49, 39}));
}

// The turn comes first and the way after it: colour = R * depth + t.
TEST(DepthAlignment, ItTurnsBeforeItMoves) {
  // z to +x by 0.1 as above, and 0.1 m back to the left: at 1 m the two cancel but for the cosine.
  constexpr float kSin{0.0998334166F};
  constexpr float kCos{0.9950041653F};
  const LensExtrinsics both{.rotation = {kCos, 0, -kSin, 0, 1, 0, kSin, 0, kCos}, .translation = {-0.1F, 0.0F, 0.0F}};
  Depth ahead{100, 60};
  ahead.Set(50, 30, 1000);
  // Its first corner, at -0.5 pixels, comes to -0.52 pixels: column 49.98, which rounds to 49 with the half.
  // Moved first and turned after, the way of 0.1 m would grow shorter and the turn act on it: 50.
  const std::array<std::size_t, 2> first = FirstWithData(Aligned(ahead, kLens, kLens, both));
  EXPECT_EQ(first[0], 49U);
}

// k1 = 0.2 at a point half the focal length to the right: r2 = 0.25, factor 1.05, 50 pixels become 52.5.
// The five coefficients one by one, at x = 0.5, y = 0 but for p1, which needs a y:
//   k2 0.8: r2^2 0.0625, factor 1.05     k3 3.2: r2^3 0.015625, factor 1.05     p2 0.05: x + p2 * (r2 + 2 x x) = 0.5375
TEST(DepthAlignment, TheColourLensDistortsAsLibrealsenseSays) {
  constexpr LensIntrinsics kWide{
      .width = 200, .height = 200, .fx = 100.0F, .fy = 100.0F, .ppx = 100.0F, .ppy = 100.0F, .distortion = {}};
  const auto column_of = [&kWide](const std::array<float, 5>& t_distortion) {
    LensIntrinsics lens = kWide;
    lens.distortion = t_distortion;
    // A wall that begins at column 150: its first corner is at 0.495.
    Depth wall{200, 200};
    for (std::size_t row = 0; row < wall.height; ++row) {
      for (std::size_t column = 150; column < wall.width; ++column) {
        wall.Set(column, row, 1000);
      }
    }
    const Depth out = Aligned(wall, kWide, lens, kSamePlace);
    std::size_t column = 0;
    while (column + 1 < out.width && out.At(column, 100) == 0) {
      ++column;
    }
    return column;
  };
  EXPECT_EQ(column_of({}), 150U);
  EXPECT_EQ(column_of({0.2F, 0.0F, 0.0F, 0.0F, 0.0F}), 152U);   // 0.495 * 1.0490 = 0.5193
  EXPECT_EQ(column_of({0.0F, 0.8F, 0.0F, 0.0F, 0.0F}), 152U);   // 0.495 * 1.0480 = 0.5188
  EXPECT_EQ(column_of({0.0F, 0.0F, 0.0F, 0.05F, 0.0F}), 153U);  // 0.495 + 0.05 * 0.7351 = 0.5318
  EXPECT_EQ(column_of({0.0F, 0.0F, 0.0F, 0.0F, 3.2F}), 152U);   // 0.495 * 1.0471 = 0.5183

  // p1 moves a point on the vertical by p1 * (r2 + 2 y y), down here: row 150 as column 150 above.
  LensIntrinsics lens = kWide;
  lens.distortion = {0.0F, 0.0F, 0.05F, 0.0F, 0.0F};
  Depth thing{200, 200};
  thing.Set(100, 150, 1000);
  EXPECT_EQ(FirstWithData(Aligned(thing, kWide, lens, kSamePlace))[1], 153U);
}

// Decimate() keeps pixels 0, 2, 4...: small pixel 20 is pixel 40 of the picture. A small pixel of the result
// covers two of the colour picture. One camera, so pixel 40 has to be in small pixel 20 of the result too, and
// a wall that begins at pixel 41, small pixel 21 and pixel 42, at 21.
TEST(DepthAlignment, TheSmallGridsLieOverTheWholePictures) {
  constexpr LensIntrinsics kColour{
      .width = 200, .height = 120, .fx = 200.0F, .fy = 200.0F, .ppx = 99.5F, .ppy = 59.5F, .distortion = {}};
  // One view for both, the depth of half the pixels each way: its pixel u is at 2 u + 0.5 of the colour picture.
  Depth whole{100, 60};
  whole.Set(40, 20, 1000);
  Depth small{0, 0};
  const PreviewShape shape = Decimate(whole.View(), 2, small.bytes);
  small.width = shape.width;
  small.height = shape.height;
  // The middle of both pictures is the same place: 49.5 of 100 columns is 99.5 of 200.
  constexpr LensIntrinsics kHalf{
      .width = 100, .height = 60, .fx = 100.0F, .fy = 100.0F, .ppx = 49.5F, .ppy = 29.5F, .distortion = {}};
  const Depth out = Aligned(small, kHalf, kColour, kSamePlace, 2);
  ASSERT_EQ(out.width, 100U);
  ASSERT_EQ(out.height, 60U);
  // Pixel 40 of the depth, with the two pixels Decimate() let it stand for, from 39 to 41, covers colour pixels
  // 78.5 to 82.5; in pixels of the result that is 39.0 to 41.0.
  EXPECT_EQ(FirstWithData(out), (std::array<std::size_t, 2>{39, 19}));
  EXPECT_EQ(out.At(41, 21), 1000U);
  EXPECT_EQ(out.Count(1000), 9U);
  // The quarter of a pixel between "covers" and "is" does not show above. A colour lens 0.6 pixels further along
  // is 0.3 further in the result: 39.3, still pixel 39, where the rule of the depth would give 39.55, pixel 40.
  LensIntrinsics shifted = kColour;
  shifted.ppx += 0.6F;
  shifted.ppy += 0.6F;
  EXPECT_EQ(FirstWithData(Aligned(small, kHalf, shifted, kSamePlace, 2)), (std::array<std::size_t, 2>{39, 19}));
}

// The numbers of the D455 of this robot, read from its topics on 29 December 2026, and a place worked out
// apart from this code: the depth at pixel 424, 236, straight ahead, 1 m, is at
//   x = (-1.0724 / 429.60) * 1 - 0.0591 + ... = -0.06183,  383.01 * -0.06183 + 319.74 = 296.05
//   y = 0.000176 - 0.000109 + 0.0045 = 0.004568,  382.15 * 0.004568 + 243.25 = 245.00
// which is pixel 148, 122 of a result of half the size: (296.05 + 0.5) / 2 - 0.5 = 147.8.
TEST(DepthAlignment, TheCameraOfThisRobot) {
  const LensIntrinsics depth =
      ReadIntrinsics(848, 480, std::array<double, 9>{429.59854, 0, 425.07245, 0, 429.59854, 235.92426, 0, 0, 1},
                     "plumb_bob", std::array<double, 5>{});
  const LensIntrinsics colour = ReadIntrinsics(
      640, 480, std::array<double, 9>{383.01315, 0, 319.73804, 0, 382.14862, 243.25072, 0, 0, 1}, "plumb_bob",
      std::array<double, 5>{-0.056585588, 0.062188525, -0.00023466893, 0.00049754145, -0.019659378});
  const LensExtrinsics between =
      ReadExtrinsics(std::array<double, 9>{0.99999994, 0.00021781538, -0.00025136169, -0.00021894464, 0.99998987,
                                           -0.0045013172, 0.00025037868, 0.0045013721, 0.99998987},
                     std::array<double, 3>{-0.05909024, -0.00010895, 0.00026961});
  Depth small{424, 240};
  small.Set(212, 118, 1000);
  const Depth out = Aligned(small, depth, colour, between, 2);
  ASSERT_EQ(out.width, 320U);
  ASSERT_EQ(out.height, 240U);
  EXPECT_EQ(out.At(148, 122), 1000U);
  EXPECT_LE(out.Count(1000), 4U);

  // A wall at 3 m: the lenses see other fields, 89 and 80 degrees, so the wall fills the picture from
  // side to side, and the depth lens, 58 degrees high against 64, leaves a band above and below.
  const Depth wall = Aligned(Depth{424, 240, 3000}, depth, colour, between, 2);
  EXPECT_EQ(wall.At(0, 120), 3000U);
  EXPECT_EQ(wall.At(319, 120), 3000U);
  EXPECT_EQ(wall.At(160, 5), 0U);
  EXPECT_EQ(wall.At(160, 234), 0U);
  for (std::size_t row = 24; row < 216; ++row) {
    for (std::size_t column = 0; column < 320; ++column) {
      ASSERT_EQ(wall.At(column, row), 3000U) << "a hole at " << column << ", " << row;
    }
  }
}

TEST(DepthAlignment, RefusesACalibrationItCannotUse) {
  const std::array<double, 5> none{};
  EXPECT_NO_THROW((void)ReadIntrinsics(100, 60, kMatrix, "plumb_bob", none));
  EXPECT_NO_THROW((void)ReadIntrinsics(100, 60, kMatrix, "plumb_bob", {}));
  for (const std::string model : {"equidistant", "rational_polynomial", ""}) {
    EXPECT_THROW((void)ReadIntrinsics(100, 60, kMatrix, model, none), std::invalid_argument) << model;
  }
  EXPECT_THROW((void)ReadIntrinsics(100, 60, kMatrix, "plumb_bob", std::array<double, 4>{}), std::invalid_argument);
  EXPECT_THROW((void)ReadIntrinsics(100, 60, std::array<double, 9>{}, "plumb_bob", none), std::invalid_argument);
  EXPECT_THROW((void)ReadIntrinsics(0, 60, kMatrix, "plumb_bob", none), std::invalid_argument);
  EXPECT_THROW((void)ReadIntrinsics(100, 0, kMatrix, "plumb_bob", none), std::invalid_argument);

  EXPECT_NO_THROW((void)ReadExtrinsics(kNoRotation, std::array<double, 3>{-0.0591, 0, 0}));
  // What the camera node sends when it has no calibration.
  EXPECT_THROW((void)ReadExtrinsics(kNoRotation, kNowhere), std::invalid_argument);
  EXPECT_THROW((void)ReadExtrinsics(std::array<double, 9>{}, kNowhere), std::invalid_argument);
  EXPECT_THROW((void)ReadExtrinsics(std::array<double, 9>{2, 0, 0, 0, 1, 0, 0, 0, 1}, kNowhere), std::invalid_argument);
  EXPECT_THROW((void)ReadExtrinsics(kNoRotation, std::array<double, 3>{std::nan(""), 0, 0}), std::invalid_argument);

  LensIntrinsics distorted = kLens;
  distorted.distortion[0] = 0.1F;
  EXPECT_THROW((DepthAlignment{distorted, kLens, kSamePlace, 1}), std::invalid_argument) << "the depth lens";
  EXPECT_NO_THROW((DepthAlignment{kLens, distorted, kSamePlace, 1})) << "the colour lens";
  EXPECT_THROW((DepthAlignment{kLens, kLens, kSamePlace, 0}), std::invalid_argument);
}

TEST(DepthAlignment, RefusesAPictureOfAnotherSize) {
  DepthAlignment alignment{kLens, kLens, kSamePlace, 1};
  std::vector<std::uint8_t> out;
  EXPECT_THROW(alignment.Align(Depth{64, 48}.View(), out), std::invalid_argument);
  const Depth right{100, 60};
  PictureView view = right.View();
  view.encoding = "mono8";
  EXPECT_THROW(alignment.Align(view, out), std::invalid_argument);
  view = right.View();
  view.big_endian = true;
  EXPECT_THROW(alignment.Align(view, out), std::invalid_argument);
  view = right.View();
  view.data = view.data.first(view.data.size() - 1);
  EXPECT_THROW(alignment.Align(view, out), std::invalid_argument);
  EXPECT_NO_THROW(alignment.Align(right.View(), out));

  // Rounded up, as Decimate() does: 100 by 60 divided by 3 is 34 by 20.
  DepthAlignment third{kLens, kLens, kSamePlace, 3};
  EXPECT_EQ(third.Align(Depth{34, 20}.View(), out).width, 34U);
}

// --- The infrared picture, through the places of the depth ----------------------------------------------------

/** @brief A grey picture to go with a depth, the same everywhere until it is told otherwise. */
struct Grey {
  std::size_t width;
  std::size_t height;
  std::vector<std::uint8_t> bytes = std::vector<std::uint8_t>(width * height);

  [[nodiscard]] PictureView View() const {
    return {.width = width, .height = height, .step = width, .encoding = "mono8", .big_endian = false, .data = bytes};
  }
};

Bgr PixelOf(const std::vector<std::uint8_t>& t_picture, const std::size_t t_width, const std::size_t t_column,
            const std::size_t t_row) {
  const std::size_t first = (t_row * t_width + t_column) * 3;
  return {t_picture.at(first), t_picture.at(first + 1), t_picture.at(first + 2)};
}

// Two walls, 0.5 m and 4 m, in stripes, through the lenses of an ordinary camera. The grey of each pixel is told
// by its distance, so wherever the depth picture ends up with one, the infrared has to have its grey, and the
// colour of no place where the depth has none.
TEST(DepthAlignment, TheInfraredLiesWhereItsDepthLies) {
  constexpr std::size_t kWidth{100};
  constexpr std::array<std::uint16_t, 3> kDistances{0, 500, 4000};
  constexpr std::array<std::uint8_t, 3> kGreys{255, 200, 40};
  constexpr std::array<Bgr, 3> kExpected{kNoPlaceColour, Bgr{200, 200, 200}, Bgr{40, 40, 40}};
  Depth depth{kWidth, 60};
  Grey infrared{kWidth, 60};
  for (std::size_t pixel = 0; pixel < infrared.bytes.size(); ++pixel) {
    const std::size_t stripe = (pixel % kWidth + pixel / kWidth) / 7 % 3;
    depth.Set(pixel % kWidth, pixel / kWidth, kDistances.at(stripe));
    infrared.bytes[pixel] = kGreys.at(stripe);
  }
  // On either side: with the lens on one of them the nearer pixel is always the later one as well.
  for (const float side : {-0.06F, 0.06F}) {
    DepthAlignment alignment{kLens, kLens, {.rotation = kSamePlace.rotation, .translation = {side, 0.0F, 0.0F}}, 1};
    Depth aligned{kWidth, 60};
    alignment.Align(depth.View(), aligned.bytes);
    std::vector<std::uint8_t> out;
    const PreviewShape shape = alignment.AlignInfrared(infrared.View(), out);
    ASSERT_EQ((std::array{shape.width, shape.height, shape.step, out.size()}),
              (std::array<std::size_t, 4>{kWidth, 60, 300, 18000}));
    std::array<std::size_t, 3> seen{};
    for (std::size_t pixel = 0; pixel < infrared.bytes.size(); ++pixel) {
      const auto* const distance = std::ranges::find(kDistances, aligned.At(pixel % kWidth, pixel / kWidth));
      const auto which = static_cast<std::size_t>(std::distance(kDistances.begin(), distance));
      ASSERT_EQ(PixelOf(out, kWidth, pixel % kWidth, pixel / kWidth), kExpected.at(which)) << side << ", " << pixel;
      ++seen.at(which);
    }
    EXPECT_GT(*std::ranges::min_element(seen), 100U) << "all three were there to be told apart";
  }
}

// 100 * 0.06 / 0.5 = 12 pixels to the left, worked out apart from the depth picture of the class.
TEST(DepthAlignment, OneInfraredPixelGoesWhereItsDistanceSendsIt) {
  constexpr LensExtrinsics kApart{.rotation = kSamePlace.rotation, .translation = {-0.06F, 0.0F, 0.0F}};
  Depth depth{100, 60};
  depth.Set(40, 20, 500);
  Grey infrared{100, 60};
  infrared.bytes[20 * 100 + 40] = 77;
  DepthAlignment alignment{kLens, kLens, kApart, 1};
  std::vector<std::uint8_t> out;
  alignment.Align(depth.View(), out);
  alignment.AlignInfrared(infrared.View(), out);
  EXPECT_EQ(PixelOf(out, 100, 28, 20), (Bgr{77, 77, 77}));
  EXPECT_EQ(PixelOf(out, 100, 40, 20), kNoPlaceColour) << "where its own lens had it";
}

// Dark is a measurement and the lack of a place is none: they may not look the same, nor like any grey.
TEST(DepthAlignment, ADarkInfraredPixelIsNotAHole) {
  Depth depth{100, 60};
  depth.Set(10, 10, 1000);
  Grey infrared{100, 60};
  DepthAlignment alignment{kLens, kLens, kSamePlace, 1};
  std::vector<std::uint8_t> out;
  alignment.Align(depth.View(), out);
  alignment.AlignInfrared(infrared.View(), out);
  EXPECT_EQ(PixelOf(out, 100, 10, 10), (Bgr{0, 0, 0}));
  EXPECT_EQ(PixelOf(out, 100, 50, 30), kNoPlaceColour);
  EXPECT_FALSE(kNoPlaceColour[0] == kNoPlaceColour[1] && kNoPlaceColour[1] == kNoPlaceColour[2]);
}

TEST(DepthAlignment, TheInfraredTakesThePlacesOfTheLastDepth) {
  Grey infrared{100, 60};
  infrared.bytes.assign(infrared.bytes.size(), 9);
  DepthAlignment alignment{kLens, kLens, kSamePlace, 1};
  std::vector<std::uint8_t> out;
  EXPECT_THROW(alignment.AlignInfrared(infrared.View(), out), std::invalid_argument) << "no depth, no places";
  Depth depth{100, 60};
  depth.Set(10, 10, 1000);
  alignment.Align(depth.View(), out);
  Depth other{100, 60};
  other.Set(70, 40, 1000);
  alignment.Align(other.View(), out);
  alignment.AlignInfrared(infrared.View(), out);
  EXPECT_EQ(PixelOf(out, 100, 10, 10), kNoPlaceColour);
  EXPECT_EQ(PixelOf(out, 100, 70, 40), (Bgr{9, 9, 9}));
}

TEST(DepthAlignment, RefusesAnInfraredPictureOfAnotherGrid) {
  DepthAlignment alignment{kLens, kLens, kSamePlace, 1};
  std::vector<std::uint8_t> out;
  alignment.Align(Depth{100, 60}.View(), out);
  EXPECT_THROW(alignment.AlignInfrared(Grey{60, 100}.View(), out), std::invalid_argument);
  EXPECT_THROW(alignment.AlignInfrared(Depth{100, 60}.View(), out), std::invalid_argument);
  Grey cut_short{100, 60};
  cut_short.bytes.pop_back();
  EXPECT_THROW(alignment.AlignInfrared(cut_short.View(), out), std::invalid_argument);
}

// NOLINTEND(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)

}  // namespace

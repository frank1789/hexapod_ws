/**
 * @file test_depth_preview.cpp
 * @brief The depth picture made smaller and slower.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

#include "hexapod_perception/depth_preview.h"

namespace {

using hexapod::perception::Decimate;
using hexapod::perception::PictureView;
using hexapod::perception::RateGate;
using std::chrono_literals::operator""ms;

constexpr std::uint8_t kPadding{0xEE};
constexpr unsigned kLowByte{0xFFU};
constexpr unsigned kBitsInByte{8U};
/** @brief Bytes in a row of four depth pixels with no padding. */
constexpr std::size_t kFourPixels{8};
constexpr double kRateHz{5.0};
/** @brief Ten seconds of a camera at 30 Hz. */
constexpr int kPictures{300};
constexpr std::int64_t kMicrosecondsBetweenPictures{33333};

/** @brief A picture whose pixel at (row, column) holds row * 100 + column, with padded rows. */
std::vector<std::uint8_t> Numbered(const std::size_t t_width, const std::size_t t_height, const std::size_t t_step) {
  std::vector<std::uint8_t> data(t_step * t_height, kPadding);
  for (std::size_t row = 0; row < t_height; ++row) {
    for (std::size_t column = 0; column < t_width; ++column) {
      const auto value = static_cast<std::uint16_t>(row * 100 + column);
      data[row * t_step + column * 2] = static_cast<std::uint8_t>(value & kLowByte);
      data[row * t_step + column * 2 + 1] = static_cast<std::uint8_t>(value >> kBitsInByte);
    }
  }
  return data;
}

std::uint16_t At(const std::vector<std::uint8_t>& t_data, const std::size_t t_index) {
  return static_cast<std::uint16_t>(t_data[t_index * 2] | (t_data[t_index * 2 + 1] << kBitsInByte));
}

PictureView Depth(const std::vector<std::uint8_t>& t_data, const std::size_t t_width, const std::size_t t_height,
                  const std::size_t t_step) {
  return {
      .width = t_width, .height = t_height, .step = t_step, .encoding = "16UC1", .big_endian = false, .data = t_data};
}

TEST(Decimate, KeepsOnePixelInTwoOnOneRowInTwo) {
  const auto data = Numbered(4, 4, 10);
  std::vector<std::uint8_t> out;
  const auto shape = Decimate(Depth(data, 4, 4, 10), 2, out);
  EXPECT_EQ(shape.width, std::size_t{2});
  EXPECT_EQ(shape.height, std::size_t{2});
  EXPECT_EQ(shape.step, std::size_t{4});
  ASSERT_EQ(out.size(), std::size_t{8});
  EXPECT_EQ(At(out, 0), 0);
  EXPECT_EQ(At(out, 1), 2);
  EXPECT_EQ(At(out, 2), 200);
  EXPECT_EQ(At(out, 3), 202);
}

TEST(Decimate, AFactorOfOneOnlyDropsThePadding) {
  const auto data = Numbered(3, 2, 8);
  std::vector<std::uint8_t> out;
  const auto shape = Decimate(Depth(data, 3, 2, 8), 1, out);
  EXPECT_EQ(shape.width, std::size_t{3});
  EXPECT_EQ(shape.height, std::size_t{2});
  ASSERT_EQ(out.size(), std::size_t{12});
  EXPECT_EQ(At(out, 2), 2);
  EXPECT_EQ(At(out, 3), 100);
  EXPECT_EQ(At(out, 5), 102);
}

TEST(Decimate, ASizeThatDoesNotDivideKeepsTheLastPixel) {
  const auto data = Numbered(5, 3, 10);
  std::vector<std::uint8_t> out;
  const auto shape = Decimate(Depth(data, 5, 3, 10), 2, out);
  EXPECT_EQ(shape.width, std::size_t{3});
  EXPECT_EQ(shape.height, std::size_t{2});
  ASSERT_EQ(out.size(), std::size_t{12});
  EXPECT_EQ(At(out, 2), 4);
  EXPECT_EQ(At(out, 5), 204);
}

TEST(Decimate, ThePictureOfTheCameraBecomesAQuarter) {
  const std::vector<std::uint8_t> data(848 * 2 * 480);
  std::vector<std::uint8_t> out;
  const auto shape = Decimate(Depth(data, 848, 480, 848 * 2), 2, out);
  EXPECT_EQ(shape.width, std::size_t{424});
  EXPECT_EQ(shape.height, std::size_t{240});
  EXPECT_EQ(out.size(), data.size() / 4);
}

TEST(Decimate, RefusesWhatIsNotADepthPicture) {
  const auto data = Numbered(4, 4, 8);
  std::vector<std::uint8_t> out;
  EXPECT_THROW(Decimate(Depth(data, 4, 4, 8), 0, out), std::invalid_argument);
  EXPECT_THROW(Decimate(Depth(data, 0, 4, 8), 2, out), std::invalid_argument);
  EXPECT_THROW(Decimate(Depth(data, 4, 4, 7), 2, out), std::invalid_argument);
  EXPECT_THROW(Decimate(Depth(data, 4, 5, 8), 2, out), std::invalid_argument);
  auto colour = Depth(data, 4, 4, kFourPixels);
  colour.encoding = "rgb8";
  EXPECT_THROW(Decimate(colour, 2, out), std::invalid_argument);
  auto swapped = Depth(data, 4, 4, kFourPixels);
  swapped.big_endian = true;
  EXPECT_THROW(Decimate(swapped, 2, out), std::invalid_argument);
}

TEST(RateGate, LetsThroughTheFirstAndThenOneAPeriod) {
  RateGate gate{kRateHz};
  const RateGate::Clock::time_point start{};
  EXPECT_TRUE(gate.Pass(start));
  EXPECT_FALSE(gate.Pass(start + 33ms));
  EXPECT_FALSE(gate.Pass(start + 199ms));
  EXPECT_TRUE(gate.Pass(start + 200ms));
  EXPECT_FALSE(gate.Pass(start + 233ms));
  EXPECT_TRUE(gate.Pass(start + 1000ms));
}

TEST(RateGate, ThirtyPicturesASecondBecomeFive) {
  RateGate gate{kRateHz};
  const RateGate::Clock::time_point start{};
  int passed = 0;
  for (int picture = 0; picture < kPictures; ++picture) {
    // 30 Hz for ten seconds.
    if (gate.Pass(start + std::chrono::microseconds{picture * kMicrosecondsBetweenPictures})) {
      ++passed;
    }
  }
  // Seven pictures are 233 ms, so one in seven goes out: 4.3 Hz, never above 5.
  EXPECT_GE(passed, 40);
  EXPECT_LE(passed, 50);
}

TEST(RateGate, RefusesARateThatIsNotOne) {
  EXPECT_THROW(RateGate{0.0}, std::invalid_argument);
  EXPECT_THROW(RateGate{-kRateHz}, std::invalid_argument);
  EXPECT_THROW(RateGate{std::numeric_limits<double>::quiet_NaN()}, std::invalid_argument);
  EXPECT_THROW(RateGate{std::numeric_limits<double>::infinity()}, std::invalid_argument);
}

}  // namespace

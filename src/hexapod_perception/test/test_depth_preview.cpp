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
#include <ratio>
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

constexpr std::size_t kGreyRow{10};

/** @brief A grey picture whose pixel at (row, column) holds row * kGreyRow + column, with padded rows. */
std::vector<std::uint8_t> NumberedGrey(const std::size_t t_width, const std::size_t t_height,
                                       const std::size_t t_step) {
  std::vector<std::uint8_t> data(t_step * t_height, kPadding);
  for (std::size_t row = 0; row < t_height; ++row) {
    for (std::size_t column = 0; column < t_width; ++column) {
      data[(row * t_step) + column] = static_cast<std::uint8_t>((row * kGreyRow) + column);
    }
  }
  return data;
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

TEST(Decimate, TheInfraredPictureHasOneByteAPixel) {
  constexpr std::size_t kWidth{5};
  constexpr std::size_t kStep{8};
  const auto data = NumberedGrey(kWidth, 3, kStep);
  auto picture = Depth(data, kWidth, 3, kStep);
  picture.encoding = "mono8";
  std::vector<std::uint8_t> out;
  const auto shape = Decimate(picture, 2, out);
  EXPECT_EQ(shape.width, std::size_t{3});
  EXPECT_EQ(shape.height, std::size_t{2});
  EXPECT_EQ(shape.step, std::size_t{3});
  EXPECT_EQ(out, (std::vector<std::uint8_t>{0, 2, 4, 20, 22, 24}));
}

// The same pixels of both, so that one lies over the other in a viewer.
TEST(Decimate, DepthAndInfraredKeepTheSamePixels) {
  constexpr std::size_t kWidth{5};
  const auto depth = Numbered(kWidth, 4, 2 * kWidth);
  const auto grey = NumberedGrey(kWidth, 4, kWidth);
  auto infrared = Depth(grey, kWidth, 4, kWidth);
  infrared.encoding = "mono8";
  std::vector<std::uint8_t> small_depth;
  std::vector<std::uint8_t> small_grey;
  Decimate(Depth(depth, kWidth, 4, 2 * kWidth), 3, small_depth);
  Decimate(infrared, 3, small_grey);
  ASSERT_EQ(small_depth.size(), 2 * small_grey.size());
  for (std::size_t pixel = 0; pixel < small_grey.size(); ++pixel) {
    // row * 100 + column against row * kGreyRow + column
    EXPECT_EQ(At(small_depth, pixel) / 100, small_grey[pixel] / kGreyRow);
    EXPECT_EQ(At(small_depth, pixel) % 100, small_grey[pixel] % kGreyRow);
  }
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
  auto short_grey = Depth(data, kFourPixels + 1, 4, kFourPixels);
  short_grey.encoding = "mono8";
  EXPECT_THROW(Decimate(short_grey, 2, out), std::invalid_argument);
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

/** @brief How many pictures of `t_camera_hz`, for ten seconds, a gate of `t_gate_hz` lets through. */
int PassedInTenSeconds(const double t_gate_hz, const int t_camera_hz, const std::chrono::microseconds t_jitter) {
  constexpr int kSeconds{10};
  RateGate gate{t_gate_hz};
  int passed = 0;
  for (int picture = 0; picture < kSeconds * t_camera_hz; ++picture) {
    // Every other one comes a little early.
    const auto early = picture % 2 == 0 ? std::chrono::microseconds{0} : t_jitter;
    const std::chrono::microseconds due{std::micro::den * picture / t_camera_hz};
    if (gate.Pass(RateGate::Clock::time_point{} + due - early)) {
      ++passed;
    }
  }
  return passed;
}

TEST(RateGate, ASlowerCameraGivesFewerPicturesAndNeverNone) {
  constexpr double kInfraredHz{10.0};
  constexpr int kHalfRate{15};
  constexpr int kSlowest{5};
  constexpr std::chrono::microseconds kJitter{1000};
  // The second picture of 15 Hz is the first a tenth of a second later: 7.5 Hz.
  EXPECT_EQ(PassedInTenSeconds(kInfraredHz, kHalfRate, kJitter), 75);
  // The third is due on the fifth of a second, and goes out unless it is early.
  EXPECT_GE(PassedInTenSeconds(kRateHz, kHalfRate, kJitter), 37);
  EXPECT_LE(PassedInTenSeconds(kRateHz, kHalfRate, kJitter), 50);
  // A camera as slow as the gate loses up to half, which is still a picture every 400 ms.
  EXPECT_GE(PassedInTenSeconds(kRateHz, kSlowest, kJitter), 25);
  EXPECT_LE(PassedInTenSeconds(kRateHz, kSlowest, kJitter), 50);
}

TEST(RateGate, RefusesARateThatIsNotOne) {
  EXPECT_THROW(RateGate{0.0}, std::invalid_argument);
  EXPECT_THROW(RateGate{-kRateHz}, std::invalid_argument);
  EXPECT_THROW(RateGate{std::numeric_limits<double>::quiet_NaN()}, std::invalid_argument);
  EXPECT_THROW(RateGate{std::numeric_limits<double>::infinity()}, std::invalid_argument);
}

}  // namespace

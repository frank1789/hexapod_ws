/**
 * @file test_frame.cpp
 * @brief Pictures turned into raw video, and depth into colour.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "hexapod_perception/depth_heatmap.h"
#include "hexapod_perception/frame.h"

namespace {

using hexapod::perception::Bgr;
using hexapod::perception::DepthHeatmap;
using hexapod::perception::FrameConverter;
using hexapod::perception::PictureView;

constexpr double kNear{0.3};
constexpr double kFar{4.0};

constexpr unsigned kLowByte{0xFFU};
constexpr unsigned kBitsInByte{8U};
constexpr std::uint16_t kNearMm{300};
constexpr std::uint16_t kMiddleMm{2150};
constexpr std::uint16_t kFarMm{4000};
constexpr std::uint16_t kOneMetreMm{1000};
/** @brief What the padding of a row would read as if it were taken for a pixel. */
constexpr std::uint16_t kPaddingMm{0xFFFF};
/** @brief Bytes in a row of two depth pixels followed by two bytes of padding. */
constexpr std::size_t kPaddedStep{6};

/** @brief Millimetres as the two bytes a 16UC1 picture carries, low byte first. */
void Push(std::vector<std::uint8_t>& t_bytes, const std::uint16_t t_millimetres) {
  t_bytes.push_back(static_cast<std::uint8_t>(t_millimetres & kLowByte));
  t_bytes.push_back(static_cast<std::uint8_t>(t_millimetres >> kBitsInByte));
}

TEST(DepthHeatmap, APixelWithoutDataStaysBlack) {
  const DepthHeatmap heatmap{kNear, kFar};
  EXPECT_EQ(heatmap.Colour(0), (Bgr{0, 0, 0}));
}

TEST(DepthHeatmap, NearIsBlueAndFarIsRed) {
  const DepthHeatmap heatmap{kNear, kFar};
  const Bgr near = heatmap.Colour(300);
  const Bgr far = heatmap.Colour(4000);
  EXPECT_GT(near[0], 100);
  EXPECT_EQ(near[1], 0);
  EXPECT_EQ(near[2], 0);
  EXPECT_EQ(far[0], 0);
  EXPECT_EQ(far[1], 0);
  EXPECT_GT(far[2], 100);
}

TEST(DepthHeatmap, TheMiddleOfTheWindowIsGreen) {
  const DepthHeatmap heatmap{kNear, kFar};
  const Bgr middle = heatmap.Colour(2150);
  EXPECT_EQ(middle[1], 255);
  EXPECT_GT(middle[1], middle[0]);
  EXPECT_GT(middle[1], middle[2]);
}

TEST(DepthHeatmap, DistancesOutsideTheWindowTakeTheColourOfItsEnds) {
  const DepthHeatmap heatmap{kNear, kFar};
  EXPECT_EQ(heatmap.Colour(1), heatmap.Colour(300));
  EXPECT_EQ(heatmap.Colour(299), heatmap.Colour(300));
  EXPECT_EQ(heatmap.Colour(4001), heatmap.Colour(4000));
  EXPECT_EQ(heatmap.Colour(65535), heatmap.Colour(4000));
  EXPECT_NE(heatmap.Colour(300), heatmap.Colour(4000));
}

TEST(DepthHeatmap, RefusesAWindowThatIsNotOne) {
  EXPECT_THROW((DepthHeatmap{kFar, kFar}), std::invalid_argument);
  EXPECT_THROW((DepthHeatmap{kFar, kNear}), std::invalid_argument);
  EXPECT_THROW((DepthHeatmap{-1.0, kFar}), std::invalid_argument);
}

TEST(DepthHeatmap, DrawsEveryPixelAndSkipsThePaddingOfARow) {
  const DepthHeatmap heatmap{kNear, kFar};
  // Two pixels a row, two rows, and two bytes of padding after each row that
  // would read as 0xFFFF, the far end, if the step were taken for the width.
  std::vector<std::uint8_t> rows;
  Push(rows, 0);
  Push(rows, kNearMm);
  Push(rows, kPaddingMm);
  Push(rows, kMiddleMm);
  Push(rows, kFarMm);
  Push(rows, kPaddingMm);

  std::vector<std::uint8_t> bgr;
  heatmap.Draw(rows, 2, 2, kPaddedStep, bgr);

  ASSERT_EQ(bgr.size(), std::size_t{12});
  const auto pixel = [&bgr](const std::size_t t_index) {
    return Bgr{bgr[t_index * 3], bgr[t_index * 3 + 1], bgr[t_index * 3 + 2]};
  };
  EXPECT_EQ(pixel(0), heatmap.Colour(0));
  EXPECT_EQ(pixel(1), heatmap.Colour(300));
  EXPECT_EQ(pixel(2), heatmap.Colour(2150));
  EXPECT_EQ(pixel(3), heatmap.Colour(4000));
}

TEST(DepthHeatmap, RefusesAPictureShorterThanItSays) {
  const DepthHeatmap heatmap{kNear, kFar};
  std::vector<std::uint8_t> bgr;
  const std::vector<std::uint8_t> rows(7);
  EXPECT_THROW(heatmap.Draw(rows, 2, 2, 4, bgr), std::invalid_argument);
  EXPECT_THROW(heatmap.Draw(rows, 2, 1, 3, bgr), std::invalid_argument);
}

TEST(FrameConverter, ColourGoesThroughUntouched) {
  FrameConverter converter{kNear, kFar};
  const std::vector<std::uint8_t> data{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
  const auto frame =
      converter.Convert({.width = 2, .height = 2, .step = 6, .encoding = "rgb8", .big_endian = false, .data = data});
  EXPECT_EQ(frame.pixel_format, "rgb24");
  ASSERT_EQ(frame.bytes.size(), data.size());
  // The same bytes, not a copy of them.
  EXPECT_EQ(frame.bytes.data(), data.data());
}

TEST(FrameConverter, ColourLosesThePaddingOfItsRows) {
  FrameConverter converter{kNear, kFar};
  const std::vector<std::uint8_t> data{1, 2, 3, 99, 4, 5, 6, 99};
  const auto frame =
      converter.Convert({.width = 1, .height = 2, .step = 4, .encoding = "rgb8", .big_endian = false, .data = data});
  EXPECT_EQ(std::vector<std::uint8_t>(frame.bytes.begin(), frame.bytes.end()),
            (std::vector<std::uint8_t>{1, 2, 3, 4, 5, 6}));
}

TEST(FrameConverter, DepthBecomesAHeatmap) {
  FrameConverter converter{kNear, kFar};
  const DepthHeatmap heatmap{kNear, kFar};
  std::vector<std::uint8_t> data;
  Push(data, 0);
  Push(data, kOneMetreMm);
  const auto frame =
      converter.Convert({.width = 2, .height = 1, .step = 4, .encoding = "16UC1", .big_endian = false, .data = data});
  EXPECT_EQ(frame.pixel_format, "bgr24");
  ASSERT_EQ(frame.bytes.size(), std::size_t{6});
  EXPECT_EQ((Bgr{frame.bytes[0], frame.bytes[1], frame.bytes[2]}), heatmap.Colour(0));
  EXPECT_EQ((Bgr{frame.bytes[3], frame.bytes[4], frame.bytes[5]}), heatmap.Colour(1000));
}

TEST(FrameConverter, RefusesWhatItCannotDraw) {
  FrameConverter converter{kNear, kFar};
  const std::vector<std::uint8_t> data(12);
  EXPECT_THROW((void)converter.Convert(
                   {.width = 2, .height = 2, .step = 6, .encoding = "rgb8", .big_endian = true, .data = data}),
               std::invalid_argument);
  EXPECT_THROW((void)converter.Convert(
                   {.width = 2, .height = 2, .step = 6, .encoding = "bgr8", .big_endian = false, .data = data}),
               std::invalid_argument);
  EXPECT_THROW((void)converter.Convert(
                   {.width = 0, .height = 2, .step = 6, .encoding = "rgb8", .big_endian = false, .data = data}),
               std::invalid_argument);
  EXPECT_THROW((void)converter.Convert(
                   {.width = 2, .height = 2, .step = 5, .encoding = "rgb8", .big_endian = false, .data = data}),
               std::invalid_argument);
  EXPECT_THROW((void)converter.Convert(
                   {.width = 2, .height = 3, .step = 6, .encoding = "rgb8", .big_endian = false, .data = data}),
               std::invalid_argument);
}

}  // namespace

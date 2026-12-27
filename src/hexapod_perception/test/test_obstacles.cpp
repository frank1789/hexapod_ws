/**
 * @file test_obstacles.cpp
 * @brief The parts of a depth picture with something near in them.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <vector>

#include "hexapod_perception/obstacles.h"

namespace {

using hexapod::perception::Obstacle;
using hexapod::perception::ObstacleGrid;
using hexapod::perception::ObstacleSettings;
using hexapod::perception::PictureView;
using hexapod::perception::ToFields;

constexpr unsigned kLowByte{0xFFU};
constexpr unsigned kBitsInByte{8U};
constexpr std::size_t kBytesInPixel{2};
/** @brief A byte of padding: two of them read as a pixel are 257 mm, which is near. */
constexpr std::uint8_t kPadding{0x01};
constexpr std::size_t kPaddingBytes{6};

constexpr double kLimitM{0.6};
constexpr std::uint16_t kLimitMm{600};
constexpr std::uint16_t kJustInsideMm{599};
constexpr std::uint16_t kWallMm{400};
constexpr double kWallM{0.4};
constexpr std::uint16_t kNearerMm{200};
constexpr double kNearerM{0.2};
constexpr std::uint16_t kFarMm{2000};
constexpr std::uint16_t kSpeckleMm{1};
constexpr std::uint16_t kNoData{0};

/** @brief A picture of sixteen by twelve under a grid of four by three: cells of four by four, sixteen pixels. */
constexpr std::size_t kWidth{16};
constexpr std::size_t kHeight{12};
constexpr std::size_t kColumns{4};
constexpr std::size_t kRows{3};
constexpr std::size_t kCell{4};
/** @brief Four pixels of the sixteen in a cell. */
constexpr double kQuarter{0.25};
constexpr double kHalf{0.5};
/** @brief The cell in the third column of the second row. */
constexpr std::size_t kCellX{8};
constexpr std::size_t kCellY{4};

/** @brief A picture the grid does not divide: columns end at 2, 5, 7, 10 and rows at 2, 4, 7. */
constexpr std::size_t kOddWidth{10};
constexpr std::size_t kOddHeight{7};
constexpr std::size_t kOddLastX{7};
constexpr std::size_t kOddLastY{4};
constexpr std::size_t kOddLastSide{3};
constexpr std::size_t kOddSecondX{2};

/** @brief The preview of the camera under the grid a node starts with: cells of 53 by 40. */
constexpr std::size_t kPreviewWidth{424};
constexpr std::size_t kPreviewHeight{240};
constexpr std::size_t kPreviewCellWidth{53};
constexpr std::size_t kPreviewCellHeight{40};
constexpr std::size_t kPreviewCellX{159};
constexpr std::size_t kPreviewCellY{80};

constexpr double kBeyondTheCamera{100.0};

/** @brief A depth picture at one distance, with things put in it. */
class Scene {
 public:
  Scene(const std::size_t t_width, const std::size_t t_height, const std::uint16_t t_millimetres,
        const std::size_t t_padding = 0)
      : width_{t_width},
        height_{t_height},
        step_{t_width * kBytesInPixel + t_padding},
        data_(step_ * t_height, kPadding) {
    Fill(0, 0, t_width, t_height, t_millimetres);
  }

  /** @brief A rectangle of pixels at one distance. */
  void Fill(const std::size_t t_x, const std::size_t t_y, const std::size_t t_width, const std::size_t t_height,
            const std::uint16_t t_millimetres) {
    for (std::size_t row = t_y; row < t_y + t_height; ++row) {
      for (std::size_t column = t_x; column < t_x + t_width; ++column) {
        data_[row * step_ + column * kBytesInPixel] = static_cast<std::uint8_t>(t_millimetres & kLowByte);
        data_[row * step_ + column * kBytesInPixel + 1] = static_cast<std::uint8_t>(t_millimetres >> kBitsInByte);
      }
    }
  }

  [[nodiscard]] PictureView View() const {
    return {.width = width_, .height = height_, .step = step_, .encoding = "16UC1", .big_endian = false, .data = data_};
  }

 private:
  std::size_t width_;
  std::size_t height_;
  std::size_t step_;
  std::vector<std::uint8_t> data_;
};

/** @brief The grid of four by three with a limit of 0.6 m. */
ObstacleGrid Grid(const double t_fraction) {
  return ObstacleGrid{{.distance_m = kLimitM, .fraction = t_fraction, .columns = kColumns, .rows = kRows}};
}

TEST(ObstacleGrid, ASceneWithNothingNearHasNoObstacle) {
  const Scene scene{kWidth, kHeight, kFarMm};
  EXPECT_TRUE(Grid(kQuarter).Find(scene.View()).empty());
}

TEST(ObstacleGrid, AWallFillingOneCellIsThatCellAtItsDistance) {
  Scene scene{kWidth, kHeight, kFarMm};
  scene.Fill(kCellX, kCellY, kCell, kCell, kWallMm);
  const auto found = Grid(kQuarter).Find(scene.View());
  ASSERT_EQ(found.size(), std::size_t{1});
  EXPECT_EQ(found[0].x, kCellX);
  EXPECT_EQ(found[0].y, kCellY);
  EXPECT_EQ(found[0].width, kCell);
  EXPECT_EQ(found[0].height, kCell);
  EXPECT_DOUBLE_EQ(found[0].distance_m, kWallM);
}

TEST(ObstacleGrid, ObstaclesComeRowByRowFromTheTopLeft) {
  Scene scene{kWidth, kHeight, kFarMm};
  scene.Fill(kCellX, kCellY, kCell, kCell, kWallMm);
  scene.Fill(0, 0, kCell, kCell, kNearerMm);
  const auto found = Grid(kQuarter).Find(scene.View());
  ASSERT_EQ(found.size(), std::size_t{2});
  EXPECT_EQ(found[0].x, std::size_t{0});
  EXPECT_EQ(found[0].y, std::size_t{0});
  EXPECT_DOUBLE_EQ(found[0].distance_m, kNearerM);
  EXPECT_EQ(found[1].x, kCellX);
  EXPECT_EQ(found[1].y, kCellY);
  EXPECT_DOUBLE_EQ(found[1].distance_m, kWallM);
}

TEST(ObstacleGrid, ASpeckleDoesNotMakeAnObstacle) {
  Scene scene{kWidth, kHeight, kFarMm};
  scene.Fill(kCellX, kCellY, 1, 1, kSpeckleMm);
  EXPECT_TRUE(Grid(kQuarter).Find(scene.View()).empty());
}

TEST(ObstacleGrid, ASpeckleDoesNotSetTheDistanceOfAWall) {
  Scene scene{kWidth, kHeight, kFarMm};
  scene.Fill(kCellX, kCellY, kCell, kCell, kWallMm);
  scene.Fill(kCellX + 1, kCellY + 1, 1, 1, kSpeckleMm);
  const auto found = Grid(kQuarter).Find(scene.View());
  ASSERT_EQ(found.size(), std::size_t{1});
  EXPECT_DOUBLE_EQ(found[0].distance_m, kWallM);
}

TEST(ObstacleGrid, TheDistanceIsThatOfThePixelWhichCompletesTheShare) {
  // A quarter of sixteen pixels is four. Three nearer ones are not enough to
  // be the distance; with a fourth they are.
  Scene scene{kWidth, kHeight, kFarMm};
  scene.Fill(kCellX, kCellY, kCell, kCell, kWallMm);
  scene.Fill(kCellX, kCellY, 3, 1, kNearerMm);
  auto found = Grid(kQuarter).Find(scene.View());
  ASSERT_EQ(found.size(), std::size_t{1});
  EXPECT_DOUBLE_EQ(found[0].distance_m, kWallM);

  scene.Fill(kCellX, kCellY, kCell, 1, kNearerMm);
  found = Grid(kQuarter).Find(scene.View());
  ASSERT_EQ(found.size(), std::size_t{1});
  EXPECT_DOUBLE_EQ(found[0].distance_m, kNearerM);
}

TEST(ObstacleGrid, FewerNearPixelsThanTheShareAreNoObstacle) {
  Scene scene{kWidth, kHeight, kFarMm};
  scene.Fill(kCellX, kCellY, 3, 1, kWallMm);
  EXPECT_TRUE(Grid(kQuarter).Find(scene.View()).empty());
  scene.Fill(kCellX, kCellY, kCell, 1, kWallMm);
  EXPECT_EQ(Grid(kQuarter).Find(scene.View()).size(), std::size_t{1});
}

TEST(ObstacleGrid, APixelAtTheLimitIsNotNear) {
  Scene scene{kWidth, kHeight, kFarMm};
  scene.Fill(kCellX, kCellY, kCell, kCell, kLimitMm);
  EXPECT_TRUE(Grid(kQuarter).Find(scene.View()).empty());
  scene.Fill(kCellX, kCellY, kCell, kCell, kJustInsideMm);
  EXPECT_EQ(Grid(kQuarter).Find(scene.View()).size(), std::size_t{1});
}

TEST(ObstacleGrid, PixelsWithoutDataAreNeverNear) {
  const Scene blind{kWidth, kHeight, kNoData};
  EXPECT_TRUE(Grid(kQuarter).Find(blind.View()).empty());
}

TEST(ObstacleGrid, PixelsWithoutDataCountAgainstTheShare) {
  // Half the cell is a wall and half is not resolved: the share is taken of
  // the whole cell, so it is an obstacle at a half and none above it.
  Scene scene{kWidth, kHeight, kFarMm};
  scene.Fill(kCellX, kCellY, kCell, kCell, kNoData);
  scene.Fill(kCellX, kCellY, kCell, 2, kWallMm);
  const auto found = Grid(kHalf).Find(scene.View());
  ASSERT_EQ(found.size(), std::size_t{1});
  EXPECT_DOUBLE_EQ(found[0].distance_m, kWallM);

  scene.Fill(kCellX, kCellY, 1, 1, kNoData);
  EXPECT_TRUE(Grid(kHalf).Find(scene.View()).empty());
}

TEST(ObstacleGrid, CellsOfAPictureTheGridDoesNotDivideStillCoverIt) {
  const Scene scene{kOddWidth, kOddHeight, kWallMm};
  const auto found = Grid(1.0).Find(scene.View());
  ASSERT_EQ(found.size(), kColumns * kRows);
  EXPECT_EQ(found[0].width, std::size_t{2});
  EXPECT_EQ(found[0].height, std::size_t{2});
  EXPECT_EQ(found[1].x, kOddSecondX);
  EXPECT_EQ(found[1].width, kOddLastSide);
  const Obstacle& last = found.back();
  EXPECT_EQ(last.x, kOddLastX);
  EXPECT_EQ(last.y, kOddLastY);
  EXPECT_EQ(last.width, kOddLastSide);
  EXPECT_EQ(last.height, kOddLastSide);
  EXPECT_EQ(last.x + last.width, kOddWidth);
  EXPECT_EQ(last.y + last.height, kOddHeight);
  const std::size_t pixels = std::accumulate(
      found.begin(), found.end(), std::size_t{0},
      [](const std::size_t t_sum, const Obstacle& t_cell) { return t_sum + t_cell.width * t_cell.height; });
  EXPECT_EQ(pixels, kOddWidth * kOddHeight);
}

TEST(ObstacleGrid, AnObstacleOnTheEdgeOfSuchAPictureIsFound) {
  Scene scene{kOddWidth, kOddHeight, kFarMm};
  scene.Fill(kOddLastX, kOddLastY, kOddLastSide, kOddLastSide, kWallMm);
  const auto found = Grid(1.0).Find(scene.View());
  ASSERT_EQ(found.size(), std::size_t{1});
  EXPECT_EQ(found[0].x, kOddLastX);
  EXPECT_EQ(found[0].y, kOddLastY);
  EXPECT_EQ(found[0].width, kOddLastSide);
  EXPECT_EQ(found[0].height, kOddLastSide);
}

TEST(ObstacleGrid, ThePaddingOfARowIsNotRead) {
  // The padding would read as 257 mm, near enough to fill every last column.
  const Scene scene{kWidth, kHeight, kFarMm, kPaddingBytes};
  EXPECT_TRUE(Grid(kQuarter).Find(scene.View()).empty());
}

TEST(ObstacleGrid, ThePreviewOfTheCameraIsCutInCellsOfFiftyThreeByForty) {
  Scene scene{kPreviewWidth, kPreviewHeight, kFarMm};
  scene.Fill(kPreviewCellX, kPreviewCellY, kPreviewCellWidth, kPreviewCellHeight, kWallMm);
  const auto found = ObstacleGrid{ObstacleSettings{}}.Find(scene.View());
  ASSERT_EQ(found.size(), std::size_t{1});
  EXPECT_EQ(found[0].x, kPreviewCellX);
  EXPECT_EQ(found[0].y, kPreviewCellY);
  EXPECT_EQ(found[0].width, kPreviewCellWidth);
  EXPECT_EQ(found[0].height, kPreviewCellHeight);
  EXPECT_DOUBLE_EQ(found[0].distance_m, kWallM);
}

TEST(ObstacleGrid, ALimitBeyondTheCameraTakesEveryPixelWithData) {
  const Scene scene{kWidth, kHeight, std::numeric_limits<std::uint16_t>::max()};
  ObstacleGrid grid{{.distance_m = kBeyondTheCamera, .fraction = 1.0, .columns = kColumns, .rows = kRows}};
  EXPECT_EQ(grid.Find(scene.View()).size(), kColumns * kRows);
}

TEST(ObstacleGrid, RefusesWhatIsNotADepthPicture) {
  const Scene scene{kWidth, kHeight, kWallMm};
  auto grid = Grid(kQuarter);

  auto colour = scene.View();
  colour.encoding = "rgb8";
  EXPECT_THROW((void)grid.Find(colour), std::invalid_argument);

  auto swapped = scene.View();
  swapped.big_endian = true;
  EXPECT_THROW((void)grid.Find(swapped), std::invalid_argument);

  auto short_rows = scene.View();
  short_rows.step = kWidth * kBytesInPixel - 1;
  EXPECT_THROW((void)grid.Find(short_rows), std::invalid_argument);

  auto short_data = scene.View();
  short_data.data = short_data.data.first(short_data.data.size() - 1);
  EXPECT_THROW((void)grid.Find(short_data), std::invalid_argument);
}

TEST(ObstacleGrid, RefusesAGridWithMoreCellsThanThePictureHasPixels) {
  const Scene narrow{kColumns - 1, kHeight, kWallMm};
  EXPECT_THROW((void)Grid(kQuarter).Find(narrow.View()), std::invalid_argument);
  const Scene low{kWidth, kRows - 1, kWallMm};
  EXPECT_THROW((void)Grid(kQuarter).Find(low.View()), std::invalid_argument);
  // One pixel a cell is the smallest picture the grid takes.
  const Scene smallest{kColumns, kRows, kWallMm};
  EXPECT_EQ(Grid(kQuarter).Find(smallest.View()).size(), kColumns * kRows);
}

TEST(ObstacleGrid, RefusesSettingsThatAreOutOfRange) {
  constexpr double kNotANumber{std::numeric_limits<double>::quiet_NaN()};
  constexpr double kEndless{std::numeric_limits<double>::infinity()};
  constexpr double kAboveOne{1.01};
  const auto with = [](const ObstacleSettings& t_settings) { return ObstacleGrid{t_settings}; };

  EXPECT_NO_THROW((void)with({}));
  EXPECT_NO_THROW((void)with({.distance_m = kLimitM, .fraction = 1.0, .columns = 1, .rows = 1}));

  EXPECT_THROW((void)with({.distance_m = kLimitM, .fraction = kQuarter, .columns = 0, .rows = kRows}),
               std::invalid_argument);
  EXPECT_THROW((void)with({.distance_m = kLimitM, .fraction = kQuarter, .columns = kColumns, .rows = 0}),
               std::invalid_argument);
  EXPECT_THROW((void)with({.distance_m = kLimitM, .fraction = 0.0, .columns = kColumns, .rows = kRows}),
               std::invalid_argument);
  EXPECT_THROW((void)with({.distance_m = kLimitM, .fraction = -kQuarter, .columns = kColumns, .rows = kRows}),
               std::invalid_argument);
  EXPECT_THROW((void)with({.distance_m = kLimitM, .fraction = kAboveOne, .columns = kColumns, .rows = kRows}),
               std::invalid_argument);
  EXPECT_THROW((void)with({.distance_m = kLimitM, .fraction = kNotANumber, .columns = kColumns, .rows = kRows}),
               std::invalid_argument);
  EXPECT_THROW((void)with({.distance_m = 0.0, .fraction = kQuarter, .columns = kColumns, .rows = kRows}),
               std::invalid_argument);
  EXPECT_THROW((void)with({.distance_m = -kLimitM, .fraction = kQuarter, .columns = kColumns, .rows = kRows}),
               std::invalid_argument);
  EXPECT_THROW((void)with({.distance_m = kNotANumber, .fraction = kQuarter, .columns = kColumns, .rows = kRows}),
               std::invalid_argument);
  EXPECT_THROW((void)with({.distance_m = kEndless, .fraction = kQuarter, .columns = kColumns, .rows = kRows}),
               std::invalid_argument);
}

TEST(ObstacleFields, KeepEveryObstacleInItsPlaceInEveryArray) {
  // Every number differs, so a field put in the array of another shows.
  const std::vector<Obstacle> obstacles{
      {.x = kPreviewCellX,
       .y = kPreviewCellY,
       .width = kPreviewCellWidth,
       .height = kPreviewCellHeight,
       .distance_m = kWallM},
      {.x = kOddLastX, .y = kOddLastY, .width = kOddLastSide, .height = kOddSecondX, .distance_m = kNearerM}};
  const auto fields = ToFields(obstacles);
  EXPECT_EQ(fields.x, (std::vector<std::uint32_t>{kPreviewCellX, kOddLastX}));
  EXPECT_EQ(fields.y, (std::vector<std::uint32_t>{kPreviewCellY, kOddLastY}));
  EXPECT_EQ(fields.width, (std::vector<std::uint32_t>{kPreviewCellWidth, kOddLastSide}));
  EXPECT_EQ(fields.height, (std::vector<std::uint32_t>{kPreviewCellHeight, kOddSecondX}));
  EXPECT_EQ(fields.distance_m, (std::vector<float>{static_cast<float>(kWallM), static_cast<float>(kNearerM)}));
}

TEST(ObstacleFields, NoObstacleIsFiveEmptyArrays) {
  const auto fields = ToFields({});
  EXPECT_TRUE(fields.x.empty());
  EXPECT_TRUE(fields.y.empty());
  EXPECT_TRUE(fields.width.empty());
  EXPECT_TRUE(fields.height.empty());
  EXPECT_TRUE(fields.distance_m.empty());
}

}  // namespace

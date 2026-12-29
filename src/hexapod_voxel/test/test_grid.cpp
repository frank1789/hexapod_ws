/**
 * @file test_grid.cpp
 * @brief Where the voxels end up, and how large a grid may get.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <stdexcept>

#include "hexapod_voxel/grid.h"

namespace {

using hexapod::voxel::Box;
using hexapod::voxel::Cell;
using hexapod::voxel::Grid;
using hexapod::voxel::GridFrame;

constexpr std::uint64_t kPlenty{1'000'000};

TEST(GridFrame, CoversTheBoxWithWholeVoxels) {
  const GridFrame frame = GridFrame::Covering({.min = {-0.03, 0.0, 0.11}, .max = {0.03, 0.2, 0.19}}, 0.05, kPlenty);
  EXPECT_EQ(frame.first, (Cell{-1, 0, 2}));
  EXPECT_EQ(frame.size, (Cell{2, 4, 2}));
}

TEST(GridFrame, ABoxOnTheLatticeGetsNoExtraVoxel) {
  // 0.3 / 0.1 is a little under 3, and 0.7 / 0.1 a little under 7.
  const GridFrame frame = GridFrame::Covering({.min = {0.3, 0.3, 0.3}, .max = {0.7, 0.6, 0.9}}, 0.1, kPlenty);
  EXPECT_EQ(frame.first, (Cell{3, 3, 3}));
  EXPECT_EQ(frame.size, (Cell{4, 3, 6}));
}

TEST(GridFrame, FindsTheCellOfAPointAndTheCornerOfACell) {
  const GridFrame frame{.voxel = 0.5, .first = {-2, 0, 4}, .size = {4, 4, 4}};
  EXPECT_EQ(frame.CellAt({-0.9, 0.6, 3.4}), (Cell{0, 1, 2}));
  EXPECT_EQ(frame.CellAt({-1.1, 0.0, 9.0}), (Cell{-1, 0, 14}));
  EXPECT_EQ(frame.CornerOf({1, 2, 3}), (hexapod::voxel::Vector3{-0.5, 1.0, 3.5}));
}

TEST(GridFrame, RefusesWhatCannotBeAGrid) {
  const Box box{.min = {0.0, 0.0, 0.0}, .max = {1.0, 1.0, 1.0}};
  const double nan = std::numeric_limits<double>::quiet_NaN();
  EXPECT_THROW(GridFrame::Covering(box, 0.0, kPlenty), std::invalid_argument);
  EXPECT_THROW(GridFrame::Covering(box, -0.1, kPlenty), std::invalid_argument);
  EXPECT_THROW(GridFrame::Covering(box, nan, kPlenty), std::invalid_argument);
  EXPECT_THROW(GridFrame::Covering({.min = {0, 0, 0}, .max = {1, 0, 1}}, 0.1, kPlenty), std::invalid_argument);
  EXPECT_THROW(GridFrame::Covering({.min = {0, nan, 0}, .max = {1, 1, 1}}, 0.1, kPlenty), std::invalid_argument);
  EXPECT_THROW(GridFrame::Covering({.min = {0, 0, 0}, .max = {1e12, 1, 1}}, 0.1, kPlenty), std::invalid_argument);
}

TEST(GridFrame, RefusesMoreVoxelsThanAllowed) {
  const Box box{.min = {0.0, 0.0, 0.0}, .max = {1.0, 1.0, 1.0}};
  EXPECT_EQ(hexapod::voxel::CountOf(GridFrame::Covering(box, 0.1, 1000).size), 1000U);
  EXPECT_THROW(GridFrame::Covering(box, 0.1, 999), std::invalid_argument);
  // The product of the three would not fit in 64 bits.
  EXPECT_THROW(GridFrame::Covering({.min = {0, 0, 0}, .max = {2e9, 2e9, 2e9}}, 1.0, kPlenty), std::invalid_argument);
}

TEST(Grid, KeepsOneValueForEachCell) {
  Grid<int> grid{{2, 3, 4}, 5};
  grid.At({1, 0, 0}) = 1;
  grid.At({0, 1, 0}) = 2;
  grid.At({0, 0, 1}) = 3;
  EXPECT_EQ(grid.count(), 24U);
  EXPECT_EQ(grid.values().at(1), 1);
  EXPECT_EQ(grid.values().at(2), 2);
  EXPECT_EQ(grid.values().at(6), 3);
  EXPECT_EQ(grid.At({1, 2, 3}), 5);
  EXPECT_THROW((void)grid.At({0, 0, 4}), std::out_of_range);
}

}  // namespace

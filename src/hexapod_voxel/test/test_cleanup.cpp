/**
 * @file test_cleanup.cpp
 * @brief Which specks go, which holes are filled, and what is left alone.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include "hexapod_voxel/cleanup.h"
#include "scene.h"

namespace {

using hexapod::voxel::Cell;
using hexapod::voxel::FillHoles;
using hexapod::voxel::Mask;
using hexapod::voxel::RemoveIslands;
using hexapod::voxel::test::ClosedRoom;
using hexapod::voxel::test::Fill;

constexpr Cell kSize{9, 9, 9};

TEST(Cleanup, RemovesOnlyGroupsUpToTheSizeGiven) {
  Mask solid{kSize};
  Fill(solid, {0, 0, 0}, {1, 1, 1}, 1);      // 1 voxel
  Fill(solid, {4, 4, 4}, {5, 4 + 2, 5}, 1);  // 2
  Fill(solid, {7, 0, 0}, {8, 1, 3}, 1);      // 3
  EXPECT_EQ(RemoveIslands(solid, 0), 0U);
  EXPECT_EQ(CountSet(solid), 6U);
  EXPECT_EQ(RemoveIslands(solid, 2), 3U);
  EXPECT_EQ(CountSet(solid), 3U);
  EXPECT_EQ(solid.At({7, 0, 2}), 1);
}

TEST(Cleanup, VoxelsThatShareOnlyAnEdgeAreApart) {
  Mask solid{kSize};
  solid.At({3, 3, 3}) = 1;
  solid.At({4, 4, 3}) = 1;
  EXPECT_EQ(RemoveIslands(solid, 1), 2U);
}

TEST(Cleanup, AGroupIsCountedAlongEveryAxis) {
  Mask solid{kSize};
  // A path of 7 that turns through x, y and z.
  for (const Cell& cell :
       {Cell{1, 1, 1}, Cell{2, 1, 1}, Cell{2, 2, 1}, Cell{2, 2, 2}, Cell{1, 2, 2}, Cell{1, 1, 2}, Cell{1, 1, 3}}) {
    solid.At(cell) = 1;
  }
  EXPECT_EQ(RemoveIslands(solid, 6), 0U);
  EXPECT_EQ(RemoveIslands(solid, 7), 7U);
}

TEST(Cleanup, FillsOnlyHolesUpToTheSizeGiven) {
  Mask solid{kSize, 1};
  Fill(solid, {2, 2, 2}, {3, 3, 3}, 0);  // 1 voxel
  Fill(solid, {5, 5, 5}, {8, 6, 6}, 0);  // 3
  EXPECT_EQ(FillHoles(solid, 0), 0U);
  EXPECT_EQ(FillHoles(solid, 2), 1U);
  EXPECT_EQ(solid.At({2, 2, 2}), 1);
  EXPECT_EQ(solid.At({5, 5, 5}), 0);
  EXPECT_EQ(FillHoles(solid, 3), 3U);
}

TEST(Cleanup, AHoleThatReachesTheEdgeIsNotAHole) {
  for (const Cell& cell : {Cell{0, 4, 4}, Cell{8, 4, 4}, Cell{4, 0, 4}, Cell{4, 8, 4}, Cell{4, 4, 0}, Cell{4, 4, 8}}) {
    Mask solid{kSize, 1};
    solid.At(cell) = 0;
    EXPECT_EQ(FillHoles(solid, 5), 0U) << cell[0] << cell[1] << cell[2];
  }
}

TEST(Cleanup, APinHoleThroughAWallIsPartOfTheAir) {
  Mask solid = ClosedRoom(kSize);
  solid.At({0, 4, 4}) = 0;
  EXPECT_EQ(FillHoles(solid, 1), 0U);
}

}  // namespace

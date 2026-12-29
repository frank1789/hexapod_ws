/**
 * @file test_carve.cpp
 * @brief Thickening, the exterior and the carve, on grids whose result is known.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "hexapod_voxel/carve.h"
#include "hexapod_voxel/exterior.h"
#include "hexapod_voxel/morphology.h"
#include "scene.h"

namespace {

using hexapod::voxel::Beyond;
using hexapod::voxel::CapsuleReach;
using hexapod::voxel::Carve;
using hexapod::voxel::Cell;
using hexapod::voxel::Contains;
using hexapod::voxel::Dilate;
using hexapod::voxel::FindExterior;
using hexapod::voxel::Mask;
using hexapod::voxel::UpAxis;
using hexapod::voxel::test::CellsOf;
using hexapod::voxel::test::ClosedRoom;
using hexapod::voxel::test::Fill;
using hexapod::voxel::test::kDoorHeight;
using hexapod::voxel::test::kFirstRoom;
using hexapod::voxel::test::kSecondRoom;
using hexapod::voxel::test::TwoRooms;

constexpr Cell kReach{2, 2, 2};  // the capsule is 5 voxels wide and high
constexpr Cell kSeed{5, 5, 4};

Mask Noise(const Cell& t_size, double t_share, std::mt19937& t_random) {
  std::bernoulli_distribution solid{t_share};
  Mask mask{t_size};
  std::ranges::generate(mask.values(), [&] { return static_cast<std::uint8_t>(solid(t_random) ? 1 : 0); });
  return mask;
}

/** @brief Whether any voxel within reach is set, those beyond the edge counting as asked. */
bool AnyWithin(const Mask& t_mask, const Cell& t_cell, const Cell& t_reach, bool t_beyond) {
  for (std::int32_t layer = t_cell[2] - t_reach[2]; layer <= t_cell[2] + t_reach[2]; ++layer) {
    for (std::int32_t row = t_cell[1] - t_reach[1]; row <= t_cell[1] + t_reach[1]; ++row) {
      for (std::int32_t column = t_cell[0] - t_reach[0]; column <= t_cell[0] + t_reach[0]; ++column) {
        const Cell near{column, row, layer};
        if (Contains(t_mask.size(), near) ? t_mask.At(near) != 0 : t_beyond) {
          return true;
        }
      }
    }
  }
  return false;
}

TEST(Dilate, AgreesWithBruteForce) {
  std::mt19937 random{3};
  const Cell size{9, 7, 8};
  for (const Cell& reach : {Cell{0, 0, 0}, Cell{1, 0, 0}, Cell{0, 2, 0}, Cell{0, 0, 3}, Cell{2, 1, 1}, Cell{9, 9, 9}}) {
    for (const Beyond beyond : {Beyond::kUnset, Beyond::kSet}) {
      const Mask mask = Noise(size, 0.02, random);
      const Mask thick = Dilate(mask, reach, beyond);
      for (const auto& cell : CellsOf(size)) {
        ASSERT_EQ(thick.At(cell) != 0, AnyWithin(mask, cell, reach, beyond == Beyond::kSet))
            << cell[0] << ' ' << cell[1] << ' ' << cell[2];
      }
    }
  }
}

TEST(Dilate, RefusesANegativeReach) {
  EXPECT_THROW(Dilate(Mask{{2, 2, 2}}, {0, -1, 0}, Beyond::kUnset), std::invalid_argument);
}

TEST(CapsuleReach, RoundsUpAndPutsTheHeightOnTheUpAxis) {
  // The hexapod at 2 cm: 0.24 / 0.02 is exactly 12 voxels, 0.125 / 0.02 is 6.25.
  EXPECT_EQ(CapsuleReach(0.24, 0.25, 0.02, UpAxis::kPlusZ), (Cell{12, 12, 7}));
  EXPECT_EQ(CapsuleReach(0.24, 0.25, 0.02, UpAxis::kPlusY), (Cell{12, 7, 12}));
  EXPECT_EQ(CapsuleReach(0.24, 0.25, 0.02, UpAxis::kMinusY), (Cell{12, 7, 12}));
  // 0.3 / 0.1 is a little under 3 in binary and 0.6 / 0.2 too: still 3.
  EXPECT_EQ(CapsuleReach(0.3, 0.6, 0.1, UpAxis::kPlusZ), (Cell{3, 3, 3}));
  EXPECT_EQ(CapsuleReach(0.01, 0.01, 0.1, UpAxis::kPlusZ), (Cell{1, 1, 1}));
}

TEST(CapsuleReach, RefusesLengthsThatCannotBe) {
  EXPECT_THROW(CapsuleReach(0.0, 0.2, 0.1, UpAxis::kPlusZ), std::invalid_argument);
  EXPECT_THROW(CapsuleReach(0.2, -1.0, 0.1, UpAxis::kPlusZ), std::invalid_argument);
  EXPECT_THROW(CapsuleReach(std::nan(""), 0.2, 0.1, UpAxis::kPlusZ), std::invalid_argument);
  EXPECT_THROW(CapsuleReach(1e30, 0.2, 0.1, UpAxis::kPlusZ), std::invalid_argument);
}

TEST(Carve, FillsAnEmptyRoomToItsWalls) {
  const Mask solid = ClosedRoom({14, 13, 10});
  const Mask free = Carve(solid, kSeed, kReach);
  EXPECT_EQ(CountSet(free), kFirstRoom);
  for (const auto& cell : CellsOf(solid.size())) {
    ASSERT_NE(free.At(cell), solid.At(cell)) << cell[0] << ' ' << cell[1] << ' ' << cell[2];
  }
}

TEST(Carve, ADoorwayNarrowerThanTheCapsuleIsClosed) {
  const Mask free = Carve(TwoRooms(4), kSeed, kReach);
  EXPECT_EQ(CountSet(free), kFirstRoom);
  EXPECT_EQ(free.At({13, 5, 3}), 0);
}

TEST(Carve, ADoorwayAsWideAsTheCapsuleIsOpen) {
  const Mask free = Carve(TwoRooms(5), kSeed, kReach);
  EXPECT_EQ(CountSet(free), kFirstRoom + kSecondRoom + (5U * kDoorHeight));
}

TEST(Carve, ADoorwayLowerThanTheCapsuleIsClosed) {
  // Six voxels high: enough for a reach of 2 and not for one of 3.
  EXPECT_EQ(CountSet(Carve(TwoRooms(5), kSeed, {2, 2, 3})), kFirstRoom);
}

TEST(Carve, GoesAroundAPillar) {
  Mask solid = ClosedRoom({22, 21, 10});
  Fill(solid, {10, 9, 1}, {12, 11, 9}, 1);
  const Mask free = Carve(solid, {4, 4, 4}, kReach);
  EXPECT_EQ(CountSet(free), (20U * 19U * 8U) - (2U * 2U * 8U));
  EXPECT_EQ(free.At({9, 9, 4}), 1);
  EXPECT_EQ(free.At({10, 9, 4}), 0);
}

TEST(Carve, DoesNotPassAThinWall) { EXPECT_EQ(CountSet(Carve(TwoRooms(0), kSeed, kReach)), kFirstRoom); }

TEST(Carve, TheEdgeOfTheGridIsAWall) {
  EXPECT_EQ(CountSet(Carve(Mask{{8, 7, 6}}, {3, 3, 3}, kReach)), 8U * 7U * 6U);
  EXPECT_THROW(Carve(Mask{{8, 7, 6}}, {1, 3, 3}, kReach), std::invalid_argument);
}

/** @brief The complaint about a seed, or nothing if it was taken. */
std::string Complaint(const Mask& t_solid, const Cell& t_seed) {
  try {
    Carve(t_solid, t_seed, kReach);
  } catch (const std::invalid_argument& error) {
    return error.what();
  }
  return {};
}

TEST(Carve, SaysWhatIsWrongWithASeed) {
  const Mask solid = ClosedRoom({14, 13, 10});
  EXPECT_NE(Complaint(solid, {0, 5, 5}).find("solid"), std::string::npos);
  EXPECT_NE(Complaint(solid, {2, 5, 5}).find("fit"), std::string::npos);
  EXPECT_NE(Complaint(solid, {14, 5, 5}).find("outside"), std::string::npos);
  EXPECT_NE(Complaint(solid, {5, -1, 5}).find("outside"), std::string::npos);
  EXPECT_EQ(Complaint(solid, {3, 3, 3}), "");
}

/** @brief The carve the slow way: walk the centre step by step, then cover what the capsule covers. */
Mask ByWalking(const Mask& t_solid, const Cell& t_seed, const Cell& t_reach) {
  std::set<Cell> centres{t_seed};
  std::vector<Cell> waiting{t_seed};
  while (!waiting.empty()) {
    const Cell from = waiting.back();
    waiting.pop_back();
    for (std::size_t axis = 0; axis < 3; ++axis) {
      for (const std::int32_t step : {-1, 1}) {
        Cell next = from;
        next.at(axis) += step;
        if (!AnyWithin(t_solid, next, t_reach, true) && centres.insert(next).second) {
          waiting.push_back(next);
        }
      }
    }
  }
  Mask free{t_solid.size()};
  for (const auto& centre : centres) {
    Fill(free, {centre[0] - t_reach[0], centre[1] - t_reach[1], centre[2] - t_reach[2]},
         {centre[0] + t_reach[0] + 1, centre[1] + t_reach[1] + 1, centre[2] + t_reach[2] + 1}, 1);
  }
  return free;
}

TEST(Carve, AgreesWithWalkingStepByStep) {
  std::mt19937 random{11};
  const Cell size{16, 15, 14};
  const Cell reach{1, 1, 1};
  int carved = 0;
  for (int round = 0; round < 60; ++round) {
    Mask solid = Noise(size, 0.03, random);
    Fill(solid, {6, 6, 6}, {9, 9, 9}, 0);  // room for the capsule at the seed
    const Mask free = Carve(solid, {7, 7, 7}, reach);
    ASSERT_EQ(free.values(), ByWalking(solid, {7, 7, 7}, reach).values()) << "round " << round;
    carved += CountSet(free) > 27 ? 1 : 0;
  }
  EXPECT_GT(carved, 30);  // or the comparison would say little
}

/** @brief A closed room in the middle of open air, 5 voxels from every edge. */
Mask House() {
  Mask solid{{20, 20, 20}};
  Fill(solid, {5, 5, 5}, {15, 15, 15}, 1);
  Fill(solid, {6, 6, 6}, {14, 14, 14}, 0);
  return solid;
}

TEST(Exterior, IsEverythingAroundAClosedRoom) {
  const Mask exterior = FindExterior(House(), 2);
  EXPECT_EQ(CountSet(exterior), (20U * 20U * 20U) - (10U * 10U * 10U));
  EXPECT_EQ(exterior.At({5, 5, 5}), 0);
  EXPECT_EQ(exterior.At({4, 10, 10}), 1);
  EXPECT_EQ(exterior.At({10, 10, 10}), 0);
}

TEST(Exterior, ThickWallsKeepItFromLeakingThroughAPinHole) {
  Mask solid = House();
  solid.At({5, 10, 10}) = 0;
  EXPECT_EQ(FindExterior(solid, 1).At({10, 10, 10}), 0);
  EXPECT_EQ(FindExterior(solid, 0).At({10, 10, 10}), 1);  // not thickened, it leaks
}

TEST(Exterior, AGapWiderThanTwiceTheThicknessLetsItIn) {
  Mask solid = House();
  Fill(solid, {5, 8, 8}, {6, 10, 10}, 0);
  EXPECT_EQ(FindExterior(solid, 1).At({10, 10, 10}), 0);
  Fill(solid, {5, 8, 8}, {6, 11, 11}, 0);
  EXPECT_EQ(FindExterior(solid, 1).At({9, 9, 9}), 1);
}

TEST(Exterior, AlsoFillsTheAirBetweenTheWallAndTheEdgeOfTheGrid) {
  // The walls are the edge of the grid but for a notch as small as the thickness.
  Mask solid = ClosedRoom({14, 13, 10});
  Fill(solid, {0, 0, 0}, {2, 2, 10}, 0);
  Fill(solid, {2, 0, 0}, {3, 3, 10}, 1);
  Fill(solid, {0, 2, 0}, {3, 3, 10}, 1);
  const Mask exterior = FindExterior(solid, 3);
  EXPECT_EQ(CountSet(exterior), 2U * 2U * 10U);
}

TEST(Exterior, RefusesANegativeThickness) { EXPECT_THROW(FindExterior(House(), -1), std::invalid_argument); }

}  // namespace

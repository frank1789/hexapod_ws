/**
 * @file test_density.cpp
 * @brief The sum in each voxel, against values worked out by hand and by brute force.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <vector>

#include "hexapod_voxel/density.h"
#include "scene.h"

namespace {

using hexapod::voxel::AccumulateDensity;
using hexapod::voxel::BoundsOf;
using hexapod::voxel::Box;
using hexapod::voxel::Cell;
using hexapod::voxel::DensityRules;
using hexapod::voxel::Gaussian;
using hexapod::voxel::Grid;
using hexapod::voxel::GridFrame;
using hexapod::voxel::kDensityUnit;
using hexapod::voxel::Mask;
using hexapod::voxel::Threshold;
using hexapod::voxel::Vector3;
using hexapod::voxel::test::CellsOf;

constexpr float kHalfRoot{0.70710678F};

double SumAt(const std::vector<Gaussian>& t_splat, const GridFrame& t_frame, const Cell& t_cell,
             const DensityRules& t_rules = {}) {
  return AccumulateDensity(t_splat, t_frame, t_rules).sums.At(t_cell) / kDensityUnit;
}

TEST(Density, IsMeasuredAtThePointOfTheVoxelNearestToTheCentre) {
  // In the middle of voxel (1, 1, 1): 0.5 m to each side of it, and 1.5 to the next.
  const std::vector<Gaussian> splat{
      {.centre = {1.5F, 1.5F, 1.5F}, .scale = {1.0F, 1.0F, 1.0F}, .rotation = {1, 0, 0, 0}, .opacity = 0.5F}};
  const GridFrame frame{.voxel = 1.0, .first = {0, 0, 0}, .size = {6, 3, 3}};
  EXPECT_NEAR(SumAt(splat, frame, {1, 1, 1}), 0.5, 1e-4);
  EXPECT_NEAR(SumAt(splat, frame, {2, 1, 1}), 0.5 * std::exp(-0.125), 1e-4);
  EXPECT_NEAR(SumAt(splat, frame, {3, 1, 1}), 0.5 * std::exp(-1.125), 1e-4);
  EXPECT_NEAR(SumAt(splat, frame, {2, 2, 0}), 0.5 * std::exp(-0.375), 1e-4);
}

TEST(Density, StopsAtTheCutOff) {
  const std::vector<Gaussian> splat{
      {.centre = {0.5F, 0.5F, 0.5F}, .scale = {1.0F, 1.0F, 1.0F}, .rotation = {1, 0, 0, 0}, .opacity = 1.0F}};
  const GridFrame frame{.voxel = 1.0, .first = {0, 0, 0}, .size = {8, 1, 1}};
  EXPECT_NEAR(SumAt(splat, frame, {3, 0, 0}), std::exp(-3.125), 1e-4);  // 2.5 away
  EXPECT_EQ(SumAt(splat, frame, {4, 0, 0}), 0.0);                       // 3.5 away
  EXPECT_NEAR(SumAt(splat, frame, {4, 0, 0}, {.cutoff = 4.0}), std::exp(-6.125), 1e-4);
  EXPECT_EQ(SumAt(splat, frame, {3, 0, 0}, {.cutoff = 2.0}), 0.0);
}

TEST(Density, TurnsAGaussianTheWayItsQuaternionSays) {
  // Long along its own x, then a quarter of a turn about z: long along y.
  const std::vector<Gaussian> splat{{.centre = {5.5F, 5.5F, 5.5F},
                                     .scale = {2.0F, 0.1F, 0.1F},
                                     .rotation = {kHalfRoot, 0.0F, 0.0F, kHalfRoot},
                                     .opacity = 1.0F}};
  const GridFrame frame{.voxel = 1.0, .first = {0, 0, 0}, .size = {11, 11, 11}};
  EXPECT_NEAR(SumAt(splat, frame, {5, 8, 5}), std::exp(-0.5 * 1.25 * 1.25), 1e-4);
  EXPECT_EQ(SumAt(splat, frame, {8, 5, 5}), 0.0);
  EXPECT_EQ(SumAt(splat, frame, {5, 5, 8}), 0.0);
}

TEST(Density, TellsATurnFromTheOppositeTurn) {
  // An eighth of a turn about z, to the left: along x = y and not along x = -y.
  const auto half = static_cast<float>(std::acos(-1.0) / 8.0);
  const std::vector<Gaussian> splat{{.centre = {5.5F, 5.5F, 0.5F},
                                     .scale = {2.0F, 0.1F, 0.1F},
                                     .rotation = {std::cos(half), 0.0F, 0.0F, std::sin(half)},
                                     .opacity = 1.0F}};
  const GridFrame frame{.voxel = 1.0, .first = {0, 0, 0}, .size = {11, 11, 1}};
  EXPECT_GT(SumAt(splat, frame, {7, 7, 0}), 0.5);
  EXPECT_EQ(SumAt(splat, frame, {7, 3, 0}), 0.0);
}

TEST(Density, AddsUpAndDoesNotDependOnTheOrder) {
  std::mt19937 random{7};
  std::uniform_real_distribution<float> place{0.0F, 1.0F};
  std::vector<Gaussian> splat;
  splat.reserve(300);
  for (int count = 0; count < 300; ++count) {
    splat.push_back({.centre = {place(random), place(random), place(random)},
                     .scale = {0.05F, 0.1F, 0.02F},
                     .rotation = {1, 0, 0, 0},
                     .opacity = place(random)});
  }
  const GridFrame frame{.voxel = 0.1, .first = {0, 0, 0}, .size = {10, 10, 10}};
  const auto once = AccumulateDensity(splat, frame, {});
  std::ranges::shuffle(splat, random);
  EXPECT_EQ(once.sums.values(), AccumulateDensity(splat, frame, {}).sums.values());

  auto twice = splat;
  twice.insert(twice.end(), splat.begin(), splat.end());
  const auto doubled = AccumulateDensity(twice, frame, {});
  EXPECT_GT(once.sums.At({5, 5, 5}), 0U);
  EXPECT_EQ(doubled.additions, 2 * once.additions);
  EXPECT_EQ(doubled.sums.At({5, 5, 5}), 2 * once.sums.At({5, 5, 5}));
}

TEST(Density, LeavesOutGaussiansThatAreTooFaint) {
  std::vector<Gaussian> splat{hexapod::voxel::test::Dot({0, 0, 0}, 1.0)};
  splat[0].opacity = 0.02F;
  const GridFrame frame{.voxel = 1.0, .first = {0, 0, 0}, .size = {1, 1, 1}};
  EXPECT_GT(SumAt(splat, frame, {0, 0, 0}), 0.0);
  EXPECT_EQ(SumAt(splat, frame, {0, 0, 0}, {.min_opacity = 0.03}), 0.0);
}

/** @brief The same sums the slow way: every Gaussian against every voxel. */
std::vector<double> ByBruteForce(const std::vector<Gaussian>& t_splat, const GridFrame& t_frame, double t_cutoff) {
  std::vector<double> sums;
  for (const auto& cell : CellsOf(t_frame.size)) {
    const Vector3 low = t_frame.CornerOf(cell);
    double sum = 0.0;
    for (const auto& gaussian : t_splat) {
      Vector3 away{};
      for (std::size_t axis = 0; axis < 3; ++axis) {
        const double centre = gaussian.centre.at(axis);
        away.at(axis) = std::clamp(centre, low.at(axis), low.at(axis) + t_frame.voxel) - centre;
      }
      // Turned back by the conjugate: v + 2 w (q x v) + 2 q x (q x v), with q negated.
      const double real = gaussian.rotation[0];
      const Vector3 imaginary{-gaussian.rotation[1], -gaussian.rotation[2], -gaussian.rotation[3]};
      const auto cross = [](const Vector3& t_one, const Vector3& t_two) {
        return Vector3{(t_one[1] * t_two[2]) - (t_one[2] * t_two[1]), (t_one[2] * t_two[0]) - (t_one[0] * t_two[2]),
                       (t_one[0] * t_two[1]) - (t_one[1] * t_two[0])};
      };
      const Vector3 first = cross(imaginary, away);
      const Vector3 second = cross(imaginary, first);
      double squared = 0.0;
      for (std::size_t axis = 0; axis < 3; ++axis) {
        const double turned = away.at(axis) + (2.0 * real * first.at(axis)) + (2.0 * second.at(axis));
        squared += std::pow(turned / gaussian.scale.at(axis), 2);
      }
      if (squared <= t_cutoff * t_cutoff) {
        sum += gaussian.opacity * std::exp(-0.5 * squared);
      }
    }
    sums.push_back(sum);
  }
  return sums;
}

TEST(Density, AgreesWithBruteForceOnRandomGaussians) {
  std::mt19937 random{42};
  std::uniform_real_distribution<float> place{-0.4F, 1.4F};  // some lie outside of the grid
  std::uniform_real_distribution<float> log_scale{-6.0F, -1.0F};
  std::normal_distribution<float> part{0.0F, 1.0F};
  for (int round = 0; round < 40; ++round) {
    std::vector<Gaussian> splat;
    for (int count = 0; count < 5; ++count) {
      std::array<float, 4> turn{part(random), part(random), part(random), part(random)};
      const float length =
          std::sqrt((turn[0] * turn[0]) + (turn[1] * turn[1]) + (turn[2] * turn[2]) + (turn[3] * turn[3]));
      std::ranges::for_each(turn, [&](float& t_part) { t_part /= length; });
      splat.push_back({.centre = {place(random), place(random), place(random)},
                       .scale = {std::exp(log_scale(random)), std::exp(log_scale(random)), std::exp(log_scale(random))},
                       .rotation = turn,
                       .opacity = 0.7F});
    }
    const GridFrame frame{.voxel = 0.1, .first = {-1, 0, 1}, .size = {11, 10, 9}};
    const auto expected = ByBruteForce(splat, frame, 3.0);
    const auto density = AccumulateDensity(splat, frame, {});
    for (std::size_t index = 0; index < expected.size(); ++index) {
      ASSERT_NEAR(density.sums.values().at(index) / kDensityUnit, expected.at(index), 1e-4)
          << "round " << round << ", voxel " << index;
    }
  }
}

TEST(Density, BoundsReachOutToTheCutOffAlongTheAxesOfTheSplat) {
  std::vector<Gaussian> splat{{.centre = {1.0F, 2.0F, 3.0F},
                               .scale = {0.5F, 0.1F, 0.2F},
                               .rotation = {kHalfRoot, 0.0F, 0.0F, kHalfRoot},
                               .opacity = 0.5F}};
  Box box = BoundsOf(splat, {});
  EXPECT_NEAR(box.min[0], 1.0 - 0.3, 1e-5);
  EXPECT_NEAR(box.max[1], 2.0 + 1.5, 1e-5);
  EXPECT_NEAR(box.max[2], 3.0 + 0.6, 1e-5);

  splat.push_back(splat[0]);
  splat[1].centre[0] = -4.0F;
  EXPECT_NEAR(BoundsOf(splat, {}).min[0], -4.3, 1e-5);
  splat[1].opacity = 0.1F;
  EXPECT_NEAR(BoundsOf(splat, {.min_opacity = 0.2}).min[0], 0.7, 1e-5);
  EXPECT_THROW(BoundsOf(splat, {.min_opacity = 0.6}), std::invalid_argument);
  EXPECT_THROW(BoundsOf({}, {}), std::invalid_argument);
}

TEST(Density, RefusesACutOffThatIsNotAboveZero) {
  const GridFrame frame{.voxel = 1.0, .first = {0, 0, 0}, .size = {1, 1, 1}};
  EXPECT_THROW(AccumulateDensity({}, frame, {.cutoff = 0.0}), std::invalid_argument);
  EXPECT_THROW(AccumulateDensity({}, frame, {.cutoff = std::nan("")}), std::invalid_argument);
}

TEST(Threshold, FollowsTheOpacityOfTheSum) {
  // 1 - exp(-s) reaches 0.1 at s = 0.10536 and 0.5 at s = 0.69315.
  Grid<std::uint32_t> sums{{4, 1, 1}};
  sums.values() = {0, static_cast<std::uint32_t>(0.1053 * kDensityUnit),
                   static_cast<std::uint32_t>(0.1055 * kDensityUnit), static_cast<std::uint32_t>(0.7 * kDensityUnit)};
  EXPECT_EQ(Threshold(sums, 0.1).values(), (std::vector<std::uint8_t>{0, 0, 1, 1}));
  EXPECT_EQ(Threshold(sums, 0.5).values(), (std::vector<std::uint8_t>{0, 0, 0, 1}));
}

TEST(Threshold, NeverMakesAnEmptyVoxelSolid) {
  const Grid<std::uint32_t> sums{{1, 1, 1}, 0};
  EXPECT_EQ(CountSet(Threshold(sums, 1e-9)), 0U);
  EXPECT_THROW(Threshold(sums, 0.0), std::invalid_argument);
  EXPECT_THROW(Threshold(sums, 1.0), std::invalid_argument);
  EXPECT_THROW(Threshold(sums, std::nan("")), std::invalid_argument);
}

}  // namespace

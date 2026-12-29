/**
 * @file density.cc
 * @brief Implementation of the density and its threshold.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_voxel/density.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <stdexcept>
#include <vector>

namespace hexapod::voxel {

namespace {

double Dot(const Vector3& t_one, const Vector3& t_two) {
  return (t_one[0] * t_two[0]) + (t_one[1] * t_two[1]) + (t_one[2] * t_two[2]);
}

/** @brief The three axes of a Gaussian as unit vectors in the splat. */
std::array<Vector3, 3> AxesOf(const Gaussian& t_gaussian) {
  // The usual matrix of a unit quaternion, one column after the other.
  const auto twice = [&t_gaussian](std::size_t t_one, std::size_t t_two) {
    const double half = static_cast<double>(t_gaussian.rotation.at(t_one)) * t_gaussian.rotation.at(t_two);
    return half + half;
  };
  constexpr std::size_t kQw{0};
  constexpr std::size_t kQx{1};
  constexpr std::size_t kQy{2};
  constexpr std::size_t kQz{3};
  return {
      {{1.0 - twice(kQy, kQy) - twice(kQz, kQz), twice(kQx, kQy) + twice(kQw, kQz), twice(kQx, kQz) - twice(kQw, kQy)},
       {twice(kQx, kQy) - twice(kQw, kQz), 1.0 - twice(kQx, kQx) - twice(kQz, kQz), twice(kQy, kQz) + twice(kQw, kQx)},
       {twice(kQx, kQz) + twice(kQw, kQy), twice(kQy, kQz) - twice(kQw, kQx),
        1.0 - twice(kQx, kQx) - twice(kQy, kQy)}}};
}

/** @brief The box that just holds the ellipsoid at the cut-off. */
Box BoxOf(const Gaussian& t_gaussian, double t_cutoff) {
  const std::array<Vector3, 3> axes = AxesOf(t_gaussian);
  Box box;
  for (std::size_t axis = 0; axis < 3; ++axis) {
    Vector3 parts{};
    for (std::size_t own = 0; own < 3; ++own) {
      parts.at(own) = axes.at(own).at(axis) * t_gaussian.scale.at(own);
    }
    const double reach = t_cutoff * std::sqrt(Dot(parts, parts));
    box.min.at(axis) = t_gaussian.centre.at(axis) - reach;
    box.max.at(axis) = t_gaussian.centre.at(axis) + reach;
  }
  return box;
}

/** @brief The voxels along one axis that a Gaussian may touch, and how far each is from its centre. */
struct Stretch {
  std::size_t first{0};
  /** @brief From the centre to the nearest point of each voxel, never falling. */
  std::vector<double> offsets;

  void Set(double t_low, double t_high, double t_centre, const GridFrame& t_frame, std::size_t t_axis) {
    const double origin = t_frame.first.at(t_axis);
    const double last_cell = t_frame.size.at(t_axis) - 1.0;
    const double low = std::max(std::floor((t_low / t_frame.voxel) - origin), 0.0);
    const double high = std::min(std::floor((t_high / t_frame.voxel) - origin), last_cell);
    offsets.clear();
    if (low > high) {
      return;
    }
    first = static_cast<std::size_t>(low);
    const auto last = static_cast<std::size_t>(high);
    for (std::size_t cell = first; cell <= last; ++cell) {
      const double border = (origin + static_cast<double>(cell)) * t_frame.voxel;
      const double next = (origin + static_cast<double>(cell) + 1.0) * t_frame.voxel;
      offsets.push_back(std::clamp(t_centre, border, next) - t_centre);
    }
  }
};

/** @brief Adds Gaussians to a grid one after the other. */
class Accumulator {
 public:
  Accumulator(const GridFrame& t_frame, double t_cutoff)
      : density_{.sums = Grid<std::uint32_t>{t_frame.size}}, frame_{t_frame}, cutoff_{t_cutoff} {}

  void Add(const Gaussian& t_gaussian) {
    const Box box = BoxOf(t_gaussian, cutoff_);
    for (std::size_t axis = 0; axis < 3; ++axis) {
      along_.at(axis).Set(box.min.at(axis), box.max.at(axis), t_gaussian.centre.at(axis), frame_, axis);
      if (along_.at(axis).offsets.empty()) {
        return;
      }
    }
    // Divided by its scale, a distance along an axis counts standard deviations.
    std::array<Vector3, 3> axes = AxesOf(t_gaussian);
    for (std::size_t own = 0; own < 3; ++own) {
      for (double& part : axes.at(own)) {
        part /= t_gaussian.scale.at(own);
      }
    }
    const Vector3 per_x{axes[0][0], axes[1][0], axes[2][0]};
    const Vector3 per_y{axes[0][1], axes[1][1], axes[2][1]};
    const Vector3 per_z{axes[0][2], axes[1][2], axes[2][2]};
    const double weight = t_gaussian.opacity * kDensityUnit;

    for (std::size_t layer = 0; layer < along_[2].offsets.size(); ++layer) {
      for (std::size_t line = 0; line < along_[1].offsets.size(); ++line) {
        const double away_y = along_[1].offsets[line];
        const double away_z = along_[2].offsets[layer];
        const Vector3 at_centre{(per_y[0] * away_y) + (per_z[0] * away_z), (per_y[1] * away_y) + (per_z[1] * away_z),
                                (per_y[2] * away_y) + (per_z[2] * away_z)};
        const std::size_t row = density_.sums.IndexOf(
            {0, static_cast<std::int32_t>(along_[1].first + line), static_cast<std::int32_t>(along_[2].first + layer)});
        AddRow(row + along_[0].first, at_centre, per_x, weight);
      }
    }
  }

  Density Take() { return std::move(density_); }

 private:
  /** @brief One row along x, where the distance is |t_at_centre + offset · t_per_x|. */
  void AddRow(std::size_t t_start, const Vector3& t_at_centre, const Vector3& t_per_x, double t_weight) {
    const double slope = Dot(t_per_x, t_per_x);
    const double nearest = -Dot(t_at_centre, t_per_x) / slope;
    const Vector3 left{t_at_centre[0] + (nearest * t_per_x[0]), t_at_centre[1] + (nearest * t_per_x[1]),
                       t_at_centre[2] + (nearest * t_per_x[2])};
    const double squared_cutoff = cutoff_ * cutoff_;
    const double spare = squared_cutoff - Dot(left, left);
    if (spare < 0.0) {
      return;
    }
    // The offsets within reach are nearest ± half; they are in order, so they are
    // one piece of the row.
    const double half = std::sqrt(spare / slope);
    const std::vector<double>& offsets = along_[0].offsets;
    const auto begin = std::ranges::lower_bound(offsets, nearest - half);
    const auto end = std::upper_bound(begin, offsets.end(), nearest + half);
    std::vector<std::uint32_t>& sums = density_.sums.values();
    std::size_t cell = t_start + static_cast<std::size_t>(begin - offsets.begin());
    for (auto offset = begin; offset != end; ++offset, ++cell) {
      const double from_nearest = *offset - nearest;
      const double squared = squared_cutoff - spare + (from_nearest * from_nearest * slope);
      const auto added = static_cast<std::uint32_t>((t_weight * std::exp(-0.5 * squared)) + 0.5);
      // Past 65,535 whole Gaussians in one voxel the sum stays at its largest.
      sums[cell] += std::min(added, std::numeric_limits<std::uint32_t>::max() - sums[cell]);
    }
    density_.additions += static_cast<std::uint64_t>(end - begin);
  }

  Density density_;
  GridFrame frame_;
  double cutoff_;
  std::array<Stretch, 3> along_;
};

void Check(const DensityRules& t_rules) {
  if (!std::isfinite(t_rules.cutoff) || t_rules.cutoff <= 0.0) {
    throw std::invalid_argument(std::format("the cut-off has to be above zero, not {}", t_rules.cutoff));
  }
  if (!std::isfinite(t_rules.min_opacity)) {
    throw std::invalid_argument("the smallest opacity has to be a number");
  }
}

}  // namespace

Box BoundsOf(std::span<const Gaussian> t_gaussians, const DensityRules& t_rules) {
  Check(t_rules);
  constexpr double kFar{std::numeric_limits<double>::infinity()};
  Box bounds{.min = {kFar, kFar, kFar}, .max = {-kFar, -kFar, -kFar}};
  for (const Gaussian& gaussian : t_gaussians) {
    if (gaussian.opacity < t_rules.min_opacity) {
      continue;
    }
    const Box box = BoxOf(gaussian, t_rules.cutoff);
    for (std::size_t axis = 0; axis < 3; ++axis) {
      bounds.min.at(axis) = std::min(bounds.min.at(axis), box.min.at(axis));
      bounds.max.at(axis) = std::max(bounds.max.at(axis), box.max.at(axis));
    }
  }
  if (bounds.min[0] > bounds.max[0]) {
    throw std::invalid_argument("no Gaussian is left to make a grid from");
  }
  return bounds;
}

Density AccumulateDensity(std::span<const Gaussian> t_gaussians, const GridFrame& t_frame,
                          const DensityRules& t_rules) {
  Check(t_rules);
  Accumulator accumulator{t_frame, t_rules.cutoff};
  for (const Gaussian& gaussian : t_gaussians) {
    if (gaussian.opacity >= t_rules.min_opacity) {
      accumulator.Add(gaussian);
    }
  }
  return accumulator.Take();
}

Mask Threshold(const Grid<std::uint32_t>& t_sums, double t_opacity) {
  if (!std::isfinite(t_opacity) || t_opacity <= 0.0 || t_opacity >= 1.0) {
    throw std::invalid_argument(std::format("the opacity threshold has to be between 0 and 1, not {}", t_opacity));
  }
  // 1 - exp(-sum) >= t_opacity, solved for the sum.
  const double least = std::max(std::ceil(-std::log1p(-t_opacity) * kDensityUnit), 1.0);
  Mask solid{t_sums.size()};
  std::ranges::transform(t_sums.values(), solid.values().begin(),
                         [least](std::uint32_t t_sum) { return static_cast<std::uint8_t>(t_sum >= least ? 1 : 0); });
  return solid;
}

}  // namespace hexapod::voxel

/**
 * @file depth_heatmap.cc
 * @brief Depth in millimetres, drawn as a picture in false colour.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_perception/depth_heatmap.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace hexapod::perception {

namespace {

constexpr double kMillimetresInMetre{1000.0};
constexpr double kLastShade{255.0};
constexpr std::size_t kDistances{std::size_t{std::numeric_limits<std::uint16_t>::max()} + 1};
constexpr std::size_t kBytesInDepthPixel{2};
constexpr unsigned kBitsInByte{8};

/** @brief One channel of the JET ramp: a tent 1.5 high, centred on `t_peak`, cut to 0..1. */
std::uint8_t Channel(const double t_position, const double t_peak) {
  constexpr double kHeight{1.5};
  constexpr double kSlope{4.0};
  const double level = std::clamp(kHeight - std::abs(kSlope * t_position - t_peak), 0.0, 1.0);
  return static_cast<std::uint8_t>(std::lround(level * kLastShade));
}

/** @brief The colour of one of the 256 shades, 0 the nearest. */
Bgr Jet(const std::uint8_t t_shade) {
  constexpr double kBluePeak{1.0};
  constexpr double kGreenPeak{2.0};
  constexpr double kRedPeak{3.0};
  const double position = static_cast<double>(t_shade) / kLastShade;
  return {Channel(position, kBluePeak), Channel(position, kGreenPeak), Channel(position, kRedPeak)};
}

}  // namespace

DepthHeatmap::DepthHeatmap(const double t_near_m, const double t_far_m) : table_(kDistances) {
  if (!(t_near_m >= 0.0) || !(t_far_m > t_near_m)) {
    throw std::invalid_argument("the far end of the heatmap must be beyond the near end, and neither below zero");
  }
  const double near_mm = t_near_m * kMillimetresInMetre;
  const double far_mm = t_far_m * kMillimetresInMetre;
  const double shades_per_mm = kLastShade / (far_mm - near_mm);

  // Zero stays black: the first entry is left as the vector made it.
  for (std::size_t millimetres = 1; millimetres < kDistances; ++millimetres) {
    const double clipped = std::clamp(static_cast<double>(millimetres), near_mm, far_mm);
    table_[millimetres] = Jet(static_cast<std::uint8_t>((clipped - near_mm) * shades_per_mm));
  }
}

void DepthHeatmap::Draw(const std::span<const std::uint8_t> t_rows, const std::size_t t_width,
                        const std::size_t t_height, const std::size_t t_step, std::vector<std::uint8_t>& t_bgr) const {
  if (t_step < t_width * kBytesInDepthPixel) {
    throw std::invalid_argument("a row of the depth picture is shorter than its pixels");
  }
  if (t_rows.size() < t_step * t_height) {
    throw std::invalid_argument("the depth picture is shorter than its rows");
  }
  t_bgr.resize(t_width * t_height * std::tuple_size<Bgr>::value);

  auto out = t_bgr.begin();
  for (std::size_t row = 0; row < t_height; ++row) {
    const auto pixels = t_rows.subspan(row * t_step, t_width * kBytesInDepthPixel);
    for (std::size_t byte = 0; byte < pixels.size(); byte += kBytesInDepthPixel) {
      const auto millimetres =
          static_cast<std::uint16_t>(pixels[byte] | static_cast<unsigned>(pixels[byte + 1]) << kBitsInByte);
      out = std::ranges::copy(table_[millimetres], out).out;
    }
  }
}

}  // namespace hexapod::perception

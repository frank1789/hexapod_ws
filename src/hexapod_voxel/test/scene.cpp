/**
 * @file scene.cpp
 * @brief Writes a splat the way 3DGS trainers do, independently of the reader.
 *
 * SPDX-License-Identifier: MIT
 */

#include "scene.h"

#include <bit>
#include <cmath>
#include <format>

namespace hexapod::voxel::test {

namespace {

void Append(std::string& t_bytes, float t_value) {
  const auto bits = std::bit_cast<std::uint32_t>(t_value);
  for (unsigned int shift = 0; shift < 32; shift += 8) {
    t_bytes.push_back(static_cast<char>((bits >> shift) & 0xFFU));
  }
}

}  // namespace

std::string PlyOf(const std::vector<Gaussian>& t_splat) {
  std::string bytes = std::format(
      "ply\nformat binary_little_endian 1.0\nelement vertex {}\n"
      "property float x\nproperty float y\nproperty float z\n"
      "property float nx\nproperty float ny\nproperty float nz\n"
      "property float f_dc_0\nproperty float f_dc_1\nproperty float f_dc_2\n"
      "property float opacity\n"
      "property float scale_0\nproperty float scale_1\nproperty float scale_2\n"
      "property float rot_0\nproperty float rot_1\nproperty float rot_2\nproperty float rot_3\n"
      "end_header\n",
      t_splat.size());
  for (const auto& gaussian : t_splat) {
    for (const float coordinate : gaussian.centre) {
      Append(bytes, coordinate);
    }
    for (int unused = 0; unused < 6; ++unused) {
      Append(bytes, 7.0F);
    }
    Append(bytes, std::log(gaussian.opacity / (1.0F - gaussian.opacity)));
    for (const float scale : gaussian.scale) {
      Append(bytes, std::log(scale));
    }
    for (const float part : gaussian.rotation) {
      Append(bytes, part);
    }
  }
  return bytes;
}

}  // namespace hexapod::voxel::test

/**
 * @file main.cc
 * @brief Entry point of hexapod_voxelise.
 *
 * SPDX-License-Identifier: MIT
 */

#include <iostream>
#include <span>
#include <string_view>
#include <vector>

#include "hexapod_voxel/command_line.h"

int main(int argc, char** argv) {
  const std::span<char*> all{argv, static_cast<std::size_t>(argc)};
  const std::vector<std::string_view> arguments{all.begin() + (all.empty() ? 0 : 1), all.end()};
  return hexapod::voxel::RunVoxelise(arguments, std::cout, std::cerr);
}

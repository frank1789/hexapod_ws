/**
 * @file command_line.h
 * @brief The program hexapod_voxelise, as functions a test can call.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_VOXEL_COMMAND_LINE_H_
#define HEXAPOD_VOXEL_COMMAND_LINE_H_

#include <filesystem>
#include <ostream>
#include <span>
#include <string_view>

#include "hexapod_voxel/full_pass.h"

namespace hexapod::voxel {

struct Command {
  std::filesystem::path input;
  std::filesystem::path output;
  FullPassSettings settings;
};

/**
 * @brief Read the arguments, without the name of the program.
 * @throws std::invalid_argument for anything unknown, missing, given twice or
 * not a number
 */
Command ParseCommand(std::span<const std::string_view> t_arguments);

/**
 * @brief Run the program.
 * @return 0, 1 if a step failed, 2 if the arguments are wrong. The output file is
 * written only after every step has succeeded.
 */
int RunVoxelise(std::span<const std::string_view> t_arguments, std::ostream& t_out, std::ostream& t_error);

}  // namespace hexapod::voxel

#endif  // HEXAPOD_VOXEL_COMMAND_LINE_H_

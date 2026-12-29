/**
 * @file command_line.cc
 * @brief Implementation of the program.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_voxel/command_line.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <exception>
#include <format>
#include <new>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "hexapod_voxel/glb.h"

namespace hexapod::voxel {

namespace {

constexpr int kDone{0};
constexpr int kFailed{1};
constexpr int kWrongArguments{2};

constexpr std::string_view kUsage{
    "usage: hexapod_voxelise <in.ply> <out.glb> --seed <x,y,z> [options]\n"
    "\n"
    "Turns a map of Gaussian splats into a mesh for collisions and paths. Lengths are in\n"
    "metres, points in the frame of the splat. See doc/voxel.md.\n"
    "\n"
    "  --seed <x,y,z>              where the centre of the capsule starts, in free space\n"
    "  --voxel <m>                 size of a voxel (0.02)\n"
    "  --capsule-radius <m>        room the robot needs around its centre (0.24)\n"
    "  --capsule-height <m>        and from top to bottom (0.25)\n"
    "  --up <z|y|-y>               axis of the splat that points up (z)\n"
    "  --box <x,y,z,x,y,z>         lowest and highest corner of the part to use (all)\n"
    "  --cutoff <n>                standard deviations a Gaussian reaches (3)\n"
    "  --min-opacity <0..1>        leave out fainter Gaussians (0)\n"
    "  --opacity-threshold <0..1>  a voxel at least this opaque is solid (0.1)\n"
    "  --max-island <voxels>       remove floating groups up to this size (1)\n"
    "  --max-hole <voxels>         fill closed holes up to this size (1)\n"
    "  --exterior-thickness <m>    find the outside with walls this much thicker (0, off)\n"
    "  --max-voxels <n>            refuse a larger grid (268435456)\n"
    "  --help                      show this\n"
    "\n"
    "Exits 0 when the mesh is written, 1 if a step fails, 2 if the arguments are wrong.\n"};

template <typename Number>
Number Parse(std::string_view t_option, std::string_view t_text) {
  Number number{};
  const char* const end = t_text.data() + t_text.size();
  const auto [stop, error] = std::from_chars(t_text.data(), end, number);
  if (error != std::errc{} || stop != end) {
    throw std::invalid_argument(std::format("{} does not take '{}'", t_option, t_text));
  }
  return number;
}

double ParseReal(std::string_view t_option, std::string_view t_text) {
  const auto number = Parse<double>(t_option, t_text);
  if (!std::isfinite(number)) {
    throw std::invalid_argument(std::format("{} does not take '{}'", t_option, t_text));
  }
  return number;
}

/** @brief Numbers with a comma between them, exactly as many as asked for. */
template <std::size_t kCount>
std::array<double, kCount> ParseList(std::string_view t_option, std::string_view t_text) {
  if (static_cast<std::size_t>(std::ranges::count(t_text, ',')) + 1 != kCount) {
    throw std::invalid_argument(std::format("{} takes {} numbers with commas between them", t_option, kCount));
  }
  std::array<double, kCount> numbers{};
  for (double& number : numbers) {
    const std::size_t comma = std::min(t_text.find(','), t_text.size());
    number = ParseReal(t_option, t_text.substr(0, comma));
    t_text.remove_prefix(std::min(comma + 1, t_text.size()));
  }
  return numbers;
}

UpAxis ParseUp(std::string_view t_option, std::string_view t_text) {
  if (t_text == "z") {
    return UpAxis::kPlusZ;
  }
  if (t_text == "y") {
    return UpAxis::kPlusY;
  }
  if (t_text == "-y") {
    return UpAxis::kMinusY;
  }
  throw std::invalid_argument(std::format("{} takes z, y or -y, not '{}'", t_option, t_text));
}

/** @brief Whether the option was one of those with a single number, which is then stored. */
bool TakeNumber(std::string_view t_option, std::string_view t_value, FullPassSettings& t_settings) {
  using Real = std::pair<std::string_view, double*>;
  const std::array reals{Real{"--voxel", &t_settings.voxel},
                         Real{"--capsule-radius", &t_settings.capsule_radius},
                         Real{"--capsule-height", &t_settings.capsule_height},
                         Real{"--cutoff", &t_settings.density.cutoff},
                         Real{"--min-opacity", &t_settings.density.min_opacity},
                         Real{"--opacity-threshold", &t_settings.opacity_threshold},
                         Real{"--exterior-thickness", &t_settings.exterior_thickness}};
  for (const auto& [name, target] : reals) {
    if (name == t_option) {
      *target = ParseReal(t_option, t_value);
      return true;
    }
  }
  if (t_option == "--max-island") {
    t_settings.max_island = Parse<std::size_t>(t_option, t_value);
  } else if (t_option == "--max-hole") {
    t_settings.max_hole = Parse<std::size_t>(t_option, t_value);
  } else if (t_option == "--max-voxels") {
    t_settings.max_voxels = Parse<std::uint64_t>(t_option, t_value);
  } else {
    return false;
  }
  return true;
}

void TakeOption(std::string_view t_option, std::string_view t_value, FullPassSettings& t_settings) {
  if (t_option == "--seed") {
    t_settings.seed = ParseList<3>(t_option, t_value);
  } else if (t_option == "--box") {
    const auto [x_1, y_1, z_1, x_2, y_2, z_2] = ParseList<6>(t_option, t_value);
    t_settings.box = Box{.min = {x_1, y_1, z_1}, .max = {x_2, y_2, z_2}};
  } else if (t_option == "--up") {
    t_settings.up = ParseUp(t_option, t_value);
  } else if (!TakeNumber(t_option, t_value, t_settings)) {
    throw std::invalid_argument(std::format("the option {} is not known", t_option));
  }
}

void Voxelise(const Command& t_command, std::ostream& t_out) {
  std::error_code ignored;  // set when the output is not there yet, which is as it should be
  if (std::filesystem::equivalent(t_command.input, t_command.output, ignored)) {
    throw std::invalid_argument("the output would overwrite the input");
  }
  const auto print = [&t_out](std::string_view t_step, double t_seconds, const std::string& t_outcome) {
    t_out << std::format("{:<10}{:>9.3f} s   {}\n", t_step, t_seconds, t_outcome) << std::flush;
  };
  const auto since = [](std::chrono::steady_clock::time_point t_start) {
    return std::chrono::duration<double>{std::chrono::steady_clock::now() - t_start}.count();
  };

  const auto start = std::chrono::steady_clock::now();
  const std::vector<Gaussian> splat = ReadSplat(t_command.input);
  print("read", since(start), std::format("{} Gaussians", splat.size()));

  const FullPassResult result = RunFullPass(splat, t_command.settings, print);

  const auto writing = std::chrono::steady_clock::now();
  WriteGlb(t_command.output, result.mesh, t_command.settings.up);
  print("write", since(writing), std::format("{} bytes", std::filesystem::file_size(t_command.output)));
  print("total", since(start), t_command.output.string());
}

}  // namespace

Command ParseCommand(std::span<const std::string_view> t_arguments) {
  Command command;
  std::vector<std::string_view> given;
  std::vector<std::string_view> files;
  for (std::size_t at = 0; at < t_arguments.size(); ++at) {
    const std::string_view argument = t_arguments[at];
    if (!argument.starts_with("--")) {
      files.push_back(argument);
      continue;
    }
    if (at + 1 == t_arguments.size()) {
      throw std::invalid_argument(std::format("{} needs a value", argument));
    }
    if (std::ranges::find(given, argument) != given.end()) {
      throw std::invalid_argument(std::format("{} is given twice", argument));
    }
    given.push_back(argument);
    TakeOption(argument, t_arguments[++at], command.settings);
  }
  if (files.size() != 2) {
    throw std::invalid_argument(std::format("expected an input and an output file, got {} names", files.size()));
  }
  if (std::ranges::find(given, "--seed") == given.end()) {
    throw std::invalid_argument("--seed is missing: a point in the free space the robot is in");
  }
  command.input = files[0];
  command.output = files[1];
  return command;
}

int RunVoxelise(std::span<const std::string_view> t_arguments, std::ostream& t_out, std::ostream& t_error) {
  if (std::ranges::find(t_arguments, "--help") != t_arguments.end()) {
    t_out << kUsage;
    return kDone;
  }
  Command command;
  try {
    command = ParseCommand(t_arguments);
  } catch (const std::invalid_argument& error) {
    t_error << std::format("hexapod_voxelise: {}\n\n", error.what()) << kUsage;
    return kWrongArguments;
  }
  try {
    Voxelise(command, t_out);
  } catch (const std::bad_alloc&) {
    t_error << "hexapod_voxelise: out of memory: give a smaller --box or a larger --voxel\n";
    return kFailed;
  } catch (const std::exception& error) {
    t_error << std::format("hexapod_voxelise: {}\n", error.what());
    return kFailed;
  }
  return kDone;
}

}  // namespace hexapod::voxel

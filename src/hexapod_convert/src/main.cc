/**
 * @file main.cc
 * @brief Command line of hexapod_convert.
 *
 * SPDX-License-Identifier: MIT
 */

#include <cstdlib>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "hexapod_convert/mass_model.h"
#include "hexapod_convert/mesh_loader.h"
#include "hexapod_convert/package_paths.h"
#include "hexapod_convert/urdf_document.h"
#include "hexapod_convert/usd_export.h"

namespace {

using hexapod::convert::LinkMass;
using hexapod::convert::MassReport;
using hexapod::convert::MassRules;
using hexapod::convert::PackageLocator;
using hexapod::convert::UrdfDocument;

constexpr int kDefects{2};
constexpr double kGramsPerKilogram{1000.0};

constexpr std::string_view kUsage{
    "usage:\n"
    "  hexapod_convert check <model.urdf>\n"
    "      Lists the links whose mass or inertia no real body can have. Exits 2 if any.\n"
    "  hexapod_convert inertia <model.urdf> --rules <rules.json> [--output <out.urdf>]\n"
    "                  [--package <name>=<directory>]...\n"
    "      Derives mass, centre of mass and inertia of every link from its meshes. Prints\n"
    "      the result; writes the model only when --output is given, and <out.urdf> may be\n"
    "      <model.urdf>.\n"
    "  hexapod_convert usd <model.urdf> --output <out.usda> [--base floating|fixed]\n"
    "                  [--package <name>=<directory>]...\n"
    "      Writes the model as one USD text layer with the UsdPhysics schema. A fixed base\n"
    "      holds the robot to the world, as on a stand; floating, the default, lets it walk.\n"};

struct Options {
  std::filesystem::path urdf;
  std::optional<std::filesystem::path> rules;
  std::optional<std::filesystem::path> output;
  hexapod::convert::Base base{hexapod::convert::Base::kFloating};
  std::vector<std::pair<std::string, std::filesystem::path>> packages;
};

Options Parse(std::span<const std::string_view> t_arguments) {
  Options options;
  for (std::size_t at = 0; at < t_arguments.size(); ++at) {
    const std::string_view argument = t_arguments[at];
    const auto value = [&]() -> std::string_view {
      if (at + 1 >= t_arguments.size()) {
        throw std::invalid_argument(std::format("{} needs a value", argument));
      }
      return t_arguments[++at];
    };
    if (argument == "--rules") {
      options.rules = value();
    } else if (argument == "--output") {
      options.output = value();
    } else if (argument == "--base") {
      const std::string_view base = value();
      if (base != "floating" && base != "fixed") {
        throw std::invalid_argument("--base expects floating or fixed");
      }
      options.base = base == "fixed" ? hexapod::convert::Base::kFixed : hexapod::convert::Base::kFloating;
    } else if (argument == "--package") {
      const std::string_view pair = value();
      const std::size_t equals = pair.find('=');
      if (equals == std::string_view::npos || equals == 0 || equals + 1 == pair.size()) {
        throw std::invalid_argument("--package expects <name>=<directory>");
      }
      options.packages.emplace_back(pair.substr(0, equals), pair.substr(equals + 1));
    } else if (argument.starts_with("--")) {
      throw std::invalid_argument(std::format("unknown option {}", argument));
    } else if (options.urdf.empty()) {
      options.urdf = argument;
    } else {
      throw std::invalid_argument(std::format("unexpected argument {}", argument));
    }
  }
  if (options.urdf.empty()) {
    throw std::invalid_argument("no URDF given");
  }
  return options;
}

int Check(const Options& t_options) {
  const UrdfDocument urdf = UrdfDocument::FromFile(t_options.urdf);
  int defects = 0;
  for (const auto& link : urdf.links()) {
    if (!link.inertial) {
      std::cout << std::format("{}: no <inertial>\n", link.name);
      ++defects;
    } else if (const auto defect = hexapod::convert::PhysicalDefect(*link.inertial)) {
      std::cout << std::format("{}: {}\n", link.name, *defect);
      ++defects;
    }
  }
  std::cout << std::format("{} of {} links are not physical\n", defects, urdf.links().size());
  return defects == 0 ? EXIT_SUCCESS : kDefects;
}

void Print(const MassReport& t_report, const MassRules& t_rules) {
  std::cout << std::format("structure: {} at {} kg/m³\n", t_rules.structure.material, t_rules.structure.density);
  std::cout << std::format("{:<22}{:>11}{:>11}{:>11}{:>11}   centre of mass (mm)\n", "link", "structure g", "motors g",
                           "rest g", "total g");
  for (const LinkMass& link : t_report.links) {
    const Eigen::Vector3d centre = link.body.centre * kGramsPerKilogram;  // m to mm, same factor
    std::cout << std::format("{:<22}{:>11.1f}{:>11.1f}{:>11.1f}{:>11.1f}   {:.1f} {:.1f} {:.1f}\n", link.link,
                             link.structure * kGramsPerKilogram, link.actuators * kGramsPerKilogram,
                             link.remainder * kGramsPerKilogram, link.body.mass * kGramsPerKilogram, centre.x(),
                             centre.y(), centre.z());
  }
  std::cout << std::format("links left as they were: {:.1f} g\n", t_report.kept * kGramsPerKilogram);
  std::cout << std::format("whole model: {:.3f} kg\n", t_report.total);
  for (const std::string& warning : t_report.warnings) {
    std::cerr << "warning: " << warning << "\n";
  }
}

PackageLocator LocatorFor(const Options& t_options) {
  PackageLocator locator{t_options.urdf.parent_path()};
  for (const auto& [name, directory] : t_options.packages) {
    locator.Add(name, directory);
  }
  return locator;
}

void Write(const std::filesystem::path& t_file, const std::string& t_text) {
  std::ofstream stream{t_file, std::ios::binary | std::ios::trunc};
  stream << t_text;
  stream.flush();
  if (!stream) {
    throw std::runtime_error(std::format("cannot write {}", t_file.string()));
  }
  std::cout << std::format("wrote {}\n", t_file.string());
}

int Usd(const Options& t_options) {
  if (!t_options.output) {
    throw std::invalid_argument("usd needs --output <out.usda>");
  }
  if (t_options.output->extension() != ".usda") {
    throw std::invalid_argument("the output is a USD text layer: name it <something>.usda");
  }
  const UrdfDocument urdf = UrdfDocument::FromFile(t_options.urdf);
  const PackageLocator locator = LocatorFor(t_options);
  const hexapod::convert::UsdExport usd =
      hexapod::convert::ToUsda(urdf, {.base = t_options.base, .source = t_options.urdf.filename().string()},
                               [&](const hexapod::convert::Shape& t_shape) {
                                 return hexapod::convert::LoadMesh(locator.Resolve(t_shape.uri), t_shape.size);
                               });
  std::cout << std::format("{} bodies, {} plain transforms, {} joints, {} meshes of {} triangles in all\n", usd.bodies,
                           usd.frames, usd.joints, usd.meshes, usd.triangles);
  for (const std::string& warning : usd.warnings) {
    std::cerr << "warning: " << warning << "\n";
  }
  Write(*t_options.output, usd.text);
  return EXIT_SUCCESS;
}

int Inertia(const Options& t_options) {
  if (!t_options.rules) {
    throw std::invalid_argument("inertia needs --rules <rules.json>");
  }
  UrdfDocument urdf = UrdfDocument::FromFile(t_options.urdf);
  const MassRules rules = hexapod::convert::LoadMassRules(*t_options.rules);
  const PackageLocator locator = LocatorFor(t_options);
  const MassReport report =
      hexapod::convert::DeriveMasses(urdf, rules, [&](const hexapod::convert::MeshVisual& t_visual) {
        return hexapod::convert::LoadMesh(locator.Resolve(t_visual.uri), t_visual.scale);
      });
  Print(report, rules);
  if (!t_options.output) {
    std::cout << "nothing written: pass --output to write the model\n";
    return EXIT_SUCCESS;
  }
  for (const LinkMass& link : report.links) {
    urdf.SetInertial(link.link, link.body,
                     std::format("hexapod_convert inertia: {} {:.1f} g, motors {:.1f} g, rest {:.1f} g",
                                 rules.structure.material, link.structure * kGramsPerKilogram,
                                 link.actuators * kGramsPerKilogram, link.remainder * kGramsPerKilogram));
  }
  Write(*t_options.output, urdf.Text());
  return EXIT_SUCCESS;
}

int Run(std::span<const std::string_view> t_arguments) {
  if (t_arguments.empty() || t_arguments[0] == "--help" || t_arguments[0] == "-h") {
    std::cout << kUsage;
    return t_arguments.empty() ? EXIT_FAILURE : EXIT_SUCCESS;
  }
  const std::string_view command = t_arguments[0];
  const Options options = Parse(t_arguments.subspan(1));
  if (command == "check") {
    return Check(options);
  }
  if (command == "inertia") {
    return Inertia(options);
  }
  if (command == "usd") {
    return Usd(options);
  }
  throw std::invalid_argument(std::format("unknown command {}", command));
}

}  // namespace

int main(int argc, char** argv) {
  try {
    const std::vector<std::string_view> arguments{argv + 1, argv + argc};
    return Run(arguments);
  } catch (const std::invalid_argument& error) {
    std::cerr << "error: " << error.what() << "\n" << kUsage;
  } catch (const std::exception& error) {
    std::cerr << "error: " << error.what() << "\n";
  } catch (...) {
    std::cerr << "error: unknown failure\n";
  }
  return EXIT_FAILURE;
}

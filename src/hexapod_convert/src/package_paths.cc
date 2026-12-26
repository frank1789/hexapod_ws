/**
 * @file package_paths.cc
 * @brief Turns the mesh URIs of a URDF into files, with or without a sourced ROS.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_convert/package_paths.h"

#include <cstdlib>
#include <format>
#include <pugixml.hpp>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace hexapod::convert {

namespace {

constexpr std::string_view kPackageScheme{"package://"};
constexpr std::string_view kFileScheme{"file://"};

/** @brief Whether the `package.xml` of `t_directory` names `t_package`. */
bool Holds(const std::filesystem::path& t_directory, const std::string& t_package) {
  const std::filesystem::path manifest = t_directory / "package.xml";
  std::error_code ignored;
  if (!std::filesystem::is_regular_file(manifest, ignored)) {
    return false;
  }
  pugi::xml_document document;
  if (!document.load_file(manifest.c_str())) {
    return false;
  }
  return t_package == document.child("package").child_value("name");
}

}  // namespace

PackageLocator::PackageLocator(const std::filesystem::path& t_urdf_directory)
    : urdf_directory_{std::filesystem::absolute(t_urdf_directory)} {}

void PackageLocator::Add(std::string t_package, std::filesystem::path t_directory) {
  given_.insert_or_assign(std::move(t_package), std::move(t_directory));
}

std::filesystem::path PackageLocator::DirectoryOf(const std::string& t_package) const {
  if (const auto found = given_.find(t_package); found != given_.end()) {
    return found->second;
  }
  // NOLINTNEXTLINE(concurrency-mt-unsafe): read once, by a single-threaded tool.
  if (const char* prefixes = std::getenv("AMENT_PREFIX_PATH"); prefixes != nullptr) {
    std::istringstream list{prefixes};
    for (std::string prefix; std::getline(list, prefix, ':');) {
      const std::filesystem::path share = std::filesystem::path{prefix} / "share" / t_package;
      std::error_code ignored;
      if (std::filesystem::is_directory(share, ignored)) {
        return share;
      }
    }
  }
  for (std::filesystem::path directory = urdf_directory_;; directory = directory.parent_path()) {
    if (Holds(directory, t_package)) {
      return directory;
    }
    if (directory == directory.parent_path()) {
      break;
    }
  }
  throw std::runtime_error(std::format("package '{}' not found: pass --package {}=<directory>, or source the workspace",
                                       t_package, t_package));
}

std::filesystem::path PackageLocator::Resolve(std::string_view t_uri) const {
  if (t_uri.starts_with(kPackageScheme)) {
    const std::string_view rest = t_uri.substr(kPackageScheme.size());
    const std::size_t slash = rest.find('/');
    if (slash == std::string_view::npos || slash == 0) {
      throw std::runtime_error(std::format("malformed mesh URI '{}'", t_uri));
    }
    return DirectoryOf(std::string{rest.substr(0, slash)}) / rest.substr(slash + 1);
  }
  if (t_uri.starts_with(kFileScheme)) {
    return std::filesystem::path{t_uri.substr(kFileScheme.size())};
  }
  const std::filesystem::path plain{t_uri};
  return plain.is_absolute() ? plain : urdf_directory_ / plain;
}

}  // namespace hexapod::convert

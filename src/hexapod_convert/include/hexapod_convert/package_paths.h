/**
 * @file package_paths.h
 * @brief Turns the mesh URIs of a URDF into files, with or without a sourced ROS.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_CONVERT_PACKAGE_PATHS_H_
#define HEXAPOD_CONVERT_PACKAGE_PATHS_H_

#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace hexapod::convert {

/**
 * @brief Finds the directory a `package://` URI means.
 *
 * In this order: a directory given by hand, the `share` directories of `AMENT_PREFIX_PATH`,
 * then the directories above the URDF, the first that holds a `package.xml` naming the
 * package. The last one is what makes the tool usable on a model that was never installed.
 */
class PackageLocator {
 public:
  /** @param t_urdf_directory where the search of the source tree starts. */
  explicit PackageLocator(const std::filesystem::path& t_urdf_directory);

  /** @brief Uses `t_directory` for `t_package`, ahead of every search. */
  void Add(std::string t_package, std::filesystem::path t_directory);

  /**
   * @brief The file behind `package://`, `file://`, an absolute path or one relative to the URDF.
   * @throws std::runtime_error if the package of a `package://` URI is nowhere to be found.
   */
  [[nodiscard]] std::filesystem::path Resolve(std::string_view t_uri) const;

 private:
  [[nodiscard]] std::filesystem::path DirectoryOf(const std::string& t_package) const;

  std::filesystem::path urdf_directory_;
  std::map<std::string, std::filesystem::path, std::less<>> given_;
};

}  // namespace hexapod::convert

#endif  // HEXAPOD_CONVERT_PACKAGE_PATHS_H_

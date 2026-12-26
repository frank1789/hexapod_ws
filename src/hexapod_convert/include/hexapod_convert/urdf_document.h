/**
 * @file urdf_document.h
 * @brief A URDF as text, read for what the mass of a link depends on, edited without reformatting.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_CONVERT_URDF_DOCUMENT_H_
#define HEXAPOD_CONVERT_URDF_DOCUMENT_H_

#include <Eigen/Core>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "hexapod_convert/mass_properties.h"

namespace hexapod::convert {

/** @brief A `<visual>` whose geometry is a mesh file. */
struct MeshVisual {
  std::string name;
  std::string uri;
  Eigen::Vector3d scale{Eigen::Vector3d::Ones()};
  Pose pose;
};

/** @brief What a `<geometry>` holds. */
enum class ShapeKind { kMesh, kBox, kCylinder, kSphere };

/**
 * @brief One `<visual>` or `<collision>` of a link.
 *
 * `size` is the three edges of a box, radius and length of a cylinder along z, or the radius
 * of a sphere, in metres; for a mesh it is the scale of the file.
 */
struct Shape {
  std::string name;
  ShapeKind kind{ShapeKind::kMesh};
  std::string uri;
  Eigen::Vector3d size{Eigen::Vector3d::Ones()};
  Pose pose;
  /** @brief Red, green, blue and opacity from 0 to 1, if the visual names a colour. */
  std::optional<Eigen::Vector4d> colour;
};

/** @brief What a `<link>` says about its shape and its mass. */
struct UrdfLink {
  std::string name;
  /** @brief The visuals that are meshes: what the mass of the link is derived from. */
  std::vector<MeshVisual> meshes;
  std::vector<Shape> visuals;
  std::vector<Shape> collisions;
  /** @brief The `<inertial>` as written, in the frame of the link; nothing if there is none. */
  std::optional<MassProperties> inertial;
};

/** @brief Which two links a `<joint>` connects, and how. */
struct UrdfJoint {
  std::string name;
  std::string type;
  std::string parent;
  std::string child;
  /** @brief The frame of the child link in the parent link. */
  Pose origin;
  /** @brief The axis of motion in the frame of the child, of length one. */
  Eigen::Vector3d axis{Eigen::Vector3d::UnitX()};
  /** @brief Radians, or metres for a prismatic joint. Nothing where the URDF gives none. */
  std::optional<double> lower;
  std::optional<double> upper;
  /** @brief N·m, or N. */
  std::optional<double> effort;
  /** @brief rad/s, or m/s. */
  std::optional<double> velocity;
};

/**
 * @brief A URDF file kept as the text it was read from.
 *
 * Replacing an `<inertial>` rewrites that element alone: comments, extension blocks, the
 * order of attributes and the layout of every other line stay byte for byte as they were,
 * so the difference a reviewer reads is the change that was made.
 */
class UrdfDocument {
 public:
  /** @throws std::runtime_error if the text is not a URDF, or a number in it does not parse. */
  explicit UrdfDocument(std::string t_text);

  /** @throws std::runtime_error if the file cannot be read. */
  [[nodiscard]] static UrdfDocument FromFile(const std::filesystem::path& t_file);

  [[nodiscard]] const std::string& robot_name() const noexcept { return robot_name_; }
  [[nodiscard]] const std::vector<UrdfLink>& links() const noexcept { return links_; }
  [[nodiscard]] const std::vector<UrdfJoint>& joints() const noexcept { return joints_; }

  /**
   * @brief Gives `t_link` these mass properties, replacing its `<inertial>` or adding one.
   * @param t_note written as an XML comment inside the element, to say where the numbers
   *        come from. Must not contain `--`.
   * @throws std::runtime_error if there is no such link, or the properties are not physical.
   */
  void SetInertial(const std::string& t_link, const MassProperties& t_body, std::string_view t_note);

  /** @brief The document, with every replaced `<inertial>` in place. */
  [[nodiscard]] std::string Text() const;

 private:
  std::string text_;
  std::string robot_name_;
  std::vector<UrdfLink> links_;
  std::vector<UrdfJoint> joints_;
  std::map<std::string, std::pair<MassProperties, std::string>, std::less<>> replaced_;
};

}  // namespace hexapod::convert

#endif  // HEXAPOD_CONVERT_URDF_DOCUMENT_H_

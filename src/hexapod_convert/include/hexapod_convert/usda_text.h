/**
 * @file usda_text.h
 * @brief The text form of a USD layer: numbers, strings, names and nested prims.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_CONVERT_USDA_TEXT_H_
#define HEXAPOD_CONVERT_USDA_TEXT_H_

#include <Eigen/Core>
#include <Eigen/Geometry>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace hexapod::convert::usda {

/**
 * @brief A `double` in the fewest digits that read back as the same value.
 *
 * Never depends on the locale: a decimal comma would give a file no USD reader opens. Values
 * within 1e-12 of zero are rounding noise of the rotations and are written as `0`.
 */
[[nodiscard]] std::string Real(double t_value);

/** @brief The same for an attribute USD stores as `float`: the digits of the nearest float. */
[[nodiscard]] std::string Single(double t_value);

/** @brief `(x, y, z)` in double precision. */
[[nodiscard]] std::string Triple(const Eigen::Vector3d& t_value);

/** @brief `(x, y, z)` in single precision. */
[[nodiscard]] std::string SingleTriple(const Eigen::Vector3d& t_value);

/**
 * @brief A rotation as USD writes a `quatf`: the real part first, `(w, x, y, z)`.
 *
 * Eigen, ROS and URDF keep the real part last. Of the two quaternions that mean the same
 * rotation, the one with a positive real part is written, so that a file does not change
 * from one run to the next.
 */
[[nodiscard]] std::string Quaternion(const Eigen::Quaterniond& t_rotation);

/** @brief A string or token literal, in double quotes, with what needs it escaped. */
[[nodiscard]] std::string Quoted(std::string_view t_text);

/**
 * @brief The nearest legal prim name: letters, digits and `_`, not starting with a digit.
 *
 * Every other byte becomes `_`, as OpenUSD's own `TfMakeValidIdentifier` does.
 */
[[nodiscard]] std::string PrimName(std::string_view t_name);

/** @brief Hands out prim names that differ among the children of one prim. */
class SiblingNames {
 public:
  /** @brief `PrimName(t_wanted)`, with `_1`, `_2`… appended if it is taken. */
  [[nodiscard]] std::string Take(std::string_view t_wanted);

 private:
  std::set<std::string, std::less<>> taken_;
};

/** @brief A layer being written: keeps the indentation and the braces in step. */
class Layer {
 public:
  /** @param t_metadata the lines of the layer metadata, such as `upAxis = "Z"`. */
  explicit Layer(const std::vector<std::string>& t_metadata);

  /**
   * @brief Opens `<t_specifier> <t_type> "<t_name>"`, with its metadata lines if any.
   * @param t_specifier `def` or `class`.
   */
  void Open(std::string_view t_specifier, std::string_view t_type, std::string_view t_name,
            const std::vector<std::string>& t_metadata = {});

  /** @brief One property or comment of the prim that is open. */
  void Line(std::string_view t_text);

  /**
   * @brief An array attribute, its items wrapped `t_per_line` to a line.
   * @param t_declaration such as `point3f[] points`.
   */
  void Array(std::string_view t_declaration, const std::vector<std::string>& t_items, std::size_t t_per_line);

  /** @throws std::logic_error if no prim is open. */
  void Close();

  /** @throws std::logic_error if a prim is still open. */
  [[nodiscard]] std::string Text() const;

 private:
  void Indent();

  std::string text_;
  std::size_t depth_{0};
};

}  // namespace hexapod::convert::usda

#endif  // HEXAPOD_CONVERT_USDA_TEXT_H_

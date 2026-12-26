/**
 * @file mass_model.h
 * @brief Works out the mass of every link from its meshes, its servo and a weighed total.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_CONVERT_MASS_MODEL_H_
#define HEXAPOD_CONVERT_MASS_MODEL_H_

#include <array>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "hexapod_convert/mesh.h"
#include "hexapod_convert/urdf_document.h"

namespace hexapod::convert {

/** @brief What the meshes are made of. */
struct Structure {
  std::string material;
  double density{0.0};  ///< kg/m³
  /** @brief Unmatched edges a mesh may have and still be weighed. See SolidOf(). */
  std::size_t open_edges_allowed{0};
};

/** @brief The motor behind every moving joint, which no mesh of the model contains. */
struct Actuators {
  std::string model;
  double mass{0.0};              ///< kg, each
  std::array<double, 3> size{};  ///< metres, the box of its case
  std::vector<std::string> joint_types;
};

/** @brief The weight of the whole robot, and the link that carries what the rest leaves out. */
struct Total {
  double mass{0.0};  ///< kg
  bool measured{false};
  std::string remainder_link;
};

/** @brief Everything the mass of the model is derived from. Read from a JSON file. */
struct MassRules {
  Structure structure;
  std::optional<Actuators> actuators;
  std::optional<Total> total;
};

/**
 * @brief Reads the rules, refusing anything missing, mistyped or not positive.
 * @throws std::runtime_error naming the offending key.
 */
[[nodiscard]] MassRules ParseMassRules(const std::string& t_json);

/** @throws std::runtime_error if the file cannot be read or does not parse. */
[[nodiscard]] MassRules LoadMassRules(const std::filesystem::path& t_file);

/** @brief Where the mass of one link comes from. Kilograms. */
struct LinkMass {
  std::string link;
  double structure{0.0};
  double actuators{0.0};
  double remainder{0.0};
  MassProperties body;  ///< the sum, in the frame of the link
};

/** @brief The outcome for the whole model. */
struct MassReport {
  std::vector<LinkMass> links;        ///< the links that were given properties
  double kept{0.0};                   ///< kg of the links left as they were, having no mesh
  double total{0.0};                  ///< kg of the model afterwards
  std::vector<std::string> warnings;  ///< what the reader has to know before trusting it
};

/** @brief Gives the triangles of a mesh visual. Kept apart so the tests need no file. */
using MeshSource = std::function<TriangleMesh(const MeshVisual&)>;

/**
 * @brief Derives the mass properties of every link that has a mesh.
 *
 * Each mesh is a solid of the structure's density. A joint of one of the actuated types adds
 * one actuator to its child link, at the joint, as a cube of the same volume as its case:
 * which way the case lies is not recorded. What the weighed total leaves over is spread on
 * the remainder link in proportion to its own structure. Links without a mesh keep the
 * inertial they have.
 *
 * Meshes that overlap are counted twice, and so is nothing else.
 *
 * @throws std::runtime_error if a mesh is open, or the remainder link has no mesh.
 */
[[nodiscard]] MassReport DeriveMasses(const UrdfDocument& t_urdf, const MassRules& t_rules, const MeshSource& t_meshes);

}  // namespace hexapod::convert

#endif  // HEXAPOD_CONVERT_MASS_MODEL_H_

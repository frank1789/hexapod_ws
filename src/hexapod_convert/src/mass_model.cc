/**
 * @file mass_model.cc
 * @brief Works out the mass of every link from its meshes, its servo and a weighed total.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_convert/mass_model.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <utility>

namespace hexapod::convert {

namespace {

using Json = nlohmann::json;

const Json& Member(const Json& t_object, const char* t_key, std::string_view t_where) {
  if (!t_object.is_object() || !t_object.contains(t_key)) {
    throw std::runtime_error(std::format("mass rules: {} has no \"{}\"", t_where, t_key));
  }
  return t_object.at(t_key);
}

double Positive(const Json& t_object, const char* t_key, std::string_view t_where) {
  const Json& value = Member(t_object, t_key, t_where);
  if (!value.is_number() || !(value.get<double>() > 0.0) || !std::isfinite(value.get<double>())) {
    throw std::runtime_error(std::format("mass rules: {}.{} must be a positive number", t_where, t_key));
  }
  return value.get<double>();
}

std::string Text(const Json& t_object, const char* t_key, std::string_view t_where) {
  const Json& value = Member(t_object, t_key, t_where);
  if (!value.is_string() || value.get<std::string>().empty()) {
    throw std::runtime_error(std::format("mass rules: {}.{} must be a non-empty string", t_where, t_key));
  }
  return value.get<std::string>();
}

Actuators ActuatorsOf(const Json& t_object) {
  constexpr std::string_view kWhere{"actuators"};
  Actuators actuators{.model = Text(t_object, "model", kWhere),
                      .mass = Positive(t_object, "mass_kg", kWhere),
                      .size = {},
                      .joint_types = {}};
  const Json& size = Member(t_object, "size_m", kWhere);
  if (!size.is_array() || size.size() != actuators.size.size()) {
    throw std::runtime_error("mass rules: actuators.size_m must be three numbers");
  }
  for (std::size_t axis = 0; axis < actuators.size.size(); ++axis) {
    if (!size.at(axis).is_number() || !(size.at(axis).get<double>() > 0.0)) {
      throw std::runtime_error("mass rules: actuators.size_m must be three positive numbers");
    }
    actuators.size.at(axis) = size.at(axis).get<double>();
  }
  const Json& types = Member(t_object, "joint_types", kWhere);
  if (!types.is_array() || types.empty()) {
    throw std::runtime_error("mass rules: actuators.joint_types must list at least one type");
  }
  for (const Json& type : types) {
    if (!type.is_string()) {
      throw std::runtime_error("mass rules: actuators.joint_types must hold strings");
    }
    actuators.joint_types.push_back(type.get<std::string>());
  }
  return actuators;
}

Total TotalOf(const Json& t_object) {
  constexpr std::string_view kWhere{"total"};
  const Json& measured = Member(t_object, "measured", kWhere);
  if (!measured.is_boolean()) {
    throw std::runtime_error("mass rules: total.measured must be true or false");
  }
  return {.mass = Positive(t_object, "mass_kg", kWhere),
          .measured = measured.get<bool>(),
          .remainder_link = Text(t_object, "remainder_link", kWhere)};
}

}  // namespace

MassRules ParseMassRules(const std::string& t_json) {
  Json root;
  try {
    root = Json::parse(t_json);
  } catch (const Json::parse_error& error) {
    throw std::runtime_error(std::format("mass rules: {}", error.what()));
  }
  const Json& structure = Member(root, "structure", "the file");
  MassRules rules{.structure = {.material = Text(structure, "material", "structure"),
                                .density = Positive(structure, "density_kg_m3", "structure"),
                                .open_edges_allowed = 0},
                  .actuators = {},
                  .total = {}};
  if (structure.contains("open_edges_allowed")) {
    const Json& allowed = structure.at("open_edges_allowed");
    if (!allowed.is_number_unsigned()) {
      throw std::runtime_error("mass rules: structure.open_edges_allowed must be a whole number, zero or more");
    }
    rules.structure.open_edges_allowed = allowed.get<std::size_t>();
  }
  if (root.contains("actuators")) {
    rules.actuators = ActuatorsOf(root.at("actuators"));
  }
  if (root.contains("total")) {
    rules.total = TotalOf(root.at("total"));
  }
  return rules;
}

MassRules LoadMassRules(const std::filesystem::path& t_file) {
  std::ifstream stream{t_file};
  if (!stream) {
    throw std::runtime_error(std::format("cannot open {}", t_file.string()));
  }
  return ParseMassRules(std::string{std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}});
}

namespace {

using Solids = std::map<std::string, std::vector<MassProperties>, std::less<>>;
using Counts = std::map<std::string, std::size_t, std::less<>>;

/** @brief The solids of every link that has a mesh, each where its visual puts it. */
Solids WeighStructures(const UrdfDocument& t_urdf, const Structure& t_structure, const MeshSource& t_meshes,
                       MassReport& t_report) {
  Solids structures;
  Counts open_meshes;
  for (const UrdfLink& link : t_urdf.links()) {
    for (const MeshVisual& visual : link.meshes) {
      try {
        const TriangleMesh welded = Welded(t_meshes(visual));
        if (const std::size_t open = UnmatchedEdges(welded); open != 0) {
          open_meshes[visual.uri] = open;
        }
        structures[link.name].push_back(
            Moved(SolidOf(welded, t_structure.density, t_structure.open_edges_allowed), visual.pose));
      } catch (const std::runtime_error& error) {
        throw std::runtime_error(std::format("link '{}', mesh '{}': {}", link.name, visual.uri, error.what()));
      }
    }
  }
  for (const auto& [uri, open] : open_meshes) {
    t_report.warnings.push_back(
        std::format("mesh '{}' is not closed, {} edges have no opposite: its volume is approximate", uri, open));
  }
  return structures;
}

/** @brief How many motors each link carries: one for every actuated joint it is the child of. */
Counts CountMotors(const UrdfDocument& t_urdf, const std::optional<Actuators>& t_actuators) {
  Counts motors;
  if (t_actuators) {
    for (const UrdfJoint& joint : t_urdf.joints()) {
      if (std::ranges::find(t_actuators->joint_types, joint.type) != t_actuators->joint_types.end()) {
        ++motors[joint.child];
      }
    }
  }
  return motors;
}

/**
 * @brief Puts what the total leaves over on its link, and says so when nothing is left.
 * @return the mass added, in kilograms.
 */
double SpreadRemainder(const Total& t_total, const Solids& t_structures, double t_already, MassReport& t_report) {
  const auto carrier = std::ranges::find(t_report.links, t_total.remainder_link, &LinkMass::link);
  const auto structure = t_structures.find(t_total.remainder_link);
  if (carrier == t_report.links.end() || structure == t_structures.end()) {
    throw std::runtime_error(
        std::format("mass rules: total.remainder_link '{}' is not a link with a mesh", t_total.remainder_link));
  }
  const double left = t_total.mass - t_already;
  if (left < 0.0) {
    t_report.warnings.push_back(
        std::format("structure and actuators weigh {:.3f} kg, more than the {} total of {:.3f} kg: "
                    "nothing was added to '{}', and the total, the material or the meshes are wrong",
                    t_already, t_total.measured ? "measured" : "estimated", t_total.mass, t_total.remainder_link));
  } else if (left > 0.0) {
    // Battery, boards and wiring have no mesh: they are taken to lie where the link's own
    // structure lies, which keeps its centre and scales its inertia.
    const MassProperties own = Combined(structure->second);
    const std::array<MassProperties, 2> both{carrier->body, Scaled(own, left / own.mass)};
    carrier->body = Combined(both);
    carrier->remainder = left;
  }
  if (!t_total.measured) {
    t_report.warnings.push_back(
        std::format("the total of {:.3f} kg is an estimate: weigh the robot and set total.measured", t_total.mass));
  }
  return std::max(left, 0.0);
}

}  // namespace

MassReport DeriveMasses(const UrdfDocument& t_urdf, const MassRules& t_rules, const MeshSource& t_meshes) {
  MassReport report;
  const Solids structures = WeighStructures(t_urdf, t_rules.structure, t_meshes, report);
  const Counts motors = CountMotors(t_urdf, t_rules.actuators);

  double derived = 0.0;
  for (const UrdfLink& link : t_urdf.links()) {
    const auto structure = structures.find(link.name);
    const auto motor = motors.find(link.name);
    if (structure == structures.end() && motor == motors.end()) {
      report.kept += link.inertial ? link.inertial->mass : 0.0;
      continue;
    }
    LinkMass entry{.link = link.name, .structure = 0.0, .actuators = 0.0, .remainder = 0.0, .body = {}};
    std::vector<MassProperties> parts;
    if (structure != structures.end()) {
      parts = structure->second;
      entry.structure = Combined(parts).mass;
    }
    if (motor != motors.end()) {
      // The joint is the origin of its child link, and the motor sits on the joint.
      const Actuators& actuators = *t_rules.actuators;
      const double edge = std::cbrt(actuators.size[0] * actuators.size[1] * actuators.size[2]);
      parts.insert(parts.end(), motor->second, SolidCube(actuators.mass, edge));
      entry.actuators = static_cast<double>(motor->second) * actuators.mass;
    }
    entry.body = Combined(parts);
    derived += entry.body.mass;
    report.links.push_back(std::move(entry));
  }

  if (t_rules.total) {
    derived += SpreadRemainder(*t_rules.total, structures, derived + report.kept, report);
  }
  report.total = derived + report.kept;
  return report;
}

}  // namespace hexapod::convert

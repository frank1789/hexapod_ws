/**
 * @file urdf_document.cc
 * @brief A URDF as text, read for what the mass of a link depends on, edited without reformatting.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_convert/urdf_document.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <format>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <pugixml.hpp>
#include <stdexcept>
#include <utility>

namespace hexapod::convert {

namespace {

/** @brief One level of indentation of the elements this file writes. */
constexpr std::string_view kIndent{"  "};

/** @brief Below this a computed value is rounding noise, and is written as zero. */
constexpr double kNoise{1e-12};

/** @brief A stretch of the text and what goes in its place. */
struct Edit {
  std::size_t begin{0};
  std::size_t end{0};
  std::string text;
};

/** @brief The numbers of an attribute such as `xyz="0 0.1 -2e-3"`. */
template <std::size_t N>
std::array<double, N> Numbers(const pugi::xml_attribute& t_attribute, const std::array<double, N>& t_missing,
                              std::string_view t_where) {
  if (t_attribute.empty()) {
    return t_missing;
  }
  const std::string_view text{t_attribute.value()};
  std::array<double, N> values{};
  std::size_t count = 0;
  std::size_t cursor = 0;
  while (true) {
    cursor = text.find_first_not_of(" \t\r\n", cursor);
    if (cursor == std::string_view::npos) {
      break;
    }
    const std::size_t stop = std::min(text.find_first_of(" \t\r\n", cursor), text.size());
    double value = 0.0;
    const std::string_view token = text.substr(cursor, stop - cursor);
    // A leading '+' is legal in XML Schema doubles and refused by from_chars.
    const std::string_view digits = token.starts_with('+') ? token.substr(1) : token;
    const auto [end, error] = std::from_chars(digits.begin(), digits.end(), value);
    if (error != std::errc{} || end != digits.end() || count == N) {
      throw std::runtime_error(std::format("{}: {}=\"{}\" is not {} number(s)", t_where, t_attribute.name(), text, N));
    }
    values.at(count++) = value;
    cursor = stop;
  }
  if (count != N) {
    throw std::runtime_error(std::format("{}: {}=\"{}\" is not {} number(s)", t_where, t_attribute.name(), text, N));
  }
  return values;
}

Eigen::Vector3d Vector(const std::array<double, 3>& t_values) { return {t_values[0], t_values[1], t_values[2]}; }

Pose PoseOf(const pugi::xml_node& t_origin, std::string_view t_where) {
  return {.translation = Vector(Numbers<3>(t_origin.attribute("xyz"), {}, t_where)),
          .rotation = RotationFromRpy(Vector(Numbers<3>(t_origin.attribute("rpy"), {}, t_where)))};
}

double Required(const pugi::xml_node& t_node, const char* t_attribute, std::string_view t_where) {
  const pugi::xml_attribute attribute = t_node.attribute(t_attribute);
  if (attribute.empty()) {
    throw std::runtime_error(std::format("{}: <{}> has no {}", t_where, t_node.name(), t_attribute));
  }
  return Numbers<1>(attribute, {}, t_where)[0];
}

std::optional<double> Optional(const pugi::xml_node& t_node, const char* t_attribute, std::string_view t_where) {
  const pugi::xml_attribute attribute = t_node.attribute(t_attribute);
  return attribute.empty() ? std::nullopt : std::optional{Numbers<1>(attribute, {}, t_where)[0]};
}

using Colours = std::map<std::string, Eigen::Vector4d, std::less<>>;

/** @brief The colour of a `<material>`: its own `<color>`, or that of the material it names. */
std::optional<Eigen::Vector4d> ColourOf(const pugi::xml_node& t_material, const Colours& t_named,
                                        std::string_view t_where) {
  const pugi::xml_attribute own = t_material.child("color").attribute("rgba");
  if (!own.empty()) {
    const auto rgba = Numbers<4>(own, {}, t_where);
    return Eigen::Vector4d{rgba[0], rgba[1], rgba[2], rgba[3]};
  }
  const auto named = t_named.find(std::string_view{t_material.attribute("name").value()});
  return named == t_named.end() ? std::nullopt : std::optional{named->second};
}

/** @brief A `<visual>` or `<collision>`. */
Shape ShapeOf(const pugi::xml_node& t_node, const Colours& t_named, std::string_view t_where) {
  Shape shape{.name = t_node.attribute("name").value(),
              .kind = ShapeKind::kMesh,
              .uri = {},
              .size = Eigen::Vector3d::Ones(),
              .pose = PoseOf(t_node.child("origin"), t_where),
              .colour = ColourOf(t_node.child("material"), t_named, t_where)};
  const pugi::xml_node geometry = t_node.child("geometry");
  if (const pugi::xml_node mesh = geometry.child("mesh"); !mesh.empty()) {
    shape.uri = mesh.attribute("filename").value();
    shape.size = Vector(Numbers<3>(mesh.attribute("scale"), {1.0, 1.0, 1.0}, t_where));
  } else if (const pugi::xml_node box = geometry.child("box"); !box.empty()) {
    shape.kind = ShapeKind::kBox;
    shape.size = Vector(Numbers<3>(box.attribute("size"), {}, t_where));
  } else if (const pugi::xml_node cylinder = geometry.child("cylinder"); !cylinder.empty()) {
    shape.kind = ShapeKind::kCylinder;
    shape.size = {Required(cylinder, "radius", t_where), Required(cylinder, "length", t_where), 0.0};
  } else if (const pugi::xml_node sphere = geometry.child("sphere"); !sphere.empty()) {
    shape.kind = ShapeKind::kSphere;
    shape.size = {Required(sphere, "radius", t_where), 0.0, 0.0};
  } else {
    throw std::runtime_error(std::format("{}: <{}> has no mesh, box, cylinder or sphere", t_where, t_node.name()));
  }
  return shape;
}

UrdfJoint JointOf(const pugi::xml_node& t_node) {
  UrdfJoint joint{.name = t_node.attribute("name").value(),
                  .type = t_node.attribute("type").value(),
                  .parent = t_node.child("parent").attribute("link").value(),
                  .child = t_node.child("child").attribute("link").value(),
                  .origin = {},
                  .axis = Eigen::Vector3d::UnitX(),
                  .lower = {},
                  .upper = {},
                  .effort = {},
                  .velocity = {}};
  const std::string where = std::format("joint '{}'", joint.name);
  joint.origin = PoseOf(t_node.child("origin"), where);
  const Eigen::Vector3d axis = Vector(Numbers<3>(t_node.child("axis").attribute("xyz"), {1.0, 0.0, 0.0}, where));
  if (axis.norm() < kNoise) {
    throw std::runtime_error(std::format("{}: the axis has no length", where));
  }
  joint.axis = axis.normalized();
  const pugi::xml_node limit = t_node.child("limit");
  joint.lower = Optional(limit, "lower", where);
  joint.upper = Optional(limit, "upper", where);
  joint.effort = Optional(limit, "effort", where);
  joint.velocity = Optional(limit, "velocity", where);
  return joint;
}

std::optional<MassProperties> InertialOf(const pugi::xml_node& t_link, std::string_view t_where) {
  const pugi::xml_node inertial = t_link.child("inertial");
  if (inertial.empty()) {
    return std::nullopt;
  }
  const pugi::xml_node tensor = inertial.child("inertia");
  if (tensor.empty() || inertial.child("mass").empty()) {
    throw std::runtime_error(std::format("{}: <inertial> lacks <mass> or <inertia>", t_where));
  }
  const double ixy = Required(tensor, "ixy", t_where);
  const double ixz = Required(tensor, "ixz", t_where);
  const double iyz = Required(tensor, "iyz", t_where);
  Eigen::Matrix3d written;
  written << Required(tensor, "ixx", t_where), ixy, ixz, ixy, Required(tensor, "iyy", t_where), iyz, ixz, iyz,
      Required(tensor, "izz", t_where);
  const Pose frame = PoseOf(inertial.child("origin"), t_where);
  return MassProperties{.mass = Required(inertial.child("mass"), "value", t_where),
                        .centre = frame.translation,
                        .inertia = frame.rotation * written * frame.rotation.transpose()};
}

std::string Number(double t_value) { return std::abs(t_value) < kNoise ? "0" : std::format("{:.6g}", t_value); }

/** @brief An `<inertial>` element; every line after the first starts with `t_indent`. */
std::string InertialBlock(const MassProperties& t_body, std::string_view t_note, std::string_view t_indent) {
  const Eigen::Matrix3d& tensor = t_body.inertia;
  std::string block{"<inertial>\n"};
  const auto line = [&](const std::string& t_text) {
    block.append(t_indent).append(kIndent).append(t_text).append("\n");
  };
  if (!t_note.empty()) {
    line(std::format("<!-- {} -->", t_note));
  }
  line(std::format(R"(<origin xyz="{} {} {}" rpy="0 0 0"/>)", Number(t_body.centre.x()), Number(t_body.centre.y()),
                   Number(t_body.centre.z())));
  line(std::format(R"(<mass value="{}"/>)", Number(t_body.mass)));
  line(std::format(R"(<inertia ixx="{}" ixy="{}" ixz="{}" iyy="{}" iyz="{}" izz="{}"/>)", Number(tensor(0, 0)),
                   Number(tensor(0, 1)), Number(tensor(0, 2)), Number(tensor(1, 1)), Number(tensor(1, 2)),
                   Number(tensor(2, 2))));
  block.append(t_indent).append("</inertial>");
  return block;
}

/** @brief Where the tag that opens at `t_from` closes: the index of its `>`. */
std::size_t TagEnd(const std::string& t_text, std::size_t t_from) {
  char quote = '\0';
  for (std::size_t at = t_from; at < t_text.size(); ++at) {
    const char letter = t_text[at];
    if (quote != '\0') {
      quote = letter == quote ? '\0' : quote;
    } else if (letter == '"' || letter == '\'') {
      quote = letter;
    } else if (letter == '>') {
      return at;
    }
  }
  throw std::runtime_error("a tag of the URDF is never closed");
}

/** @brief The white space a line starts with, if `t_at` is the first thing on its line. */
std::string IndentationAt(const std::string& t_text, std::size_t t_at) {
  const std::size_t line = t_text.rfind('\n', t_at);
  const std::size_t start = line == std::string::npos ? 0 : line + 1;
  const std::string before = t_text.substr(start, t_at - start);
  return before.find_first_not_of(" \t") == std::string::npos ? before : std::string{};
}

/** @brief Where an element starts in the text it was parsed from: the index of its `<`. */
std::size_t StartOf(const pugi::xml_node& t_node, const std::string& t_text) {
  const std::ptrdiff_t name = t_node.offset_debug();
  if (name < 1 || static_cast<std::size_t>(name) > t_text.size() || t_text[static_cast<std::size_t>(name) - 1] != '<') {
    throw std::logic_error("cannot place an element in the text of the URDF");
  }
  return static_cast<std::size_t>(name) - 1;
}

Edit ReplaceInertial(const pugi::xml_node& t_inertial, const std::string& t_text, const MassProperties& t_body,
                     std::string_view t_note) {
  const std::size_t begin = StartOf(t_inertial, t_text);
  std::size_t end = TagEnd(t_text, begin);
  if (t_text[end - 1] != '/') {
    const std::size_t closing = t_text.find("</inertial", end);
    if (closing == std::string::npos) {
      throw std::runtime_error("an <inertial> of the URDF is never closed");
    }
    end = TagEnd(t_text, closing);
  }
  return {.begin = begin, .end = end + 1, .text = InertialBlock(t_body, t_note, IndentationAt(t_text, begin))};
}

Edit AddInertial(const pugi::xml_node& t_link, const std::string& t_text, const MassProperties& t_body,
                 std::string_view t_note) {
  const std::size_t begin = StartOf(t_link, t_text);
  const std::size_t end = TagEnd(t_text, begin);
  const std::string outer = IndentationAt(t_text, begin);
  const std::string inner = outer + std::string{kIndent};
  const std::string block = "\n" + inner + InertialBlock(t_body, t_note, inner);
  if (t_text[end - 1] == '/') {
    // <link name="x"/> has to open before it can hold anything.
    return {.begin = end - 1, .end = end + 1, .text = ">" + block + "\n" + outer + "</link>"};
  }
  return {.begin = end + 1, .end = end + 1, .text = block};
}

pugi::xml_node RobotOf(pugi::xml_document& t_document, const std::string& t_text) {
  const pugi::xml_parse_result parsed = t_document.load_buffer(t_text.data(), t_text.size());
  if (!parsed) {
    throw std::runtime_error(
        std::format("the URDF is not well-formed XML at byte {}: {}", parsed.offset, parsed.description()));
  }
  const pugi::xml_node robot = t_document.child("robot");
  if (robot.empty()) {
    throw std::runtime_error("the document has no <robot> element: it is not a URDF");
  }
  return robot;
}

}  // namespace

UrdfDocument::UrdfDocument(std::string t_text) : text_{std::move(t_text)} {
  pugi::xml_document document;
  const pugi::xml_node robot = RobotOf(document, text_);
  robot_name_ = robot.attribute("name").value();

  Colours colours;
  for (const pugi::xml_node& material : robot.children("material")) {
    if (const auto colour = ColourOf(material, {}, "material")) {
      colours.insert_or_assign(material.attribute("name").value(), *colour);
    }
  }
  for (const pugi::xml_node& node : robot.children("link")) {
    UrdfLink link{
        .name = node.attribute("name").value(), .meshes = {}, .visuals = {}, .collisions = {}, .inertial = {}};
    if (link.name.empty()) {
      throw std::runtime_error("a <link> of the URDF has no name");
    }
    const std::string where = std::format("link '{}'", link.name);
    for (const pugi::xml_node& visual : node.children("visual")) {
      link.visuals.push_back(ShapeOf(visual, colours, where));
    }
    for (const pugi::xml_node& collision : node.children("collision")) {
      link.collisions.push_back(ShapeOf(collision, colours, where));
    }
    for (const pugi::xml_node& visual : node.children("visual")) {
      const pugi::xml_node mesh = visual.child("geometry").child("mesh");
      if (mesh.empty()) {
        continue;
      }
      link.meshes.push_back({.name = visual.attribute("name").value(),
                             .uri = mesh.attribute("filename").value(),
                             .scale = Vector(Numbers<3>(mesh.attribute("scale"), {1.0, 1.0, 1.0}, where)),
                             .pose = PoseOf(visual.child("origin"), where)});
    }
    link.inertial = InertialOf(node, where);
    links_.push_back(std::move(link));
  }
  for (const pugi::xml_node& node : robot.children("joint")) {
    joints_.push_back(JointOf(node));
  }
}

UrdfDocument UrdfDocument::FromFile(const std::filesystem::path& t_file) {
  std::ifstream stream{t_file, std::ios::binary};
  if (!stream) {
    throw std::runtime_error(std::format("cannot open {}", t_file.string()));
  }
  return UrdfDocument{std::string{std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}}};
}

void UrdfDocument::SetInertial(const std::string& t_link, const MassProperties& t_body, std::string_view t_note) {
  const auto link = std::ranges::find(links_, t_link, &UrdfLink::name);
  if (link == links_.end()) {
    throw std::runtime_error(std::format("the URDF has no link '{}'", t_link));
  }
  if (const auto defect = PhysicalDefect(t_body)) {
    throw std::runtime_error(std::format("link '{}': {}", t_link, *defect));
  }
  if (t_note.find("--") != std::string_view::npos) {
    throw std::invalid_argument("an XML comment cannot contain '--'");
  }
  link->inertial = t_body;
  replaced_.insert_or_assign(t_link, std::pair{t_body, std::string{t_note}});
}

std::string UrdfDocument::Text() const {
  if (replaced_.empty()) {
    return text_;
  }
  pugi::xml_document document;
  const pugi::xml_node robot = RobotOf(document, text_);
  std::vector<Edit> edits;
  for (const pugi::xml_node& node : robot.children("link")) {
    const auto found = replaced_.find(std::string_view{node.attribute("name").value()});
    if (found == replaced_.end()) {
      continue;
    }
    const auto& [body, note] = found->second;
    const pugi::xml_node inertial = node.child("inertial");
    edits.push_back(inertial.empty() ? AddInertial(node, text_, body, note)
                                     : ReplaceInertial(inertial, text_, body, note));
  }
  // From the end backwards, so that an edit never moves the place of the next one.
  std::ranges::sort(edits, std::ranges::greater{}, &Edit::begin);
  std::string text = text_;
  for (const Edit& edit : edits) {
    text.replace(edit.begin, edit.end - edit.begin, edit.text);
  }
  return text;
}

}  // namespace hexapod::convert

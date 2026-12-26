/**
 * @file usd_export.cc
 * @brief Writes a URDF as one USD text layer, with the UsdPhysics schema.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_convert/usd_export.h"

#include <Eigen/Eigenvalues>
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <format>
#include <map>
#include <numbers>
#include <optional>
#include <ranges>
#include <set>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "hexapod_convert/usda_text.h"

namespace hexapod::convert {

namespace {

constexpr double kDegreesPerRadian{180.0 / std::numbers::pi};

/** @brief How close to a basis vector an axis has to be to be that vector. */
constexpr double kAligned{1e-6};

/** @brief Items of an array to a line of the layer. */
constexpr std::size_t kPointsPerLine{4};
constexpr std::size_t kIndicesPerLine{24};

/** @brief USD's `Cube` at `size = 1` reaches this far from its centre. */
constexpr double kHalf{0.5};

constexpr std::string_view kFloating{"floating"};

/** @brief How UsdPhysics names what a URDF joint type is, and its drive. */
struct JointKind {
  std::string_view urdf;
  std::string_view prim;
  std::string_view drive;  ///< empty where there is nothing to drive
  bool limited;            ///< the URDF has to give both limits
  double scale;            ///< from the unit of the URDF to that of USD
};

constexpr std::array<JointKind, 4> kJointKinds{{
    {.urdf = "revolute",
     .prim = "PhysicsRevoluteJoint",
     .drive = "angular",
     .limited = true,
     .scale = kDegreesPerRadian},
    {.urdf = "continuous",
     .prim = "PhysicsRevoluteJoint",
     .drive = "angular",
     .limited = false,
     .scale = kDegreesPerRadian},
    {.urdf = "prismatic", .prim = "PhysicsPrismaticJoint", .drive = "linear", .limited = true, .scale = 1.0},
    {.urdf = "fixed", .prim = "PhysicsFixedJoint", .drive = "", .limited = false, .scale = 1.0},
}};

/** @brief A link, where it hangs and what hangs from it. */
struct Node {
  const UrdfLink* link{nullptr};
  const UrdfJoint* above{nullptr};  ///< the joint it is the child of; none for the root
  std::vector<const UrdfJoint*> below;
  bool body{true};
  std::string path;
};

using Tree = std::map<std::string, Node, std::less<>>;

std::string List(const std::vector<std::string>& t_names) {
  std::string list;
  for (const std::string& name : t_names) {
    list += (list.empty() ? "" : ", ") + name;
  }
  return list;
}

const JointKind& KindOf(const UrdfJoint& t_joint) {
  const auto* const kind = std::ranges::find(kJointKinds, std::string_view{t_joint.type}, &JointKind::urdf);
  if (kind == kJointKinds.end()) {
    throw std::runtime_error(std::format("joint '{}' is of type '{}', which has no UsdPhysics counterpart here",
                                         t_joint.name, t_joint.type));
  }
  return *kind;
}

/** @brief The links by name, each knowing its joints. Throws unless they form one tree. */
Tree TreeOf(const UrdfDocument& t_urdf) {
  Tree tree;
  for (const UrdfLink& link : t_urdf.links()) {
    if (!tree.try_emplace(link.name, Node{.link = &link, .above = nullptr, .below = {}, .body = true, .path = {}})
             .second) {
      throw std::runtime_error(std::format("the URDF has two links named '{}'", link.name));
    }
  }
  for (const UrdfJoint& joint : t_urdf.joints()) {
    const auto parent = tree.find(joint.parent);
    const auto child = tree.find(joint.child);
    if (parent == tree.end() || child == tree.end()) {
      throw std::runtime_error(std::format("joint '{}' names a link the URDF does not have", joint.name));
    }
    if (child->second.above != nullptr) {
      throw std::runtime_error(std::format("link '{}' is the child of two joints: '{}' and '{}'", joint.child,
                                           child->second.above->name, joint.name));
    }
    child->second.above = &joint;
    parent->second.below.push_back(&joint);
  }
  return tree;
}

/** @brief The one link that is no child. Throws if there is none or more than one. */
const std::string& RootOf(const Tree& t_tree) {
  std::vector<std::string> roots;
  for (const auto& [name, node] : t_tree) {
    if (node.above == nullptr) {
      roots.push_back(name);
    }
  }
  if (roots.size() != 1) {
    throw std::runtime_error(
        roots.empty() ? std::string{"the links of the URDF form a loop: none of them is the root"}
                      : std::format("the URDF has {} root links, a robot has one: {}", roots.size(), List(roots)));
  }
  return t_tree.find(roots.front())->first;
}

/**
 * @brief Marks the links that only mark a place: no shape, and `floating` joints alone.
 * @return their names.
 */
std::vector<std::string> MarkFrames(Tree& t_tree) {
  std::vector<std::string> frames;
  for (auto& [name, node] : t_tree) {
    std::vector<const UrdfJoint*> joints = node.below;
    if (node.above != nullptr) {
      joints.push_back(node.above);
    }
    const bool shapeless = node.link->visuals.empty() && node.link->collisions.empty();
    const bool loose = std::ranges::all_of(joints, [](const UrdfJoint* t_joint) { return t_joint->type == kFloating; });
    if (shapeless && loose && !joints.empty()) {
      node.body = false;
      frames.push_back(name);
    }
  }
  return frames;
}

/** @brief The key a mesh is stored under: the same file at the same scale is the same mesh. */
std::string MeshKey(const Shape& t_shape) {
  return std::format("{}|{}|{}|{}", t_shape.uri, t_shape.size.x(), t_shape.size.y(), t_shape.size.z());
}

/** @brief Writes the layer. One object for one conversion. */
class Writer {
 public:
  Writer(const UrdfDocument& t_urdf, const UsdOptions& t_options, const ShapeMeshSource& t_meshes)
      : urdf_{&t_urdf},
        options_{&t_options},
        meshes_{&t_meshes},
        tree_{TreeOf(t_urdf)},
        root_{RootOf(tree_)},
        robot_{usda::PrimName(t_urdf.robot_name().empty() ? "robot" : t_urdf.robot_name())},
        layer_{{std::format("defaultPrim = {}", usda::Quoted(robot_)), "metersPerUnit = 1", "upAxis = \"Z\"",
                "kilogramsPerUnit = 1",
                std::format("doc = {}", usda::Quoted(t_options.source.empty()
                                                         ? std::string{"Written by hexapod_convert"}
                                                         : "Written by hexapod_convert from " + t_options.source))}} {}

  UsdExport Run() {
    const std::vector<std::string> frames = MarkFrames(tree_);
    if (!frames.empty()) {
      result_.warnings.push_back(
          std::format("{} link(s) have no shape and hang by floating joints alone: written as plain transforms, "
                      "not as bodies: {}",
                      frames.size(), List(frames)));
    }
    result_.frames = frames.size();
    Place(root_, std::format("/{}/Geometry", robot_));
    if (placed_ != tree_.size()) {
      throw std::runtime_error("some links of the URDF form a loop apart from the root");
    }

    layer_.Open("def", "Xform", robot_, {"kind = \"component\""});
    WriteMeshes();
    layer_.Open("def", "Scope", "Geometry");
    WriteLink(root_);
    layer_.Close();
    layer_.Open("def", "Scope", "Physics");
    WriteJoints();
    layer_.Close();
    layer_.Close();
    result_.text = layer_.Text();
    return std::move(result_);
  }

 private:
  /** @brief Gives every link its prim path, parents first, and counts the links reached. */
  void Place(const std::string& t_link, const std::string& t_under) {
    Node& node = tree_.find(t_link)->second;
    node.path = std::format("{}/{}", t_under, names_[t_under].Take(t_link));
    ++placed_;
    for (const UrdfJoint* joint : node.below) {
      Place(joint->child, node.path);
    }
  }

  [[nodiscard]] const Node& NodeOf(const std::string& t_link) const { return tree_.find(t_link)->second; }

  /** @brief A joint that USD writes: between two bodies, and not `floating`. */
  [[nodiscard]] bool Written(const UrdfJoint& t_joint) const {
    return t_joint.type != kFloating && NodeOf(t_joint.parent).body && NodeOf(t_joint.child).body;
  }

  /** @brief A body that no written joint holds from above, and that holds others. */
  [[nodiscard]] bool LeadsAnArticulation(const Node& t_node) const {
    const bool held = t_node.above != nullptr && Written(*t_node.above);
    const bool holds =
        std::ranges::any_of(t_node.below, [this](const UrdfJoint* t_joint) { return Written(*t_joint); });
    return t_node.body && !held && holds;
  }

  /** @brief Every mesh file once, as a class the shapes refer to: a class is not drawn. */
  void WriteMeshes() {
    std::vector<const Shape*> shapes;
    for (const UrdfLink& link : urdf_->links()) {
      for (const auto* list : {&link.visuals, &link.collisions}) {
        for (const Shape& shape : *list) {
          if (shape.kind == ShapeKind::kMesh) {
            shapes.push_back(&shape);
          }
        }
      }
    }
    if (shapes.empty()) {
      return;
    }
    layer_.Open("def", "Scope", "Meshes");
    usda::SiblingNames names;
    for (const Shape* shape : shapes) {
      const std::string key = MeshKey(*shape);
      if (mesh_paths_.contains(key)) {
        continue;
      }
      const std::string name = names.Take(std::filesystem::path{shape->uri}.stem().string());
      mesh_paths_.emplace(key, std::format("/{}/Meshes/{}", robot_, name));
      try {
        WriteMesh(name, Welded((*meshes_)(*shape)));
      } catch (const std::runtime_error& error) {
        throw std::runtime_error(std::format("mesh '{}': {}", shape->uri, error.what()));
      }
    }
    layer_.Close();
  }

  void WriteMesh(const std::string& t_name, const TriangleMesh& t_mesh) {
    if (t_mesh.triangles.empty()) {
      throw std::runtime_error("it holds no triangle");
    }
    Eigen::Vector3d low = t_mesh.points.front();
    Eigen::Vector3d high = low;
    std::vector<std::string> points;
    points.reserve(t_mesh.points.size());
    for (const Eigen::Vector3d& point : t_mesh.points) {
      low = low.cwiseMin(point);
      high = high.cwiseMax(point);
      points.push_back(usda::SingleTriple(point));
    }
    std::vector<std::string> indices;
    indices.reserve(t_mesh.triangles.size() * 3);
    for (const auto& triangle : t_mesh.triangles) {
      for (const std::uint32_t corner : triangle) {
        indices.push_back(std::to_string(corner));
      }
    }
    layer_.Open("class", "Mesh", t_name);
    layer_.Line("uniform token subdivisionScheme = \"none\"");
    layer_.Line("uniform token orientation = \"rightHanded\"");
    layer_.Line(std::format("float3[] extent = [{}, {}]", usda::SingleTriple(low), usda::SingleTriple(high)));
    layer_.Array("point3f[] points", points, kPointsPerLine);
    layer_.Array("int[] faceVertexCounts", std::vector<std::string>(t_mesh.triangles.size(), "3"), kIndicesPerLine);
    layer_.Array("int[] faceVertexIndices", indices, kIndicesPerLine);
    layer_.Close();
    ++result_.meshes;
    result_.triangles += t_mesh.triangles.size();
  }

  /** @brief The transform of a prim in its parent; nothing is written for no transform at all. */
  void WritePose(const Pose& t_pose, const std::optional<Eigen::Vector3d>& t_scale = {}) {
    std::string order;
    const auto add = [&order](std::string_view t_op) {
      order += std::format("{}\"xformOp:{}\"", order.empty() ? "" : ", ", t_op);
    };
    if (!t_pose.translation.isZero(0.0)) {
      layer_.Line(std::format("double3 xformOp:translate = {}", usda::Triple(t_pose.translation)));
      add("translate");
    }
    if (!t_pose.rotation.isIdentity(0.0)) {
      layer_.Line(std::format("quatf xformOp:orient = {}", usda::Quaternion(Eigen::Quaterniond{t_pose.rotation})));
      add("orient");
    }
    if (t_scale) {
      layer_.Line(std::format("float3 xformOp:scale = {}", usda::SingleTriple(*t_scale)));
      add("scale");
    }
    if (!order.empty()) {
      layer_.Line(std::format("uniform token[] xformOpOrder = [{}]", order));
    }
  }

  void WriteMass(const UrdfLink& t_link) {
    if (const auto defect = PhysicalDefect(*t_link.inertial)) {
      throw std::runtime_error(std::format(
          "link '{}': {}. Run 'hexapod_convert inertia' to derive its mass from the meshes", t_link.name, *defect));
    }
    const PrincipalInertia principal = PrincipalInertiaOf(t_link.inertial->inertia);
    layer_.Line(std::format("float physics:mass = {}", usda::Single(t_link.inertial->mass)));
    layer_.Line(std::format("point3f physics:centerOfMass = {}", usda::SingleTriple(t_link.inertial->centre)));
    layer_.Line(std::format("float3 physics:diagonalInertia = {}", usda::SingleTriple(principal.moments)));
    layer_.Line(std::format("quatf physics:principalAxes = {}", usda::Quaternion(principal.axes)));
  }

  /** @brief One visual or collision. A collision is a guide: renderers leave it out. */
  void WriteShape(const Shape& t_shape, std::string_view t_wanted, bool t_collides, usda::SiblingNames& t_names) {
    std::vector<std::string> metadata;
    std::string type{"Mesh"};
    std::optional<Eigen::Vector3d> scale;
    std::vector<std::string> lines;
    switch (t_shape.kind) {
      case ShapeKind::kMesh:
        metadata.push_back(std::format("prepend references = <{}>", mesh_paths_.at(MeshKey(t_shape))));
        break;
      case ShapeKind::kBox:
        type = "Cube";
        scale = t_shape.size;
        lines = {"double size = 1", std::format("float3[] extent = [({0}, {0}, {0}), ({1}, {1}, {1})]",
                                                usda::Single(-kHalf), usda::Single(kHalf))};
        break;
      case ShapeKind::kCylinder: {
        type = "Cylinder";
        const Eigen::Vector3d reach{t_shape.size[0], t_shape.size[0], t_shape.size[1] * kHalf};
        lines = {"uniform token axis = \"Z\"", std::format("double radius = {}", usda::Real(t_shape.size[0])),
                 std::format("double height = {}", usda::Real(t_shape.size[1])),
                 std::format("float3[] extent = [{}, {}]", usda::SingleTriple(-reach), usda::SingleTriple(reach))};
        break;
      }
      case ShapeKind::kSphere: {
        type = "Sphere";
        const Eigen::Vector3d reach = Eigen::Vector3d::Constant(t_shape.size[0]);
        lines = {std::format("double radius = {}", usda::Real(t_shape.size[0])),
                 std::format("float3[] extent = [{}, {}]", usda::SingleTriple(-reach), usda::SingleTriple(reach))};
        break;
      }
    }
    if (t_collides) {
      metadata.emplace_back(t_shape.kind == ShapeKind::kMesh
                                ? R"(prepend apiSchemas = ["PhysicsCollisionAPI", "PhysicsMeshCollisionAPI"])"
                                : R"(prepend apiSchemas = ["PhysicsCollisionAPI"])");
    }
    const std::string name = t_names.Take(t_wanted);
    layer_.Open("def", type, name, metadata);
    if (name != t_shape.name && !t_shape.name.empty()) {
      layer_.Line(std::format("custom string urdf:name = {}", usda::Quoted(t_shape.name)));
    }
    for (const std::string& line : lines) {
      layer_.Line(line);
    }
    if (t_collides) {
      layer_.Line("uniform token purpose = \"guide\"");
      if (t_shape.kind == ShapeKind::kMesh) {
        // A body that moves cannot collide as a triangle mesh: every engine wants it convex.
        layer_.Line("uniform token physics:approximation = \"convexHull\"");
      }
    } else if (t_shape.colour) {
      const Eigen::Vector4d& colour = *t_shape.colour;
      layer_.Line(std::format("color3f[] primvars:displayColor = [{}]", usda::SingleTriple(colour.head<3>())));
      if (colour[3] < 1.0) {
        layer_.Line(std::format("float[] primvars:displayOpacity = [{}]", usda::Single(colour[3])));
      }
    }
    WritePose(t_shape.pose, scale);
    layer_.Close();
  }

  void WriteLink(const std::string& t_name) {
    const Node& node = NodeOf(t_name);
    const UrdfLink& link = *node.link;
    std::vector<std::string> schemas;
    if (node.body) {
      schemas.emplace_back("\"PhysicsRigidBodyAPI\"");
      if (link.inertial) {
        schemas.emplace_back("\"PhysicsMassAPI\"");
      } else {
        result_.warnings.push_back(std::format(
            "link '{}' has no <inertial>: a simulator will make up its mass from its colliders", link.name));
      }
      if (options_->base == Base::kFloating && LeadsAnArticulation(node)) {
        schemas.emplace_back("\"PhysicsArticulationRootAPI\"");
      }
      ++result_.bodies;
    }
    const std::string prim = node.path.substr(node.path.rfind('/') + 1);
    layer_.Open("def", "Xform", prim,
                schemas.empty() ? std::vector<std::string>{}
                                : std::vector<std::string>{std::format("prepend apiSchemas = [{}]", List(schemas))});
    if (prim != link.name) {
      layer_.Line(std::format("custom string urdf:name = {}", usda::Quoted(link.name)));
    }
    if (node.above != nullptr) {
      WritePose(node.above->origin);
    }
    if (node.body && link.inertial) {
      WriteMass(link);
    }
    usda::SiblingNames& names = names_[node.path];
    for (const Shape& shape : link.visuals) {
      WriteShape(shape, shape.name.empty() ? "visual" : shape.name, false, names);
    }
    for (const Shape& shape : link.collisions) {
      WriteShape(shape, (shape.name.empty() ? "" : shape.name + "_") + "collision", true, names);
    }
    for (const UrdfJoint* joint : node.below) {
      WriteLink(joint->child);
    }
    layer_.Close();
  }

  void WriteJoints() {
    usda::SiblingNames names;
    if (options_->base == Base::kFixed) {
      for (const UrdfLink& link : urdf_->links()) {
        const Node& node = NodeOf(link.name);
        const bool held = node.above != nullptr && Written(*node.above);
        if (!node.body || held) {
          continue;
        }
        // No body0: the other end of the joint is the world.
        layer_.Open("def", "PhysicsFixedJoint", names.Take("world_" + link.name),
                    LeadsAnArticulation(node)
                        ? std::vector<std::string>{"prepend apiSchemas = [\"PhysicsArticulationRootAPI\"]"}
                        : std::vector<std::string>{});
        layer_.Line(std::format("rel physics:body1 = <{}>", node.path));
        layer_.Close();
        ++result_.joints;
      }
    }
    for (const UrdfJoint& joint : urdf_->joints()) {
      // A link that only marks a place has floating joints alone, so nothing else is left out.
      if (Written(joint)) {
        WriteJoint(joint, names.Take(joint.name));
      }
    }
  }

  void WriteJoint(const UrdfJoint& t_joint, const std::string& t_prim) {
    const JointKind& kind = KindOf(t_joint);
    if (kind.limited && !(t_joint.lower && t_joint.upper)) {
      throw std::runtime_error(
          std::format("joint '{}' is {} and its <limit> lacks lower or upper", t_joint.name, t_joint.type));
    }
    const bool driven = !kind.drive.empty() && t_joint.effort.has_value();
    layer_.Open("def", kind.prim, t_prim,
                driven
                    ? std::vector<std::string>{std::format("prepend apiSchemas = [\"PhysicsDriveAPI:{}\"]", kind.drive)}
                    : std::vector<std::string>{});
    if (t_prim != t_joint.name) {
      layer_.Line(std::format("custom string urdf:name = {}", usda::Quoted(t_joint.name)));
    }
    // The frame of the joint: at the origin of the URDF joint on the parent, at the origin
    // of the child. Both ends carry the turn that brings the named axis onto the real one.
    const HingeAxis axis = kind.drive.empty() ? HingeAxis{} : HingeAxisOf(t_joint.axis);
    const Eigen::Quaterniond origin{t_joint.origin.rotation};
    layer_.Line(std::format("rel physics:body0 = <{}>", NodeOf(t_joint.parent).path));
    layer_.Line(std::format("rel physics:body1 = <{}>", NodeOf(t_joint.child).path));
    layer_.Line(std::format("point3f physics:localPos0 = {}", usda::SingleTriple(t_joint.origin.translation)));
    layer_.Line(std::format("quatf physics:localRot0 = {}", usda::Quaternion(origin * axis.turn)));
    layer_.Line("point3f physics:localPos1 = (0, 0, 0)");
    layer_.Line(std::format("quatf physics:localRot1 = {}", usda::Quaternion(axis.turn)));
    if (!kind.drive.empty()) {
      layer_.Line(std::format("uniform token physics:axis = \"{}\"", axis.token));
    }
    if (kind.limited) {
      layer_.Line(std::format("float physics:lowerLimit = {}", usda::Single(*t_joint.lower * kind.scale)));
      layer_.Line(std::format("float physics:upperLimit = {}", usda::Single(*t_joint.upper * kind.scale)));
    }
    if (driven) {
      layer_.Line(std::format("float drive:{}:physics:maxForce = {}", kind.drive, usda::Single(*t_joint.effort)));
    }
    // The limits of the URDF as it wrote them, for the way back.
    if (t_joint.effort) {
      layer_.Line(std::format("custom float urdf:limit:effort = {}", usda::Single(*t_joint.effort)));
    }
    if (t_joint.velocity) {
      layer_.Line(std::format("custom float urdf:limit:velocity = {}", usda::Single(*t_joint.velocity)));
    }
    layer_.Close();
    ++result_.joints;
  }

  // The three outlive the writer: it is made and run inside one call of ToUsda.
  const UrdfDocument* urdf_;
  const UsdOptions* options_;
  const ShapeMeshSource* meshes_;
  Tree tree_;
  std::string root_;
  std::string robot_;
  usda::Layer layer_;
  std::map<std::string, usda::SiblingNames, std::less<>> names_;
  std::map<std::string, std::string, std::less<>> mesh_paths_;
  std::size_t placed_{0};
  UsdExport result_;
};

}  // namespace

HingeAxis HingeAxisOf(const Eigen::Vector3d& t_axis) {
  constexpr std::array<char, 3> kTokens{'X', 'Y', 'Z'};
  for (std::size_t index = 0; index < kTokens.size(); ++index) {
    const Eigen::Vector3d basis = Eigen::Vector3d::Unit(static_cast<Eigen::Index>(index));
    if ((t_axis - basis).norm() < kAligned) {
      return {.token = kTokens.at(index), .turn = Eigen::Quaterniond::Identity()};
    }
    if ((t_axis + basis).norm() < kAligned) {
      // Half a turn about the next basis vector: exact, where the shortest turn between
      // opposite vectors is not defined.
      const Eigen::Vector3d about = Eigen::Vector3d::Unit(static_cast<Eigen::Index>((index + 1) % kTokens.size()));
      return {.token = kTokens.at(index), .turn = Eigen::Quaterniond{Eigen::AngleAxisd{std::numbers::pi, about}}};
    }
  }
  return {.token = 'X', .turn = Eigen::Quaterniond::FromTwoVectors(Eigen::Vector3d::UnitX(), t_axis)};
}

PrincipalInertia PrincipalInertiaOf(const Eigen::Matrix3d& t_inertia) {
  const Eigen::SelfAdjointEigenSolver<Eigen::Matrix3d> solver{t_inertia};
  if (solver.info() != Eigen::Success) {
    throw std::runtime_error("the principal axes of an inertia could not be found");
  }
  Eigen::Matrix3d axes = solver.eigenvectors();
  for (const Eigen::Index column : {0, 1}) {
    Eigen::Index largest = 0;
    axes.col(column).cwiseAbs().maxCoeff(&largest);
    if (axes(largest, column) < 0.0) {
      axes.col(column) = -axes.col(column);
    }
  }
  axes.col(2) = axes.col(0).cross(axes.col(1));
  return {.moments = solver.eigenvalues(), .axes = Eigen::Quaterniond{axes}.normalized()};
}

UsdExport ToUsda(const UrdfDocument& t_urdf, const UsdOptions& t_options, const ShapeMeshSource& t_meshes) {
  return Writer{t_urdf, t_options, t_meshes}.Run();
}

}  // namespace hexapod::convert

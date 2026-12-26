/**
 * @file test_usd_export.cpp
 * @brief What a URDF becomes in USD: bodies, masses, joints, meshes, and what is refused.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>

#include "hexapod_convert/usd_export.h"
#include "shapes.h"

namespace {

using hexapod::convert::Base;
using hexapod::convert::HingeAxis;
using hexapod::convert::HingeAxisOf;
using hexapod::convert::PrincipalInertia;
using hexapod::convert::PrincipalInertiaOf;
using hexapod::convert::Shape;
using hexapod::convert::ToUsda;
using hexapod::convert::TriangleMesh;
using hexapod::convert::UrdfDocument;
using hexapod::convert::UsdExport;
using hexapod::convert::testing::Box;

constexpr double kTight{1e-9};
constexpr double kEdge{0.1};
constexpr double kSmallest{0.002};
constexpr double kMiddle{0.003};
constexpr double kLargest{0.004};
constexpr double kTiltAboutX{0.4};
constexpr double kTiltAboutZ{-1.1};
constexpr double kOblique{-3.0};
constexpr double kNearlyOpposite{1e-3};

/**
 * A body with a leg on a hinge that points backwards, a place that marks where the foot
 * rests, and the root link the exporter of this robot hangs everything from.
 */
const std::string kModel = R"(<robot name="Two legs">
  <material name="grey"><color rgba="0.2 0.4 0.6 1"/></material>
  <link name="root"><inertial><mass value="0.001"/>
    <inertia ixx="1e-6" ixy="0" ixz="0" iyy="1e-6" iyz="0" izz="1e-6"/></inertial></link>
  <link name="body">
    <inertial><origin xyz="0.01 0 0"/><mass value="0.5"/>
      <inertia ixx="0.002" ixy="0" ixz="0" iyy="0.003" iyz="0" izz="0.004"/></inertial>
    <visual name="body"><geometry><mesh filename="cube.dae"/></geometry><material name="grey"/></visual>
    <collision name="body"><origin xyz="0 0 0.05"/><geometry><box size="0.1 0.2 0.3"/></geometry></collision>
  </link>
  <link name="leg">
    <inertial><mass value="0.1"/>
      <inertia ixx="0.001" ixy="0" ixz="0" iyy="0.001" iyz="0" izz="0.001"/></inertial>
    <visual name="leg.000"><geometry><mesh filename="cube.dae"/></geometry></visual>
    <collision name="leg.000"><geometry><mesh filename="cube.dae"/></geometry></collision>
  </link>
  <link name="foot"><inertial><mass value="0.001"/>
    <inertia ixx="1e-6" ixy="0" ixz="0" iyy="1e-6" iyz="0" izz="1e-6"/></inertial></link>
  <joint name="float" type="floating"><parent link="root"/><child link="body"/></joint>
  <joint name="rest" type="floating"><parent link="root"/><child link="foot"/>
    <origin xyz="0.1 0 -0.1"/></joint>
  <joint name="hip" type="revolute"><parent link="body"/><child link="leg"/>
    <origin xyz="0.05 0 0" rpy="0 0 1.5707963267948966"/><axis xyz="0 0 -1"/>
    <limit lower="-1.5707963267948966" upper="0.7853981633974483" effort="1.5" velocity="2"/></joint>
</robot>)";

TriangleMesh Cube(const Shape& /*unused*/) { return Box({kEdge, kEdge, kEdge}); }

UsdExport Export(const std::string& t_urdf, Base t_base = Base::kFloating) {
  return ToUsda(UrdfDocument{t_urdf}, {.base = t_base, .source = "two.urdf"}, Cube);
}

bool Has(const UsdExport& t_usd, std::string_view t_text) { return t_usd.text.find(t_text) != std::string::npos; }

std::size_t Count(const std::string& t_text, std::string_view t_part) {
  std::size_t count = 0;
  for (std::size_t found = t_text.find(t_part); found != std::string::npos; found = t_text.find(t_part, found + 1)) {
    ++count;
  }
  return count;
}

/** @brief `t_model` with `t_old` replaced by `t_new`, which has to be there. */
std::string With(std::string t_model, std::string_view t_old, std::string_view t_new) {
  const std::size_t found = t_model.find(t_old);
  EXPECT_NE(found, std::string::npos) << t_old;
  return t_model.replace(found, t_old.size(), t_new);
}

TEST(HingeAxis, NamesABasisAxisAndLeavesTheFrameAlone) {
  const std::array<char, 3> tokens{'X', 'Y', 'Z'};
  for (std::size_t index = 0; index < tokens.size(); ++index) {
    const HingeAxis axis = HingeAxisOf(Eigen::Vector3d::Unit(static_cast<Eigen::Index>(index)));
    EXPECT_EQ(axis.token, tokens.at(index));
    EXPECT_TRUE(axis.turn.isApprox(Eigen::Quaterniond::Identity(), kTight));
  }
}

TEST(HingeAxis, TurnsTheFrameSoThatAnyAxisKeepsItsDirection) {
  const std::array<Eigen::Vector3d, 5> axes{{{0.0, 0.0, -1.0},
                                             {-1.0, 0.0, 0.0},
                                             {0.0, -1.0, 0.0},
                                             Eigen::Vector3d{1.0, 1.0, kOblique}.normalized(),
                                             Eigen::Vector3d{-1.0, kNearlyOpposite, 0.0}.normalized()}};
  for (const Eigen::Vector3d& wanted : axes) {
    const HingeAxis axis = HingeAxisOf(wanted);
    const Eigen::Vector3d named = Eigen::Vector3d::Unit(axis.token - 'X');
    EXPECT_TRUE((axis.turn * named).isApprox(wanted, kTight)) << wanted.transpose();
    EXPECT_NEAR(axis.turn.norm(), 1.0, kTight);
  }
}

TEST(PrincipalInertia, GivesBackTheTensorItCameFrom) {
  Eigen::Matrix3d diagonal = Eigen::Matrix3d::Zero();
  diagonal.diagonal() << kSmallest, kMiddle, kLargest;
  const Eigen::Matrix3d tilt = (Eigen::AngleAxisd{kTiltAboutX, Eigen::Vector3d::UnitX()} *
                                Eigen::AngleAxisd{kTiltAboutZ, Eigen::Vector3d::UnitZ()})
                                   .toRotationMatrix();
  const Eigen::Matrix3d inertia = tilt * diagonal * tilt.transpose();

  const PrincipalInertia principal = PrincipalInertiaOf(inertia);
  const Eigen::Matrix3d axes = principal.axes.toRotationMatrix();
  EXPECT_TRUE((axes * principal.moments.asDiagonal() * axes.transpose()).isApprox(inertia, kTight));
  EXPECT_TRUE(principal.moments.isApprox(diagonal.diagonal(), kTight));
  EXPECT_NEAR(axes.determinant(), 1.0, kTight);
}

TEST(PrincipalInertia, OfAnAlignedBodyIsTheBodyFrame) {
  Eigen::Matrix3d inertia = Eigen::Matrix3d::Zero();
  inertia.diagonal() << kSmallest, kMiddle, kLargest;
  EXPECT_TRUE(PrincipalInertiaOf(inertia).axes.isApprox(Eigen::Quaterniond::Identity(), kTight));
}

TEST(UsdExport, WritesAStageInMetresWithZUp) {
  const UsdExport usd = Export(kModel);
  EXPECT_TRUE(usd.text.starts_with("#usda 1.0\n"));
  EXPECT_TRUE(Has(usd, "defaultPrim = \"Two_legs\""));
  EXPECT_TRUE(Has(usd, "metersPerUnit = 1"));
  EXPECT_TRUE(Has(usd, "upAxis = \"Z\""));
  EXPECT_TRUE(Has(usd, "kilogramsPerUnit = 1"));
  EXPECT_TRUE(Has(usd, "from two.urdf"));
}

TEST(UsdExport, NestsTheLinksAsBodiesWithTheirMass) {
  const UsdExport usd = Export(kModel);
  EXPECT_EQ(usd.bodies, 2U);
  EXPECT_TRUE(Has(usd, "rel physics:body1 = </Two_legs/Geometry/root/body/leg>"));
  EXPECT_TRUE(Has(usd, "float physics:mass = 0.5"));
  EXPECT_TRUE(Has(usd, "point3f physics:centerOfMass = (0.01, 0, 0)"));
  EXPECT_TRUE(Has(usd, "float3 physics:diagonalInertia = (0.002, 0.003, 0.004)"));
  EXPECT_TRUE(Has(usd, "quatf physics:principalAxes = (1, 0, 0, 0)"));
}

TEST(UsdExport, PlacesALinkWhereItsJointPutsIt) {
  const UsdExport usd = Export(kModel);
  EXPECT_TRUE(Has(usd, "double3 xformOp:translate = (0.05, 0, 0)"));
  // A quarter turn about z, real part first.
  EXPECT_TRUE(Has(usd, "quatf xformOp:orient = (0.70710677, 0, 0, 0.70710677)"));
  EXPECT_TRUE(Has(usd, "uniform token[] xformOpOrder = [\"xformOp:translate\", \"xformOp:orient\"]"));
}

TEST(UsdExport, WritesAHingeInDegreesAboutTheAxisOfTheUrdf) {
  const UsdExport usd = Export(kModel);
  EXPECT_EQ(usd.joints, 1U);
  EXPECT_TRUE(Has(usd, "def PhysicsRevoluteJoint \"hip\""));
  EXPECT_TRUE(Has(usd, "rel physics:body0 = </Two_legs/Geometry/root/body>"));
  EXPECT_TRUE(Has(usd, "point3f physics:localPos0 = (0.05, 0, 0)"));
  EXPECT_TRUE(Has(usd, "point3f physics:localPos1 = (0, 0, 0)"));
  EXPECT_TRUE(Has(usd, "uniform token physics:axis = \"Z\""));
  // The axis points down: the frame is turned half way about x, the limits keep their sign.
  EXPECT_TRUE(Has(usd, "quatf physics:localRot1 = (0, 1, 0, 0)"));
  EXPECT_TRUE(Has(usd, "float physics:lowerLimit = -90"));
  EXPECT_TRUE(Has(usd, "float physics:upperLimit = 45"));
}

TEST(UsdExport, CarriesTheEffortAsADriveLimitAndAsTheUrdfWroteIt) {
  const UsdExport usd = Export(kModel);
  EXPECT_TRUE(Has(usd, "prepend apiSchemas = [\"PhysicsDriveAPI:angular\"]"));
  EXPECT_TRUE(Has(usd, "float drive:angular:physics:maxForce = 1.5"));
  EXPECT_TRUE(Has(usd, "custom float urdf:limit:effort = 1.5"));
  EXPECT_TRUE(Has(usd, "custom float urdf:limit:velocity = 2"));
}

TEST(UsdExport, AFloatingRobotLeadsItsArticulationFromTheBody) {
  const UsdExport usd = Export(kModel);
  EXPECT_TRUE(Has(usd,
                  "def Xform \"body\" (\n"
                  "                prepend apiSchemas = [\"PhysicsRigidBodyAPI\", \"PhysicsMassAPI\", "
                  "\"PhysicsArticulationRootAPI\"]"));
  EXPECT_FALSE(Has(usd, "PhysicsFixedJoint"));
}

TEST(UsdExport, AFixedBaseHoldsTheBodyToTheWorld) {
  const UsdExport usd = Export(kModel, Base::kFixed);
  EXPECT_EQ(usd.joints, 2U);
  EXPECT_TRUE(Has(usd,
                  "def PhysicsFixedJoint \"world_body\" (\n"
                  "            prepend apiSchemas = [\"PhysicsArticulationRootAPI\"]"));
  EXPECT_TRUE(Has(usd, "rel physics:body1 = </Two_legs/Geometry/root/body>\n        }"));
  EXPECT_EQ(Count(usd.text, "PhysicsArticulationRootAPI"), 1U);
}

TEST(UsdExport, ALinkThatOnlyMarksAPlaceIsNoBody) {
  const UsdExport usd = Export(kModel);
  EXPECT_EQ(usd.frames, 2U);
  EXPECT_TRUE(Has(usd, "def Xform \"foot\"\n"));
  EXPECT_TRUE(Has(usd, "def Xform \"root\"\n"));
  ASSERT_EQ(usd.warnings.size(), 1U);
  EXPECT_NE(usd.warnings.front().find("foot, root"), std::string::npos) << usd.warnings.front();
}

TEST(UsdExport, WritesAMeshOnceHoweverManyShapesUseIt) {
  const UsdExport usd = Export(kModel);
  EXPECT_EQ(usd.meshes, 1U);
  EXPECT_EQ(usd.triangles, 12U);
  EXPECT_EQ(Count(usd.text, "class Mesh \"cube\""), 1U);
  EXPECT_EQ(Count(usd.text, "prepend references = </Two_legs/Meshes/cube>"), 3U);
  EXPECT_TRUE(Has(usd, "uniform token subdivisionScheme = \"none\""));
  EXPECT_TRUE(Has(usd, "float3[] extent = [(0, 0, 0), (0.1, 0.1, 0.1)]"));
}

TEST(UsdExport, AVisualKeepsItsColourAndACollisionIsAGuide) {
  const UsdExport usd = Export(kModel);
  EXPECT_TRUE(Has(usd, "color3f[] primvars:displayColor = [(0.2, 0.4, 0.6)]"));
  EXPECT_TRUE(Has(usd,
                  "def Cube \"body_collision\" (\n"
                  "                    prepend apiSchemas = [\"PhysicsCollisionAPI\"]"));
  EXPECT_TRUE(Has(usd, "float3 xformOp:scale = (0.1, 0.2, 0.3)"));
  EXPECT_TRUE(Has(usd, "uniform token physics:approximation = \"convexHull\""));
  EXPECT_EQ(Count(usd.text, "uniform token purpose = \"guide\""), 2U);
}

TEST(UsdExport, ANameUsdCannotHoldIsKeptBesideTheOneItGets) {
  const UsdExport usd = Export(kModel);
  EXPECT_TRUE(Has(usd, "def Mesh \"leg_000\""));
  EXPECT_TRUE(Has(usd, "custom string urdf:name = \"leg.000\""));
}

TEST(UsdExport, IsTheSameTextEveryTime) { EXPECT_EQ(Export(kModel).text, Export(kModel).text); }

TEST(UsdExport, RefusesAJointUsdPhysicsHasNoneFor) {
  EXPECT_THROW(Export(With(kModel, "type=\"revolute\"", "type=\"planar\"")), std::runtime_error);
}

TEST(UsdExport, RefusesAHingeWithoutLimits) {
  EXPECT_THROW(Export(With(kModel, "lower=\"-1.5707963267948966\"", "")), std::runtime_error);
}

TEST(UsdExport, AContinuousJointHasNoLimits) {
  const UsdExport usd =
      Export(With(With(kModel, "type=\"revolute\"", "type=\"continuous\""), "lower=\"-1.5707963267948966\"", ""));
  EXPECT_TRUE(Has(usd, "def PhysicsRevoluteJoint \"hip\""));
  EXPECT_FALSE(Has(usd, "physics:lowerLimit"));
}

TEST(UsdExport, RefusesLinksThatAreNotOneTree) {
  // Two roots.
  EXPECT_THROW(Export(With(kModel,
                           "<joint name=\"float\" type=\"floating\"><parent link=\"root\"/>"
                           "<child link=\"body\"/></joint>",
                           "")),
               std::runtime_error);
  // A link with two parents.
  EXPECT_THROW(Export(With(kModel, "</robot>",
                           "<joint name=\"again\" type=\"fixed\"><parent link=\"root\"/>"
                           "<child link=\"leg\"/></joint></robot>")),
               std::runtime_error);
  // A joint to a link that is not there.
  EXPECT_THROW(Export(With(kModel, "<child link=\"leg\"/>", "<child link=\"nowhere\"/>")), std::runtime_error);
}

TEST(UsdExport, RefusesAMassNoBodyCanHave) {
  EXPECT_THROW(Export(With(kModel, "izz=\"0.004\"", "izz=\"0.04\"")), std::runtime_error);
}

TEST(UsdExport, SaysWhichMeshCouldNotBeRead) {
  try {
    static_cast<void>(ToUsda(UrdfDocument{kModel}, {},
                             [](const Shape&) -> TriangleMesh { throw std::runtime_error("no such file"); }));
    FAIL() << "a mesh that cannot be read was accepted";
  } catch (const std::runtime_error& error) {
    EXPECT_NE(std::string{error.what()}.find("cube.dae"), std::string::npos) << error.what();
  }
}

}  // namespace

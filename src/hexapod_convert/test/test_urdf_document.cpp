/**
 * @file test_urdf_document.cpp
 * @brief Reading a URDF, and changing one element of it without touching the rest.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>

#include "hexapod_convert/urdf_document.h"

namespace {

using hexapod::convert::MassProperties;
using hexapod::convert::ShapeKind;
using hexapod::convert::UrdfDocument;

constexpr double kTight{1e-12};
constexpr double kBoxX{0.1};
constexpr double kBoxY{0.2};
constexpr double kBoxZ{0.3};
constexpr double kGrey{0.5};
constexpr double kRadius{0.05};
constexpr double kLength{0.4};
constexpr double kLower{-1.0};
constexpr double kUpper{2.0};
constexpr double kEffort{3.0};
constexpr double kVelocity{4.0};

// Laid out the way Phobos writes it, odd indentation, comment and extension block included.
const std::string kModel = R"(<?xml version="1.0"?>
<!-- created with Phobos 1.0.1 -->
  <robot name="Two">

    <link name="base">
      <inertial>
        <origin xyz="0 0 0.5" rpy="0 0 1.5707963267948966"/>
        <mass value="2"/>
        <inertia ixx="1" ixy="0" ixz="0" iyy="2" iyz="0" izz="2.5"/>
      </inertial>
      <visual name="shell">
        <origin xyz="0.1 0 0" rpy="0 0 0"/>
        <geometry>
          <mesh filename="package://two/meshes/base.dae" scale="1 1 -1"/>
        </geometry>
      </visual>
      <visual><geometry><box size="1 1 1"/></geometry></visual>
    </link>

    <link name="arm">
      <visual>
        <geometry><mesh filename="arm.dae"/></geometry>
      </visual>
    </link>

    <link name="tip"/>

    <joint name="shoulder" type="revolute">
      <parent link="base"/> <child link="arm"/>
    </joint>
    <gazebo reference="arm"><material>Gazebo/Grey &gt; odd</material></gazebo>
  </robot>
)";

// A body that is small and lopsided, as a link of this robot is.
constexpr double kMass{0.25};
constexpr double kCentreX{0.001};
constexpr double kCentreY{-0.002};
constexpr double kCentreZ{0.003};
constexpr double kMomentX{1e-4};
constexpr double kMomentY{2e-4};
constexpr double kMomentZ{2.5e-4};
constexpr double kProductXy{1e-5};

MassProperties Body() {
  MassProperties body{.mass = kMass};
  body.centre = {kCentreX, kCentreY, kCentreZ};
  body.inertia.diagonal() << kMomentX, kMomentY, kMomentZ;
  body.inertia(0, 1) = body.inertia(1, 0) = kProductXy;
  return body;
}

TEST(UrdfDocument, LinksVisualsAndJointsAreRead) {
  const UrdfDocument urdf{kModel};

  EXPECT_EQ(urdf.robot_name(), "Two");
  ASSERT_EQ(urdf.links().size(), 3U);
  const auto& base = urdf.links()[0];
  // The box is a visual too, but not a mesh.
  ASSERT_EQ(base.meshes.size(), 1U);
  EXPECT_EQ(base.meshes[0].name, "shell");
  EXPECT_EQ(base.meshes[0].uri, "package://two/meshes/base.dae");
  EXPECT_TRUE(base.meshes[0].scale.isApprox(Eigen::Vector3d{1.0, 1.0, -1.0}));
  EXPECT_TRUE(base.meshes[0].pose.translation.isApprox(Eigen::Vector3d{0.1, 0.0, 0.0}));
  // No scale means one, no origin means the frame of the link.
  EXPECT_TRUE(urdf.links()[1].meshes[0].scale.isApprox(Eigen::Vector3d::Ones()));
  EXPECT_TRUE(urdf.links()[1].meshes[0].pose.rotation.isIdentity());

  ASSERT_EQ(urdf.joints().size(), 1U);
  EXPECT_EQ(urdf.joints()[0].type, "revolute");
  EXPECT_EQ(urdf.joints()[0].parent, "base");
  EXPECT_EQ(urdf.joints()[0].child, "arm");
}

/** @brief Shapes of every kind, a colour by name and one of its own, joints with and without limits. */
const std::string kShapes = R"(<robot name="Shapes">
  <material name="grey"><color rgba="0.5 0.5 0.5 1"/></material>
  <link name="base">
    <visual name="plate"><geometry><box size="0.1 0.2 0.3"/></geometry><material name="grey"/></visual>
    <visual><geometry><sphere radius="0.05"/></geometry>
      <material name="red"><color rgba="1 0 0 0.5"/></material></visual>
    <collision><origin xyz="0 0 0.1"/><geometry><cylinder radius="0.02" length="0.4"/></geometry></collision>
  </link>
  <link name="arm"><collision><geometry><mesh filename="arm.dae" scale="1 -1 1"/></geometry></collision></link>
  <link name="hand"/>
  <joint name="hinge" type="revolute"><parent link="base"/><child link="arm"/>
    <origin xyz="0 0 0.3" rpy="0 0 0"/><axis xyz="0 0 -2"/>
    <limit lower="-1" upper="2" effort="3" velocity="4"/></joint>
  <joint name="weld" type="fixed"><parent link="arm"/><child link="hand"/></joint>
</robot>)";

TEST(UrdfDocument, EveryKindOfShapeIsReadWithItsSizeAndColour) {
  const UrdfDocument urdf{kShapes};
  const auto& base = urdf.links().at(0);
  ASSERT_EQ(base.visuals.size(), 2U);
  EXPECT_EQ(base.visuals[0].kind, ShapeKind::kBox);
  EXPECT_EQ(base.visuals[0].name, "plate");
  EXPECT_TRUE(base.visuals[0].size.isApprox(Eigen::Vector3d{kBoxX, kBoxY, kBoxZ}, kTight));
  ASSERT_TRUE(base.visuals[0].colour.has_value());
  EXPECT_TRUE(base.visuals[0].colour->isApprox(Eigen::Vector4d{kGrey, kGrey, kGrey, 1.0}, kTight));
  EXPECT_EQ(base.visuals[1].kind, ShapeKind::kSphere);
  EXPECT_NEAR(base.visuals[1].size[0], kRadius, kTight);
  EXPECT_TRUE(base.visuals[1].colour->isApprox(Eigen::Vector4d{1.0, 0.0, 0.0, kGrey}, kTight));

  ASSERT_EQ(base.collisions.size(), 1U);
  EXPECT_EQ(base.collisions[0].kind, ShapeKind::kCylinder);
  EXPECT_NEAR(base.collisions[0].size[1], kLength, kTight);
  EXPECT_NEAR(base.collisions[0].pose.translation.z(), kBoxX, kTight);
  EXPECT_FALSE(base.collisions[0].colour.has_value());

  const auto& arm = urdf.links().at(1);
  EXPECT_TRUE(arm.visuals.empty());
  ASSERT_EQ(arm.collisions.size(), 1U);
  EXPECT_EQ(arm.collisions[0].kind, ShapeKind::kMesh);
  EXPECT_EQ(arm.collisions[0].uri, "arm.dae");
  EXPECT_TRUE(arm.collisions[0].size.isApprox(Eigen::Vector3d{1.0, -1.0, 1.0}, kTight));
}

TEST(UrdfDocument, AJointIsReadWithItsFrameItsAxisAndItsLimits) {
  const UrdfDocument urdf{kShapes};
  const auto& hinge = urdf.joints().at(0);
  EXPECT_NEAR(hinge.origin.translation.z(), kBoxZ, kTight);
  // The axis is made of length one.
  EXPECT_TRUE(hinge.axis.isApprox(Eigen::Vector3d{0.0, 0.0, -1.0}, kTight));
  EXPECT_EQ(hinge.lower, kLower);
  EXPECT_EQ(hinge.upper, kUpper);
  EXPECT_EQ(hinge.effort, kEffort);
  EXPECT_EQ(hinge.velocity, kVelocity);

  const auto& weld = urdf.joints().at(1);
  EXPECT_TRUE(weld.axis.isApprox(Eigen::Vector3d::UnitX(), kTight));
  EXPECT_FALSE(weld.lower.has_value());
  EXPECT_FALSE(weld.effort.has_value());
}

TEST(UrdfDocument, AShapeOrAnAxisThatMeansNothingIsRefused) {
  const auto with = [](std::string_view t_old, std::string_view t_new) {
    std::string model = kShapes;
    const std::size_t found = model.find(t_old);
    EXPECT_NE(found, std::string::npos) << t_old;
    return model.replace(found, t_old.size(), t_new);
  };
  EXPECT_THROW(UrdfDocument{with("<sphere radius=\"0.05\"/>", "")}, std::runtime_error);
  EXPECT_THROW(UrdfDocument{with("<sphere radius=\"0.05\"/>", "<sphere/>")}, std::runtime_error);
  EXPECT_THROW(UrdfDocument{with("<axis xyz=\"0 0 -2\"/>", "<axis xyz=\"0 0 0\"/>")}, std::runtime_error);
  EXPECT_THROW(UrdfDocument{with("rgba=\"1 0 0 0.5\"", "rgba=\"1 0 0\"")}, std::runtime_error);
}

TEST(UrdfDocument, AnInertialIsReadInTheFrameOfTheLink) {
  const UrdfDocument urdf{kModel};

  ASSERT_TRUE(urdf.links()[0].inertial.has_value());
  const MassProperties& body = *urdf.links()[0].inertial;
  EXPECT_DOUBLE_EQ(body.mass, 2.0);
  EXPECT_TRUE(body.centre.isApprox(Eigen::Vector3d{0.0, 0.0, 0.5}));
  // Its frame is turned a quarter about z: what it calls x is the link's y.
  EXPECT_NEAR(body.inertia(0, 0), 2.0, kTight);
  EXPECT_NEAR(body.inertia(1, 1), 1.0, kTight);
  EXPECT_NEAR(body.inertia(2, 2), 2.5, kTight);
  EXPECT_FALSE(urdf.links()[1].inertial.has_value());
}

TEST(UrdfDocument, UntouchedItIsTheSameText) { EXPECT_EQ(UrdfDocument{kModel}.Text(), kModel); }

TEST(UrdfDocument, ReplacingAnInertialLeavesEveryOtherByteAlone) {
  UrdfDocument urdf{kModel};
  urdf.SetInertial("base", Body(), "from the meshes");

  const std::string text = urdf.Text();

  const std::size_t was_begin = kModel.find("<inertial>");
  const std::size_t was_end = kModel.find("</inertial>") + std::string{"</inertial>"}.size();
  const std::size_t now_end = text.find("</inertial>") + std::string{"</inertial>"}.size();
  EXPECT_EQ(text.substr(0, was_begin), kModel.substr(0, was_begin));
  EXPECT_EQ(text.substr(now_end), kModel.substr(was_end));
  EXPECT_NE(text.find("      <inertial>\n        <!-- from the meshes -->\n"
                      "        <origin xyz=\"0.001 -0.002 0.003\" rpy=\"0 0 0\"/>\n"
                      "        <mass value=\"0.25\"/>\n"
                      "        <inertia ixx=\"0.0001\" ixy=\"1e-05\" ixz=\"0\" iyy=\"0.0002\" "
                      "iyz=\"0\" izz=\"0.00025\"/>\n      </inertial>\n      <visual name"),
            std::string::npos)
      << text;
}

TEST(UrdfDocument, WhatIsWrittenReadsBackAsWhatWasSet) {
  UrdfDocument urdf{kModel};
  urdf.SetInertial("base", Body(), "");
  urdf.SetInertial("arm", Body(), "added");
  urdf.SetInertial("tip", Body(), "opened");

  const UrdfDocument again{urdf.Text()};

  ASSERT_EQ(again.links().size(), 3U);
  for (const auto& link : again.links()) {
    ASSERT_TRUE(link.inertial.has_value()) << link.name;
    EXPECT_NEAR(link.inertial->mass, 0.25, kTight) << link.name;
    EXPECT_TRUE(link.inertial->centre.isApprox(Body().centre)) << link.name;
    EXPECT_TRUE(link.inertial->inertia.isApprox(Body().inertia)) << link.name;
  }
  // Everything the edit had no business with is still there.
  EXPECT_EQ(again.links()[0].meshes.size(), 1U);
  EXPECT_EQ(again.joints().size(), 1U);
  EXPECT_NE(urdf.Text().find("<gazebo reference=\"arm\"><material>Gazebo/Grey &gt; odd"), std::string::npos);
  EXPECT_NE(urdf.Text().find("<!-- created with Phobos 1.0.1 -->"), std::string::npos);
}

TEST(UrdfDocument, ALinkWithoutInertialGainsOneAsItsFirstChild) {
  UrdfDocument urdf{kModel};
  urdf.SetInertial("arm", Body(), "");

  const std::string text = urdf.Text();

  EXPECT_NE(text.find("    <link name=\"arm\">\n      <inertial>\n        <origin"), std::string::npos) << text;
  EXPECT_NE(text.find("      </inertial>\n      <visual>\n        <geometry><mesh filename=\"arm.dae\""),
            std::string::npos)
      << text;
}

TEST(UrdfDocument, ASelfClosedLinkIsOpened) {
  UrdfDocument urdf{kModel};
  urdf.SetInertial("tip", Body(), "");
  EXPECT_NE(urdf.Text().find("    <link name=\"tip\">\n      <inertial>"), std::string::npos);
  EXPECT_NE(urdf.Text().find("      </inertial>\n    </link>\n\n    <joint"), std::string::npos) << urdf.Text();
}

TEST(UrdfDocument, WhatCannotBeWrittenIsRefused) {
  UrdfDocument urdf{kModel};
  EXPECT_THROW(urdf.SetInertial("absent", Body(), ""), std::runtime_error);
  EXPECT_THROW(urdf.SetInertial("base", Body(), "a -- b"), std::invalid_argument);

  MassProperties impossible = Body();
  impossible.inertia(2, 2) = 1.0;
  EXPECT_THROW(urdf.SetInertial("base", impossible, ""), std::runtime_error);
  EXPECT_EQ(urdf.Text(), kModel);
}

TEST(UrdfDocument, WhatIsNotAUrdfIsRefused) {
  EXPECT_THROW(UrdfDocument{"<robot><link name='a'></robot>"}, std::runtime_error);
  EXPECT_THROW(UrdfDocument{"<sdf/>"}, std::runtime_error);
  EXPECT_THROW(UrdfDocument{"<robot><link/></robot>"}, std::runtime_error);
  EXPECT_THROW(UrdfDocument{"<robot><link name='a'><inertial><mass value='x'/>"
                            "<inertia ixx='1' ixy='0' ixz='0' iyy='1' iyz='0' izz='1'/>"
                            "</inertial></link></robot>"},
               std::runtime_error);
  EXPECT_THROW(UrdfDocument{"<robot><link name='a'><visual><origin xyz='0 0'/><geometry>"
                            "<mesh filename='a.dae'/></geometry></visual></link></robot>"},
               std::runtime_error);
}

}  // namespace

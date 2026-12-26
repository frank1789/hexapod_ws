/**
 * @file test_mass_model.cpp
 * @brief Where the mass of each link comes from, and what the rules may say.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>

#include "hexapod_convert/mass_model.h"
#include "shapes.h"

namespace {

using hexapod::convert::DeriveMasses;
using hexapod::convert::MassReport;
using hexapod::convert::MassRules;
using hexapod::convert::MeshVisual;
using hexapod::convert::ParseMassRules;
using hexapod::convert::TriangleMesh;
using hexapod::convert::UrdfDocument;
using hexapod::convert::testing::Box;

constexpr double kTight{1e-9};
constexpr double kEdge{0.1};
constexpr double kHalfEdge{0.05};

const std::string kModel = R"(<robot name="Two">
  <link name="root"><inertial><mass value="0.5"/>
    <inertia ixx="1" ixy="0" ixz="0" iyy="1" iyz="0" izz="1"/></inertial></link>
  <link name="body">
    <visual><origin xyz="1 0 0"/><geometry><mesh filename="cube.dae"/></geometry></visual>
  </link>
  <link name="leg">
    <visual><geometry><mesh filename="cube.dae"/></geometry></visual>
    <visual><origin xyz="0 0 -2"/><geometry><mesh filename="cube.dae"/></geometry></visual>
  </link>
  <joint name="fixed" type="fixed"><parent link="root"/><child link="body"/></joint>
  <joint name="hip" type="revolute"><parent link="body"/><child link="leg"/></joint>
</robot>)";

/** @brief Every mesh is a cube of 0.1 m centred on the origin: a litre. */
TriangleMesh Litre(const MeshVisual& /*t_visual*/) {
  return Box({kEdge, kEdge, kEdge}, {-kHalfEdge, -kHalfEdge, -kHalfEdge});
}

std::string Rules(const std::string& t_total) {
  return R"({"structure": {"material": "water", "density_kg_m3": 1000},
             "actuators": {"model": "servo", "mass_kg": 0.5, "size_m": [0.1, 0.1, 0.1],
                           "joint_types": ["revolute"]})" +
         t_total + "}";
}

TEST(MassModel, EachMeshIsASolidWhereItsVisualPutsIt) {
  const MassReport report = DeriveMasses(UrdfDocument{kModel}, ParseMassRules(Rules("")), Litre);

  ASSERT_EQ(report.links.size(), 2U);
  const auto& body = report.links[0];
  EXPECT_EQ(body.link, "body");
  EXPECT_NEAR(body.structure, 1.0, kTight);
  EXPECT_DOUBLE_EQ(body.actuators, 0.0);
  EXPECT_TRUE(body.body.centre.isApprox(Eigen::Vector3d{1.0, 0.0, 0.0}, kTight));
  EXPECT_NEAR(body.body.inertia(0, 0), 1.0 * 0.01 / 6.0, kTight);
}

TEST(MassModel, AMovingJointPutsItsMotorOnTheChildAtTheJoint) {
  const MassReport report = DeriveMasses(UrdfDocument{kModel}, ParseMassRules(Rules("")), Litre);

  const auto& leg = report.links[1];
  EXPECT_EQ(leg.link, "leg");
  EXPECT_NEAR(leg.structure, 2.0, kTight);
  EXPECT_NEAR(leg.actuators, 0.5, kTight);
  EXPECT_NEAR(leg.body.mass, 2.5, kTight);
  // 1 kg at 0, 1 kg at -2 m, and the motor at the joint, which is the origin.
  EXPECT_NEAR(leg.body.centre.z(), -2.0 / 2.5, kTight);
  // The fixed joint carries no motor, and the link without a mesh keeps what it had.
  EXPECT_DOUBLE_EQ(report.links[0].actuators, 0.0);
  EXPECT_DOUBLE_EQ(report.kept, 0.5);
  EXPECT_NEAR(report.total, 4.0, kTight);
  EXPECT_TRUE(report.warnings.empty());
}

TEST(MassModel, WhatTheScalesFindOverGoesOnTheRemainderLink) {
  const MassReport report =
      DeriveMasses(UrdfDocument{kModel}, ParseMassRules(Rules(R"(, "total": {"mass_kg": 6.0, "measured": true,
                                          "remainder_link": "body"})")),
                   Litre);

  const auto& body = report.links[0];
  EXPECT_NEAR(body.remainder, 2.0, kTight);
  EXPECT_NEAR(body.body.mass, 3.0, kTight);
  // Spread like the structure: the centre stays, the inertia grows with the mass.
  EXPECT_TRUE(body.body.centre.isApprox(Eigen::Vector3d{1.0, 0.0, 0.0}, kTight));
  EXPECT_NEAR(body.body.inertia(0, 0), 3.0 * 0.01 / 6.0, kTight);
  EXPECT_NEAR(report.total, 6.0, kTight);
  EXPECT_TRUE(report.warnings.empty());
}

TEST(MassModel, ATotalBelowWhatIsAlreadyThereIsReportedNotHidden) {
  const MassReport report =
      DeriveMasses(UrdfDocument{kModel}, ParseMassRules(Rules(R"(, "total": {"mass_kg": 3.0, "measured": false,
                                          "remainder_link": "body"})")),
                   Litre);

  EXPECT_DOUBLE_EQ(report.links[0].remainder, 0.0);
  EXPECT_NEAR(report.total, 4.0, kTight);
  // One warning for the contradiction, one because the total was never measured.
  ASSERT_EQ(report.warnings.size(), 2U);
  EXPECT_NE(report.warnings[0].find("more than the estimated total"), std::string::npos);
  EXPECT_NE(report.warnings[1].find("estimate"), std::string::npos);
}

TEST(MassModel, AnOpenMeshNamesItsLink) {
  const auto open = [](const MeshVisual& t_visual) {
    TriangleMesh mesh = Litre(t_visual);
    mesh.triangles.pop_back();
    return mesh;
  };
  try {
    std::ignore = DeriveMasses(UrdfDocument{kModel}, ParseMassRules(Rules("")), open);
    FAIL() << "an open mesh was given a mass";
  } catch (const std::runtime_error& error) {
    EXPECT_NE(std::string{error.what()}.find("link 'body', mesh 'cube.dae'"), std::string::npos) << error.what();
  }
}

TEST(MassModel, AHoleIsPutUpWithOnlyWhenTheRulesSaySoAndIsReported) {
  const auto open = [](const MeshVisual& t_visual) {
    TriangleMesh mesh = Litre(t_visual);
    mesh.triangles.pop_back();
    return mesh;
  };
  const std::string rules = R"({"structure": {"material": "water", "density_kg_m3": 1000,
                                              "open_edges_allowed": 3}})";

  const MassReport report = DeriveMasses(UrdfDocument{kModel}, ParseMassRules(rules), open);

  ASSERT_EQ(report.warnings.size(), 1U);
  EXPECT_NE(report.warnings[0].find("'cube.dae' is not closed, 3 edges"), std::string::npos);
  EXPECT_THROW(std::ignore = ParseMassRules(
                   R"({"structure": {"material": "x", "density_kg_m3": 1,
                                     "open_edges_allowed": -1}})"),
               std::runtime_error);
}

TEST(MassModel, TheRemainderNeedsALinkWithAMesh) {
  EXPECT_THROW(std::ignore = DeriveMasses(UrdfDocument{kModel},
                                          ParseMassRules(Rules(R"(, "total": {"mass_kg": 6.0, "measured": true,
                                              "remainder_link": "root"})")),
                                          Litre),
               std::runtime_error);
}

TEST(MassModel, RulesAreReadWhole) {
  const MassRules rules =
      ParseMassRules(Rules(R"(, "total": {"mass_kg": 1.9, "measured": false, "remainder_link": "body"})"));
  EXPECT_EQ(rules.structure.material, "water");
  EXPECT_DOUBLE_EQ(rules.structure.density, 1000.0);
  ASSERT_TRUE(rules.actuators.has_value());
  EXPECT_EQ(rules.actuators->joint_types.size(), 1U);
  ASSERT_TRUE(rules.total.has_value());
  EXPECT_FALSE(rules.total->measured);
  // Structure alone is a complete set of rules.
  EXPECT_FALSE(ParseMassRules(R"({"structure": {"material": "x", "density_kg_m3": 1}})").actuators.has_value());
}

TEST(MassModel, RulesThatDoNotAddUpAreRefused) {
  for (const char* broken : {
           "not json",
           "{}",
           R"({"structure": {"material": "x"}})",
           R"({"structure": {"material": "x", "density_kg_m3": 0}})",
           R"({"structure": {"material": "x", "density_kg_m3": "heavy"}})",
           R"({"structure": {"material": "", "density_kg_m3": 1}})",
           R"({"structure": {"material": "x", "density_kg_m3": 1},
               "actuators": {"model": "s", "mass_kg": 1, "size_m": [1, 1], "joint_types": ["a"]}})",
           R"({"structure": {"material": "x", "density_kg_m3": 1},
               "actuators": {"model": "s", "mass_kg": 1, "size_m": [1, 1, 1], "joint_types": []}})",
           R"({"structure": {"material": "x", "density_kg_m3": 1},
               "total": {"mass_kg": 1, "measured": "yes", "remainder_link": "b"}})",
       }) {
    EXPECT_THROW(std::ignore = ParseMassRules(broken), std::runtime_error) << broken;
  }
}

}  // namespace

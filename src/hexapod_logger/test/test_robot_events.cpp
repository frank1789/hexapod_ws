#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <vector>

#include "hexapod_logger/robot_events.h"
#include "moment.h"

namespace hexapod::logger {
namespace {

using namespace std::chrono_literals;
using test::After;
using Part = RobotEvents::Part;

std::vector<std::string> Names(const std::vector<Event>& t_events) {
  std::vector<std::string> names;
  std::ranges::transform(t_events, std::back_inserter(names), &Event::what);
  return names;
}

using List = std::vector<std::string>;

WalkReading Standing() {
  return {.gait = "tripod",
          .selected = "tripod",
          .speed = 1.0,
          .step_length = 0.06,
          .step_height = 0.03,
          .body_at_rest = true,
          .frozen_by = ""};
}

Buttons Held(const std::string_view t_name) {
  Buttons buttons{};
  buttons.at(static_cast<std::size_t>(std::ranges::find(kButtons, t_name) - kButtons.begin())) = true;
  return buttons;
}

TEST(RobotEvents, ARepeatedStateIsNoEvent) {
  RobotEvents robot;
  EXPECT_EQ(Names(robot.OnMotion(false, After(0ms))), List{"first_heard_stopped"});
  EXPECT_TRUE(robot.OnMotion(false, After(100ms)).empty());
  EXPECT_EQ(Names(robot.OnMotion(true, After(200ms))), List{"armed"});
  EXPECT_TRUE(robot.OnMotion(true, After(300ms)).empty());
}

// The bridge repeats motion_enabled first and writes its reason after it.
TEST(RobotEvents, AStopCarriesTheReasonOfTheBridge) {
  RobotEvents robot;
  static_cast<void>(robot.OnMotion(true, After(0ms)));
  EXPECT_TRUE(robot.OnMotion(false, After(1s)).empty()) << "it waits for the reason";
  const auto stop = robot.OnBridgeSaid("stopped: STOP (playstation) was pressed. Arm again to move", After(1020ms));
  ASSERT_EQ(Names(stop), List{"stopped"});
  EXPECT_EQ(stop[0].data["why"], "STOP (playstation) was pressed");
  EXPECT_EQ(stop[0].at, After(1s).wall) << "when it stopped, not when it was explained";
  EXPECT_TRUE(robot.Tick(After(5s)).empty()) << "told once";
}

TEST(RobotEvents, TheReasonMayComeFirst) {
  RobotEvents robot;
  static_cast<void>(robot.OnMotion(true, After(0ms)));
  EXPECT_TRUE(robot.OnBridgeSaid("stopped on request, arm again to move", After(990ms)).empty());
  const auto stop = robot.OnMotion(false, After(1s));
  ASSERT_EQ(Names(stop), List{"stopped"});
  EXPECT_NE(stop[0].data["why"].get<std::string>().find("on request"), std::string::npos);
}

TEST(RobotEvents, AnOldReasonIsNotTakenForANewStop) {
  RobotEvents robot;
  static_cast<void>(robot.OnMotion(true, After(0ms)));
  static_cast<void>(robot.OnBridgeSaid("stopped on request, arm again to move", After(1s)));
  EXPECT_TRUE(robot.OnMotion(false, After(3s)).empty());
  EXPECT_TRUE(robot.Tick(After(3900ms)).empty());
  const auto stop = robot.Tick(After(4s));
  ASSERT_EQ(Names(stop), List{"stopped"});
  EXPECT_EQ(stop[0].data["why"], "the bridge gave no reason");
  EXPECT_EQ(stop[0].at, After(3s).wall);
}

TEST(RobotEvents, AStopIsNotLostToAQuickArm) {
  RobotEvents robot;
  static_cast<void>(robot.OnMotion(true, After(0ms)));
  static_cast<void>(robot.OnMotion(false, After(1s)));
  EXPECT_EQ(Names(robot.OnMotion(true, After(1200ms))), (List{"stopped", "armed"}));
}

TEST(RobotEvents, ARefusedArmSaysWhy) {
  RobotEvents robot;
  const auto refused = robot.OnBridgeSaid("not armed: no valid pose is arriving", After(0ms));
  ASSERT_EQ(Names(refused), List{"arm_refused"});
  EXPECT_EQ(refused[0].data["why"], "no valid pose is arriving");
  EXPECT_TRUE(robot.OnBridgeSaid("listening on tcp://0.0.0.0:5556", After(0ms)).empty());
}

// The reasons are read out of what the bridge writes for people. Another wording there has to fail
// here, not make every stop one without a reason.
TEST(RobotEvents, TheBridgeStillSaysItInTheseWords) {
  std::ifstream file(BRIDGE_SOURCES "/bridge_node.cc");
  std::ostringstream text;
  text << file.rdbuf();
  ASSERT_FALSE(text.str().empty());
  for (const char* words : {R"("stopped: %s. Arm again to move")", R"("stopped on request, arm again to move")",
                            R"("not armed: %s")", R"(Node("hexapod_bridge"))"}) {
    EXPECT_NE(text.str().find(words), std::string::npos) << words;
  }
}

TEST(RobotEvents, AStopThatStillWaitsForItsReasonIsToldWhenTheLogEnds) {
  RobotEvents robot;
  static_cast<void>(robot.OnMotion(true, After(0ms)));
  EXPECT_TRUE(robot.OnMotion(false, After(10ms)).empty());
  const auto end = robot.End();
  ASSERT_EQ(Names(end), List{"stopped"});
  EXPECT_EQ(end[0].at, After(10ms).wall);
  EXPECT_TRUE(robot.End().empty());
}

TEST(RobotEvents, AChangeOfSourceIsAWarningOnlyWhileArmed) {
  RobotEvents robot;
  EXPECT_EQ(robot.OnPoseSource("walk")[0].level, Level::kInfo);
  EXPECT_TRUE(robot.OnPoseSource("walk").empty());
  static_cast<void>(robot.OnMotion(true, After(0ms)));
  const auto change = robot.OnPoseSource("maya");
  ASSERT_EQ(Names(change), List{"pose_source"});
  EXPECT_EQ(change[0].level, Level::kWarn);
  EXPECT_EQ(change[0].data["before"], "walk");
}

TEST(RobotEvents, AWalkBeginsAndEndsWithItsWay) {
  RobotEvents robot;
  WalkReading walk = Standing();
  EXPECT_TRUE(robot.OnWalk(walk, After(0ms)).empty());
  walk.walking = true;
  EXPECT_EQ(Names(robot.OnWalk(walk, After(1s))), List{"walking_started"});
  for (int i = 1; i <= 10; ++i) {
    walk.base_x = 0.01 * i;
    EXPECT_TRUE(robot.OnWalk(walk, After(1s + (i * 200ms))).empty());
  }
  walk.base_x = 5.0;  // the walk was started again, no way of 4.9 m
  EXPECT_TRUE(robot.OnWalk(walk, After(3s)).empty());
  walk.walking = false;
  const auto rest = robot.OnWalk(walk, After(3500ms));
  ASSERT_EQ(Names(rest), List{"came_to_rest"});
  EXPECT_EQ(rest[0].data["seconds"], 2.5);
  EXPECT_EQ(rest[0].data["counted_m"], 0.1);
}

TEST(RobotEvents, AFrozenWalkNamesItsLeg) {
  RobotEvents robot;
  WalkReading walk = Standing();
  static_cast<void>(robot.OnWalk(walk, After(0ms)));
  walk.frozen_by = "R_front";
  const auto frozen = robot.OnWalk(walk, After(1s));
  ASSERT_EQ(Names(frozen), List{"walk_frozen"});
  EXPECT_EQ(frozen[0].data["leg"], "R_front");
  EXPECT_EQ(frozen[0].level, Level::kWarn);
  EXPECT_TRUE(robot.OnWalk(walk, After(2s)).empty());
  walk.frozen_by = "L_mid";
  EXPECT_EQ(Names(robot.OnWalk(walk, After(3s))), List{"walk_frozen"}) << "another leg";
  walk.frozen_by = "";
  const auto on = robot.OnWalk(walk, After(4s));
  ASSERT_EQ(Names(on), List{"walk_goes_on"});
  EXPECT_EQ(on[0].data["leg"], "L_mid");
  EXPECT_EQ(on[0].data["seconds"], 3.0) << "since the first leg";
}

TEST(RobotEvents, ARecentredBodyNamesTheButton) {
  RobotEvents robot;
  WalkReading walk = Standing();
  walk.body_at_rest = false;
  static_cast<void>(robot.OnWalk(walk, After(0ms)));
  static_cast<void>(robot.OnButtons(Held("triangle"), After(900ms)));
  static_cast<void>(robot.OnButtons({}, After(950ms)));
  walk.body_at_rest = true;
  const auto centred = robot.OnWalk(walk, After(1s));
  ASSERT_EQ(Names(centred), List{"body_recentred"});
  EXPECT_EQ(centred[0].data["held"], Json::array({"triangle"}));
  EXPECT_TRUE(robot.OnWalk(walk, After(1100ms)).empty());

  walk.body_at_rest = false;
  static_cast<void>(robot.OnWalk(walk, After(5s)));
  walk.body_at_rest = true;
  EXPECT_EQ(robot.OnWalk(walk, After(6s))[0].data["held"], Json::array()) << "nobody pressed anything";
}

TEST(RobotEvents, TheTiltOfTheJoypadGoesOnAndOff) {
  RobotEvents robot;
  WalkReading walk = Standing();
  EXPECT_TRUE(robot.OnWalk(walk, After(0ms)).empty());
  EXPECT_EQ(robot.State()["walk"]["tilt_from_joypad"], false);
  walk.tilt_from_joypad = true;
  EXPECT_EQ(Names(robot.OnWalk(walk, After(1s))), List{"tilt_on"});
  EXPECT_EQ(robot.State()["walk"]["tilt_from_joypad"], true);
  EXPECT_TRUE(robot.OnWalk(walk, After(2s)).empty());
  walk.tilt_from_joypad = false;
  EXPECT_EQ(Names(robot.OnWalk(walk, After(3s))), List{"tilt_off"});

  RobotEvents late;
  walk.tilt_from_joypad = true;
  EXPECT_EQ(Names(late.OnWalk(walk, After(0ms))), List{"tilt_on"}) << "it was on before anybody listened";
}

TEST(RobotEvents, AChangeOfGaitIsAskedForAndThenWalked) {
  RobotEvents robot;
  WalkReading walk = Standing();
  static_cast<void>(robot.OnWalk(walk, After(0ms)));
  walk.selected = "wave";
  EXPECT_EQ(Names(robot.OnWalk(walk, After(1s))), List{"gait_selected"});
  walk.gait = "wave";
  EXPECT_EQ(Names(robot.OnWalk(walk, After(2s))), List{"gait_changed"});
}

// A slider sends a dozen values a second.
TEST(RobotEvents, TheSettingsAreToldOnceTheyStandStill) {
  RobotEvents robot;
  WalkReading walk = Standing();
  static_cast<void>(robot.OnWalk(walk, After(0ms)));
  for (int i = 1; i <= 10; ++i) {
    walk.speed = 1.0 + (0.05 * i);
    EXPECT_TRUE(robot.OnWalk(walk, After(i * 100ms)).empty());
    EXPECT_TRUE(robot.Tick(After(i * 100ms)).empty());
  }
  static_cast<void>(robot.OnWalk(walk, After(1400ms)));
  EXPECT_TRUE(robot.Tick(After(1499ms)).empty());
  const auto told = robot.Tick(After(1500ms));
  ASSERT_EQ(Names(told), List{"walk_settings"});
  EXPECT_DOUBLE_EQ(told[0].data["speed"].get<double>(), 1.5);
  EXPECT_NE(told[0].text.find("before 1.00"), std::string::npos) << told[0].text;
  EXPECT_EQ(told[0].at, After(1s).wall);
  EXPECT_TRUE(robot.Tick(After(5s)).empty());
}

TEST(RobotEvents, EveryButtonHasTwoEdges) {
  for (const std::string_view button : kButtons) {
    RobotEvents robot;
    EXPECT_TRUE(robot.OnButtons({}, After(0ms)).empty());
    const auto pressed = robot.OnButtons(Held(button), After(1s));
    ASSERT_EQ(Names(pressed), List{"button"}) << button;
    EXPECT_EQ(pressed[0].data["button"], button);
    EXPECT_EQ(pressed[0].data["down"], true);
    EXPECT_TRUE(robot.OnButtons(Held(button), After(2s)).empty());
    EXPECT_EQ(robot.OnButtons({}, After(3s))[0].data["down"], false);
  }
}

TEST(RobotEvents, TheServoNode) {
  RobotEvents robot;
  EXPECT_EQ(Names(robot.SeeServoNode(false)), List{"servo_node_absent"});
  EXPECT_TRUE(robot.SeeServoNode(false).empty());
  EXPECT_EQ(Names(robot.SeeServoNode(true)), List{"servo_node_seen"});
  EXPECT_EQ(Names(robot.OnServoReady(true)), List{"servos_ready"});
  EXPECT_TRUE(robot.OnServoReady(true).empty());
  const auto not_ready = robot.OnServoReady(false);
  ASSERT_EQ(Names(not_ready), List{"servos_not_ready"});
  EXPECT_EQ(not_ready[0].level, Level::kWarn);
}

TEST(RobotEvents, AnotherPublisherIsACameraThatWasStartedAgain) {
  RobotEvents robot;
  EXPECT_TRUE(robot.OnCameraPublisher("a").empty());
  EXPECT_TRUE(robot.OnCameraPublisher("a").empty());
  EXPECT_EQ(Names(robot.OnCameraPublisher("b")), List{"camera_restarted"});
  EXPECT_TRUE(robot.OnCameraPublisher("b").empty());
}

TEST(RobotEvents, NodesThatComeAndGo) {
  RobotEvents robot;
  EXPECT_EQ(Names(robot.SeeNodes({"/a", "/b"})), List{"nodes_appeared"});
  EXPECT_TRUE(robot.SeeNodes({"/a", "/b"}).empty());
  const auto change = robot.SeeNodes({"/b", "/c"});
  ASSERT_EQ(Names(change), (List{"nodes_appeared", "nodes_gone"}));
  EXPECT_EQ(change[0].data["nodes"], Json::array({"/c"}));
  EXPECT_EQ(change[1].data["nodes"], Json::array({"/a"}));
}

// The last word of a topic that fell silent is not how the robot is.
TEST(RobotEvents, WhatIsNotHeardIsNotKnown) {
  RobotEvents robot;
  for (const char* unknown : {"armed", "pose_source", "servo_node", "servo_ready", "walk"}) {
    EXPECT_TRUE(robot.State().at(unknown).is_null()) << unknown;
  }
  static_cast<void>(robot.OnMotion(true, After(0ms)));
  static_cast<void>(robot.OnPoseSource("walk"));
  static_cast<void>(robot.OnServoReady(false));
  static_cast<void>(robot.OnWalk(Standing(), After(0ms)));
  static_cast<void>(robot.OnButtons(Held("start"), After(0ms)));
  EXPECT_EQ(robot.State()["armed"], true);
  EXPECT_EQ(robot.State()["pose_source"], "walk");
  EXPECT_EQ(robot.State()["servo_ready"], false);
  EXPECT_EQ(robot.State()["walk"]["gait"], "tripod");

  for (const Part part : {Part::kMotion, Part::kPoseSource, Part::kServoReady, Part::kWalk, Part::kJoypad}) {
    robot.Forget(part);
  }
  for (const char* unknown : {"armed", "pose_source", "servo_ready", "walk"}) {
    EXPECT_TRUE(robot.State().at(unknown).is_null()) << unknown;
  }
  EXPECT_TRUE(robot.OnButtons({}, After(9s)).empty()) << "nobody saw the button released";
  EXPECT_EQ(robot.OnMotion(true, After(9s))[0].data["first_heard"], true);
}

}  // namespace
}  // namespace hexapod::logger

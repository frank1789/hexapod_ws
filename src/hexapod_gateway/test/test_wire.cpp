#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <nlohmann/json.hpp>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "fixture.h"
#include "hexapod_gateway/command.h"
#include "hexapod_gateway/message_json.h"
#include "hexapod_gateway/wire.h"

namespace hexapod::gateway {
namespace {

// The recorded frames of src/hexapod_gateway/test/fixtures, which the viewer decodes in
// its own tests. A frame that changes here changes the protocol: see its document.
constexpr std::int64_t kStamp = 1'798'406'513'123'456'789;

using test::Fixture;

TEST(Wire, HelloIsTheRecordedOne) {
  const auto text = [](const std::string& t_name, const std::string& t_source) {
    return Feed{.name = t_name, .source = t_source, .channel = std::nullopt};
  };
  const std::array feeds{Feed{.name = "colour", .source = "/dashboard/color/compressed", .channel = 1},
                         text("hud", "/dashboard/hud"),
                         text("status", "/dashboard/status"),
                         text("motion", "/motion_enabled"),
                         text("joints", "/dashboard/joint_degrees"),
                         text("gait", "/gait/state"),
                         text("track", "/dashboard/track"),
                         text("obstacles", "/dashboard/obstacles"),
                         text("gyro", "/d455/gyro/sample"),
                         text("accel", "/d455/accel/sample"),
                         text("arm_ticket", "/hexapod_bridge/arm_ticket"),
                         text("joypad", "/joypad/state"),
                         text("pose_source", "/pose_source"),
                         text("gait_defaults", "/gait/defaults"),
                         text("log", "/dashboard/log"),
                         Feed{.name = "depth",
                              .source = "/dashboard/depth/compressed",
                              .channel = 2,
                              .optional = true,
                              .range = DepthRange{.near_m = 0.3, .far_m = 4.0},
                              .aligned_to = "colour"},
                         Feed{.name = "infrared",
                              .source = "/dashboard/infrared/compressed",
                              .channel = 3,
                              .optional = true,
                              .aligned_to = "colour"}};
  EXPECT_EQ(EncodeHello(feeds, CommandsOffered()), Fixture("hello.json"));
  EXPECT_EQ(EncodeHello(feeds, CommandsRefused(Refusal::kCommandsOff)), Fixture("hello_commands_off.json"));
  EXPECT_EQ(EncodeHello(feeds, CommandsRefused(Refusal::kAddressNotAllowed)), Fixture("hello_to_strangers.json"));
}

TEST(Wire, HudIsTheRecordedOne) {
  std_msgs::msg::String message;
  message.data = "ARMED\nSERVOS READY\n640x480 \u00b7 30 Hz\nTRIPOD";
  EXPECT_EQ(EncodeMessage("hud", kStamp, ToJson(message)), Fixture("hud.json"));
}

TEST(Wire, StatusIsTheRecordedOne) {
  hexapod_msgs::msg::DashboardStatus message;
  message.joint_command_age_s = 0.1F;
  message.motion_enabled_age_s = -1.0F;
  message.servo_ready_age_s = 0.25F;
  message.gait_state_age_s = 0.02F;
  message.joypad_state_age_s = 0.05F;
  message.camera_age_s = 0.033F;
  message.joint_command_rate_hz = 20.0F;
  message.camera_rate_hz = 30.0F;
  message.camera_width = 640;
  message.camera_height = 480;
  EXPECT_EQ(EncodeMessage("status", kStamp, ToJson(message)), Fixture("status.json"));
}

TEST(Wire, AliveIsTheRecordedOne) { EXPECT_EQ(EncodeAlive(kStamp), Fixture("alive.json")); }

TEST(Wire, MotionIsTheRecordedOne) {
  std_msgs::msg::Bool message;
  message.data = true;
  EXPECT_EQ(EncodeMessage("motion", kStamp, ToJson(message)), Fixture("motion.json"));
}

// More than a double holds, and than a signed number: it has to arrive digit by digit.
TEST(Wire, ArmTicketIsTheRecordedOne) {
  hexapod_msgs::msg::ArmTicket message;
  message.ticket = 13'835'058'055'282'163'713U;
  message.valid_ms = 1000;
  EXPECT_EQ(EncodeMessage("arm_ticket", kStamp, ToJson(message)), Fixture("arm_ticket.json"));
}

TEST(Wire, JointsAreTheRecordedOnes) {
  sensor_msgs::msg::JointState message;
  for (const std::string side : {"L", "R"}) {
    for (const std::string leg : {"front", "mid", "back"}) {
      for (const std::string joint : {"coxa", "femur", "tibia"}) {
        message.name.push_back(side + "_" + leg + "_" + joint + "_jnt");
        message.position.push_back(90.0);
      }
    }
  }
  message.position[0] = 99.0;
  message.position[1] = 171.0;
  message.position[2] = 45.0;
  message.position.back() = 0.0;
  EXPECT_EQ(EncodeMessage("joints", kStamp, ToJson(message)), Fixture("joints.json"));
}

TEST(Wire, GaitIsTheRecordedOne) {
  hexapod_msgs::msg::GaitState message;
  message.gait = "ripple";
  message.selected = "wave";
  message.speed = 0.5;
  message.step_length = 0.06;
  message.step_height = 0.03;
  message.step_length_min = 0.02;
  message.step_length_max = 0.1;
  message.step_height_min = 0.02;
  message.step_height_max = 0.05;
  message.walking = true;
  message.base_x = 0.25;
  message.base_y = -0.1;
  message.base_yaw = 0.1;
  // A tenth of a millimetre is less than anything shows.
  message.foot_x = {0.1386, 0.0, -0.1386, 0.1386, 0.0, -0.1386};
  message.foot_y = {0.1389, 0.1718, 0.1389, -0.1389, -0.1718, -0.1389};
  message.foot_z = {0.03, 0.0, 0.0, 0.0, 0.0, 0.0};
  message.body_x = 0.0123;
  message.body_y = -0.03;
  message.body_z = -0.0204;
  message.body_roll = 0.05;
  message.body_pitch = -0.1;
  message.body_yaw = 0.2;
  message.tilt_from_joypad = true;
  message.frozen_by = "L_front";
  EXPECT_EQ(EncodeMessage("gait", kStamp, ToJson(message)), Fixture("gait.json"));
}

// Neighbours differ wherever they can, so that two fields that were mixed up show.
TEST(Wire, JoypadIsTheRecordedOne) {
  hexapod_msgs::msg::JoypadState message;
  message.left_x = -0.25;
  message.left_y = 1.0;
  message.right_x = 0.5;
  message.right_y = -0.1251;
  message.r2 = 0.75;
  message.triangle = true;
  message.l1 = true;
  message.start = true;
  message.r3 = true;
  message.tilt_known = true;
  message.tilt_roll = 0.15;
  message.tilt_pitch = -0.1001;
  EXPECT_EQ(EncodeMessage("joypad", kStamp, ToJson(message)), Fixture("joypad.json"));
}

// Each button by itself comes out under its own name, and alone.
TEST(Wire, EachButtonOfTheJoypadHasItsOwnName) {
  using hexapod_msgs::msg::JoypadState;
  const std::vector<std::pair<std::string, bool JoypadState::*>> buttons{
      {"cross", &JoypadState::cross},   {"circle", &JoypadState::circle}, {"triangle", &JoypadState::triangle},
      {"square", &JoypadState::square}, {"l1", &JoypadState::l1},         {"r1", &JoypadState::r1},
      {"select", &JoypadState::select}, {"start", &JoypadState::start},   {"playstation", &JoypadState::playstation},
      {"l3", &JoypadState::l3},         {"r3", &JoypadState::r3},         {"up", &JoypadState::up},
      {"down", &JoypadState::down},     {"left", &JoypadState::left},     {"right", &JoypadState::right}};
  for (const auto& [name, button] : buttons) {
    JoypadState message;
    message.*button = true;
    const nlohmann::ordered_json data = ToJson(message);
    EXPECT_EQ(data.at(name), true) << name;
    EXPECT_EQ(std::ranges::count(data, nlohmann::ordered_json(true)), 1) << name;
  }
}

// The guide of the viewer has a row for each field of the recorded frame, so that one that is added
// to the message has to come out here first.
TEST(Wire, NoFieldOfTheJoypadIsLeftOut) {
  const hexapod_msgs::msg::JoypadState message;
  std::ostringstream yaml;
  hexapod_msgs::msg::to_flow_style_yaml(message, yaml);
  const std::string text = yaml.str();
  EXPECT_EQ(ToJson(message).size(), static_cast<std::size_t>(std::ranges::count(text, ':'))) << text;
}

TEST(Wire, PoseSourceIsTheRecordedOne) {
  std_msgs::msg::String message;
  message.data = "walk";
  EXPECT_EQ(EncodeMessage("pose_source", kStamp, ToJson(message)), Fixture("pose_source.json"));
}

// To the last digit: a client sends them back, and the end of a range has to stay inside it.
TEST(Wire, GaitDefaultsAreTheRecordedOnes) {
  hexapod_msgs::msg::GaitSettings message;
  message.gait = "ripple";
  message.speed = 1.0;
  message.step_length = 0.0875;
  message.step_height = 0.0325;
  EXPECT_EQ(EncodeMessage("gait_defaults", kStamp, ToJson(message)), Fixture("gait_defaults.json"));
}

hexapod_msgs::msg::DashboardLog LogOfTwoLines() {
  hexapod_msgs::msg::DashboardLog message;
  message.run = "2026-12-27T21:20:00.000Z";
  message.file = "hexapod-20261227T212000000Z.jsonl";
  message.first = 41;
  message.stamp.resize(2);
  message.stamp[0].sec = 1798406512;
  message.stamp[0].nanosec = 900'999'999;
  message.stamp[1].sec = 1798406513;
  message.stamp[1].nanosec = 5'000'000;
  message.level = {20, 30};
  message.source = {"joypad", "motion"};
  message.text = {"playstation pressed", "the robot stopped: STOP (playstation) was pressed"};
  return message;
}

TEST(Wire, LogIsTheRecordedOne) {
  EXPECT_EQ(EncodeMessage("log", kStamp, ToJson(LogOfTwoLines())), Fixture("log.json"));
}

// The lists are parallel by agreement only.
TEST(Wire, ALogWithListsOfDifferentLengthsIsCarriedAsFarAsItGoes) {
  auto message = LogOfTwoLines();
  message.text.pop_back();
  message.level[0] = 200;
  const auto lines = ToJson(message).at("lines");
  ASSERT_EQ(lines.size(), 1U);
  EXPECT_EQ(lines[0]["level"], "fatal");
}

TEST(Wire, TrackIsTheRecordedOne) {
  nav_msgs::msg::Path message;
  for (const auto& [x, y] : {std::pair{0.0, 0.0}, std::pair{0.125, -0.025}, std::pair{0.25, -0.1}}) {
    message.poses.emplace_back();
    message.poses.back().pose.position.x = x;
    message.poses.back().pose.position.y = y;
  }
  EXPECT_EQ(EncodeMessage("track", kStamp, ToJson(message)), Fixture("track.json"));
}

TEST(Wire, ObstaclesAreTheRecordedOnes) {
  hexapod_msgs::msg::DashboardObstacles message;
  message.image_width = 320;
  message.image_height = 240;
  message.x = {240, 280};
  message.y = {120, 160};
  message.width = {40, 40};
  message.height = {40, 40};
  message.distance_m = {0.53F, 0.521F};
  EXPECT_EQ(EncodeMessage("obstacles", kStamp, ToJson(message)), Fixture("obstacles.json"));
}

TEST(Wire, NothingNearIsEmptyListsAndNotNothing) {
  const auto data = ToJson(hexapod_msgs::msg::DashboardObstacles{});
  EXPECT_EQ(data["x"].dump(), "[]");
  EXPECT_EQ(data["distance_m"].dump(), "[]");
}

TEST(Wire, GyroAndAccelAreTheRecordedOnes) {
  sensor_msgs::msg::Imu message;
  message.angular_velocity.x = 0.1;
  message.angular_velocity.y = -0.2;
  message.angular_velocity.z = 0.35;
  message.linear_acceleration.x = -1.697;
  message.linear_acceleration.y = -9.624;
  message.linear_acceleration.z = 0.855;
  EXPECT_EQ(EncodeMessage("gyro", kStamp, GyroToJson(message)), Fixture("gyro.json"));
  EXPECT_EQ(EncodeMessage("accel", kStamp, AccelToJson(message)), Fixture("accel.json"));
}

TEST(Wire, PicturesAreTheRecordedOnes) {
  const auto encode = [](const std::uint8_t t_channel, const std::string& t_jpeg) {
    const std::string jpeg = Fixture(t_jpeg);
    return EncodePicture(t_channel, kStamp, std::vector<std::uint8_t>(jpeg.begin(), jpeg.end()));
  };
  EXPECT_EQ(encode(1, "sample.jpg"), Fixture("colour.bin"));
  EXPECT_EQ(encode(2, "sample_depth.jpg"), Fixture("depth.bin"));
  EXPECT_EQ(encode(3, "sample_infrared.jpg"), Fixture("infrared.bin"));
}

TEST(Wire, PictureHeaderIsLittleEndianAndTheJpegUntouched) {
  const std::array<std::uint8_t, 3> jpeg{0xFF, 0x00, 0xD9};
  const std::string frame = EncodePicture(7, 0x0102030405060708, jpeg);
  EXPECT_EQ(frame, std::string("\x01\x07\x00\x00\x08\x07\x06\x05\x04\x03\x02\x01\xFF\x00\xD9", 15));
}

TEST(Wire, PictureStampMayBeNegative) { EXPECT_EQ(EncodePicture(1, -1, {}).substr(4), std::string(8, '\xFF')); }

TEST(Wire, TextThatIsNotUtf8StaysReadable) {
  std_msgs::msg::String message;
  message.data =
      "AR\xFF"
      "MED";
  const auto parsed = nlohmann::json::parse(EncodeMessage("hud", 0, ToJson(message)));
  EXPECT_EQ(parsed["data"]["text"],
            "AR\uFFFD"
            "MED");
}

TEST(Wire, ANumberThatIsNotFiniteIsNull) {
  hexapod_msgs::msg::DashboardStatus message;
  message.camera_rate_hz = std::numeric_limits<float>::quiet_NaN();
  message.camera_age_s = std::numeric_limits<float>::infinity();
  const auto parsed = nlohmann::json::parse(EncodeMessage("status", 0, ToJson(message)));
  EXPECT_TRUE(parsed["data"]["camera_rate_hz"].is_null());
  EXPECT_TRUE(parsed["data"]["camera_age_s"].is_null());
}

TEST(Wire, KnowsAJpegByItsBeginning) {
  EXPECT_TRUE(LooksLikeJpeg(std::array<std::uint8_t, 4>{0xFF, 0xD8, 0xFF, 0xE0}));
  EXPECT_FALSE(LooksLikeJpeg({}));
  EXPECT_FALSE(LooksLikeJpeg(std::array<std::uint8_t, 2>{0xFF, 0xD8}));
  EXPECT_FALSE(LooksLikeJpeg(std::array<std::uint8_t, 4>{0x89, 0x50, 0x4E, 0x47}));
}

}  // namespace
}  // namespace hexapod::gateway

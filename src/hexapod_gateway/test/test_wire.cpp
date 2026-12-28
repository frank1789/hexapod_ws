#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <limits>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "hexapod_gateway/message_json.h"
#include "hexapod_gateway/wire.h"

namespace hexapod::gateway {
namespace {

// The recorded frames of src/hexapod_gateway/test/fixtures, which the viewer decodes in
// its own tests. A frame that changes here changes the protocol: see its document.
constexpr std::int64_t kStamp = 1'798'406'513'123'456'789;

std::string Fixture(const std::string& t_name) {
  std::ifstream file(std::string(FIXTURES) + "/" + t_name, std::ios::binary);
  EXPECT_TRUE(file) << t_name;
  std::string bytes{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
  // The text ones end like every text file here; the frame does not.
  if (t_name.ends_with(".json")) {
    bytes.pop_back();
  }
  return bytes;
}

TEST(Wire, HelloIsTheRecordedOne) {
  const std::array feeds{Feed{.name = "colour", .source = "/dashboard/color/compressed", .channel = 1},
                         Feed{.name = "hud", .source = "/dashboard/hud", .channel = std::nullopt},
                         Feed{.name = "status", .source = "/dashboard/status", .channel = std::nullopt}};
  EXPECT_EQ(EncodeHello(feeds), Fixture("hello.json"));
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
  message.joypad_state_age_s = -1.0F;
  message.camera_age_s = 0.033F;
  message.joint_command_rate_hz = 20.0F;
  message.camera_rate_hz = 30.0F;
  message.camera_width = 640;
  message.camera_height = 480;
  EXPECT_EQ(EncodeMessage("status", kStamp, ToJson(message)), Fixture("status.json"));
}

TEST(Wire, AliveIsTheRecordedOne) { EXPECT_EQ(EncodeAlive(), Fixture("alive.json")); }

TEST(Wire, PictureIsTheRecordedOne) {
  const std::string jpeg = Fixture("sample.jpg");
  const std::vector<std::uint8_t> bytes(jpeg.begin(), jpeg.end());
  EXPECT_EQ(EncodePicture(1, kStamp, bytes), Fixture("colour.bin"));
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

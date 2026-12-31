/**
 * @file test_input_sensor.cpp
 * @brief The motion sensor is found by its name, and again after it was away. No device is opened.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>
#include <unistd.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "input_sensor.h"

namespace {

using namespace std::chrono_literals;
using hexapod::joypad::Acceleration;
using hexapod::joypad::InputSensor;
using hexapod::joypad::MotionSensor;
using hexapod::joypad::NamedSensor;

const std::string kName{"Sony PLAYSTATION(R)3 Controller Motion Sensors"};
const std::string kButtons{"Sony PLAYSTATION(R)3 Controller"};
const std::string kFirst{"0005:054C:0268.0001"};
const std::string kSecond{"0005:054C:0268.0002"};

/** @brief A sensor that is there until somebody says it is not. */
class MadeUp final : public MotionSensor {
 public:
  explicit MadeUp(const bool* t_is_there) : is_there_{t_is_there} {}
  std::optional<Acceleration> Read() override {
    return *is_there_ ? std::optional{Acceleration{.y = 1.0}} : std::nullopt;
  }

 private:
  const bool* is_there_;
};

class NamedSensorTest : public testing::Test {
 protected:
  void SetUp() override {
    std::string name = (std::filesystem::temp_directory_path() / "motion_sensor_XXXXXX").string();
    ASSERT_NE(mkdtemp(name.data()), nullptr);
    root_ = name;
    names_ = root_ / "class";
    std::filesystem::create_directory(names_);
  }
  void TearDown() override { std::filesystem::remove_all(root_); }

  /**
   * @brief An input device as sysfs has it: `<names>/event14/device` leads to `<controller>/input/input14`, with its
   * name.
   *
   * What the two halves of a joypad share is the controller.
   */
  void Plug(const std::string& t_number, const std::string& t_name, const std::string& t_controller = kFirst) const {
    const auto input = root_ / "devices" / t_controller / "input" / ("input_of_" + t_number);
    std::filesystem::create_directories(input);
    std::ofstream{input / "name"} << t_name << '\n';
    std::filesystem::create_directories(names_ / t_number);
    std::filesystem::create_directory_symlink(input, names_ / t_number / "device");
  }
  void Unplug(const std::string& t_number) const { std::filesystem::remove_all(names_ / t_number); }

  /** @brief The buttons and the sensor of a joypad. */
  void PlugJoypad(const std::string& t_js, const std::string& t_event, const std::string& t_controller = kFirst) const {
    Plug(t_js, kButtons, t_controller);
    Plug(t_event, kName, t_controller);
  }

  NamedSensor Sensor() {
    return NamedSensor{kName,
                       [this](const std::string& t_text, const bool t_is_problem) {
                         said_.push_back((t_is_problem ? "WARN " : "INFO ") + t_text);
                       },
                       {.names = names_, .devices = "/made/up"},
                       [this](const std::filesystem::path& t_device) -> std::unique_ptr<MotionSensor> {
                         opened_.push_back(t_device);
                         if (!refusal_.empty()) {
                           throw std::runtime_error(refusal_);
                         }
                         return std::make_unique<MadeUp>(&is_there_);
                       },
                       [this] { return now_; }};
  }

  std::filesystem::path root_;
  std::filesystem::path names_;
  std::vector<std::string> said_;
  std::vector<std::filesystem::path> opened_;
  std::string refusal_;
  bool is_there_{true};
  NamedSensor::Clock::time_point now_{NamedSensor::Clock::now()};
};

TEST_F(NamedSensorTest, IsFoundByItsNameAndNoOtherDeviceIsOpened) {
  Plug("event3", "A keyboard", "keyboard");
  Plug("event2", kButtons);
  Plug("js0", kButtons);
  Plug("mouse1", kName);
  std::filesystem::create_directories(names_ / "event5");
  auto sensor = Sensor();
  EXPECT_FALSE(sensor.Read());
  EXPECT_TRUE(opened_.empty()) << "none of these is it";
  Plug("event14", kName);
  now_ += 1s;
  const auto sample = sensor.Read();
  ASSERT_TRUE(sample);
  EXPECT_EQ(sample->y, 1.0);
  now_ += 1s;
  static_cast<void>(sensor.Read());
  EXPECT_EQ(opened_, std::vector<std::filesystem::path>{"/made/up/event14"}) << "and only once";
  ASSERT_EQ(said_.size(), 2U) << "that there was none, and that there is one";
  EXPECT_TRUE(said_[0].starts_with("WARN ")) << said_[0];
  EXPECT_NE(said_[0].find(kName), std::string::npos) << said_[0];
  EXPECT_TRUE(said_[1].starts_with("INFO ")) << said_[1];
}

TEST_F(NamedSensorTest, ComesBackUnderAnotherNumber) {
  PlugJoypad("js0", "event14");
  auto sensor = Sensor();
  ASSERT_TRUE(sensor.Read());
  now_ += 500ms;
  is_there_ = false;
  Unplug("event14");
  EXPECT_FALSE(sensor.Read());
  is_there_ = true;
  Plug("event7", kName);
  now_ += 999ms;
  EXPECT_FALSE(sensor.Read()) << "back at once, it would look as if it had never been away";
  now_ += 1ms;
  EXPECT_TRUE(sensor.Read());
  EXPECT_EQ(opened_.back(), "/made/up/event7");
  EXPECT_EQ(said_.size(), 3U) << "found, gone and found";
}

TEST_F(NamedSensorTest, IsLookedForOnceASecondAndItsAbsenceToldOnce) {
  auto sensor = Sensor();
  for (int time = 0; time < 5; ++time) {
    EXPECT_FALSE(sensor.Read());
    now_ += 1s;
  }
  EXPECT_FALSE(sensor.Read());
  EXPECT_EQ(said_.size(), 1U);
  PlugJoypad("js0", "event14");
  now_ += 999ms;
  EXPECT_FALSE(sensor.Read()) << "reading the folder a hundred times a second is work for nothing";
  now_ += 1ms;
  EXPECT_TRUE(sensor.Read());
}

TEST_F(NamedSensorTest, ADeviceThatMayNotBeOpenedIsToldOnceAndTriedAgain) {
  PlugJoypad("js0", "event14");
  refusal_ = "Permission denied";
  auto sensor = Sensor();
  for (int time = 0; time < 5; ++time) {
    EXPECT_FALSE(sensor.Read());
    now_ += 1s;
  }
  EXPECT_EQ(opened_.size(), 5U);
  ASSERT_EQ(said_.size(), 1U);
  EXPECT_TRUE(said_[0].starts_with("WARN ")) << said_[0];
  EXPECT_NE(said_[0].find(refusal_), std::string::npos) << said_[0];
  refusal_.clear();
  EXPECT_TRUE(sensor.Read());
}

TEST_F(NamedSensorTest, WithoutTheFolderThereIsNoSensorAndItSaysSo) {
  std::filesystem::remove_all(names_);
  auto sensor = Sensor();
  EXPECT_NO_THROW(EXPECT_FALSE(sensor.Read()));
  ASSERT_EQ(said_.size(), 1U);
  EXPECT_NE(said_[0].find("WARN " + names_.string()), std::string::npos) << said_[0];
}

// The robot obeys the buttons of one joypad, and must not follow another one that lies on a table.
TEST_F(NamedSensorTest, OfTwoJoypadsNoneIsTaken) {
  PlugJoypad("js0", "event14");
  PlugJoypad("js1", "event17", kSecond);
  auto sensor = Sensor();
  EXPECT_FALSE(sensor.Read());
  EXPECT_TRUE(opened_.empty());
  ASSERT_EQ(said_.size(), 1U);
  EXPECT_NE(said_[0].find("2 joypads"), std::string::npos) << said_[0];
  Unplug("js0");
  Unplug("event14");
  now_ += 1s;
  EXPECT_TRUE(sensor.Read()) << "one is left";
  EXPECT_EQ(opened_.back(), "/made/up/event17");
}

TEST_F(NamedSensorTest, ASecondJoypadThatJoinsEndsTheTilt) {
  PlugJoypad("js0", "event14");
  auto sensor = Sensor();
  ASSERT_TRUE(sensor.Read());
  PlugJoypad("js1", "event17", kSecond);
  now_ += 1s;
  EXPECT_FALSE(sensor.Read());
  EXPECT_TRUE(said_.back().starts_with("WARN ")) << said_.back();
}

TEST_F(NamedSensorTest, TheSensorOfAnotherControllerThanTheJoystickIsNotTaken) {
  Plug("js0", "Some other gamepad", kSecond);
  Plug("event14", kName);
  auto sensor = Sensor();
  EXPECT_FALSE(sensor.Read()) << "one joystick and one sensor, but not of one joypad";
  Plug("js1", kButtons);
  now_ += 1s;
  EXPECT_FALSE(sensor.Read()) << "nor when both joypads have buttons";
  EXPECT_TRUE(opened_.empty());
  Unplug("js0");
  now_ += 1s;
  EXPECT_TRUE(sensor.Read());
}

TEST_F(NamedSensorTest, AnotherOneInTheSameSecondIsSeenAsAGap) {
  PlugJoypad("js0", "event14");
  auto sensor = Sensor();
  ASSERT_TRUE(sensor.Read());
  Unplug("js0");
  Unplug("event14");
  PlugJoypad("js0", "event17", kSecond);
  now_ += 1s;
  EXPECT_FALSE(sensor.Read());
  now_ += 1s;
  EXPECT_TRUE(sensor.Read());
  EXPECT_EQ(opened_.back(), "/made/up/event17");
}

TEST(InputSensor, RefusesWhatIsNoAccelerometer) {
  EXPECT_THROW(InputSensor{"/none/such"}, std::runtime_error);
  EXPECT_THROW(InputSensor{"/dev/null"}, std::runtime_error);
}

}  // namespace

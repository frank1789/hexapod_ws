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
    names_ = name;
  }
  void TearDown() override { std::filesystem::remove_all(names_); }

  void Plug(const std::string& t_number, const std::string& t_name) const {
    std::filesystem::create_directories(names_ / t_number / "device");
    std::ofstream{names_ / t_number / "device" / "name"} << t_name << '\n';
  }
  void Unplug(const std::string& t_number) const { std::filesystem::remove_all(names_ / t_number); }

  NamedSensor Sensor() {
    return NamedSensor{kName,
                       [this](const std::string& t_text) { said_.push_back(t_text); },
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

  std::filesystem::path names_;
  std::vector<std::string> said_;
  std::vector<std::filesystem::path> opened_;
  std::string refusal_;
  bool is_there_{true};
  NamedSensor::Clock::time_point now_{NamedSensor::Clock::now()};
};

TEST_F(NamedSensorTest, IsFoundByItsNameAndNoOtherDeviceIsOpened) {
  Plug("event3", "A keyboard");
  Plug("event2", "Sony PLAYSTATION(R)3 Controller");
  Plug("js1", kName);
  std::filesystem::create_directories(names_ / "event5");
  auto sensor = Sensor();
  EXPECT_FALSE(sensor.Read());
  EXPECT_TRUE(opened_.empty()) << "none of these is it";
  Plug("event14", kName);
  now_ += 1s;
  const auto sample = sensor.Read();
  ASSERT_TRUE(sample);
  EXPECT_EQ(sample->y, 1.0);
  static_cast<void>(sensor.Read());
  EXPECT_EQ(opened_, std::vector<std::filesystem::path>{"/made/up/event14"}) << "and only once";
  EXPECT_EQ(said_.size(), 1U);
}

TEST_F(NamedSensorTest, ComesBackUnderAnotherNumber) {
  Plug("event14", kName);
  auto sensor = Sensor();
  ASSERT_TRUE(sensor.Read());
  now_ += 10s;
  is_there_ = false;
  Unplug("event14");
  EXPECT_FALSE(sensor.Read());
  for (int time = 0; time < 5; ++time) {
    EXPECT_FALSE(sensor.Read());
    now_ += 1s;
  }
  EXPECT_EQ(opened_.size(), 1U);
  EXPECT_EQ(said_.size(), 2U) << "found, and gone: told once each";
  is_there_ = true;
  Plug("event7", kName);
  EXPECT_TRUE(sensor.Read());
  EXPECT_EQ(opened_.back(), "/made/up/event7");
  EXPECT_EQ(said_.size(), 3U);
}

TEST_F(NamedSensorTest, IsLookedForOnceASecond) {
  auto sensor = Sensor();
  EXPECT_FALSE(sensor.Read());
  Plug("event14", kName);
  now_ += 999ms;
  EXPECT_FALSE(sensor.Read()) << "reading the folder a hundred times a second is work for nothing";
  now_ += 1ms;
  EXPECT_TRUE(sensor.Read());
}

TEST_F(NamedSensorTest, ADeviceThatMayNotBeOpenedIsToldOnceAndTriedAgain) {
  Plug("event14", kName);
  refusal_ = "Permission denied";
  auto sensor = Sensor();
  for (int time = 0; time < 5; ++time) {
    EXPECT_FALSE(sensor.Read());
    now_ += 1s;
  }
  EXPECT_EQ(opened_.size(), 5U);
  ASSERT_EQ(said_.size(), 1U);
  EXPECT_NE(said_[0].find(refusal_), std::string::npos) << said_[0];
  refusal_.clear();
  EXPECT_TRUE(sensor.Read());
}

TEST_F(NamedSensorTest, WithoutTheFolderThereIsNoSensor) {
  std::filesystem::remove_all(names_);
  auto sensor = Sensor();
  EXPECT_NO_THROW(EXPECT_FALSE(sensor.Read()));
}

TEST(InputSensor, RefusesWhatIsNoAccelerometer) {
  EXPECT_THROW(InputSensor{"/none/such"}, std::runtime_error);
  EXPECT_THROW(InputSensor{"/dev/null"}, std::runtime_error);
}

}  // namespace

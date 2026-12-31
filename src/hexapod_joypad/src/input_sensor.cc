/**
 * @file input_sensor.cc
 * @brief The accelerometer of the PS3 joypad, as the Linux input system gives it.
 *
 * SPDX-License-Identifier: MIT
 */

#include "input_sensor.h"

#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <fstream>
#include <set>
#include <stdexcept>
#include <system_error>
#include <utility>
#include <vector>

namespace hexapod::joypad {

namespace {

constexpr const char* kEventPrefix{"event"};
constexpr const char* kJoystickPrefix{"js"};

/** @brief The value of an axis in g; nothing when the device is gone or gives no scale. */
std::optional<double> ReadAxis(const int t_descriptor, const unsigned int t_axis) {
  input_absinfo axis{};
  int answer = ioctl(t_descriptor, EVIOCGABS(t_axis), &axis);
  while (answer < 0 && errno == EINTR) {
    answer = ioctl(t_descriptor, EVIOCGABS(t_axis), &axis);
  }
  // The kernel gives the resolution of an accelerometer in units for each g.
  if (answer < 0 || axis.resolution <= 0) {
    return std::nullopt;
  }
  return static_cast<double>(axis.value) / axis.resolution;
}

}  // namespace

InputSensor::InputSensor(const std::filesystem::path& t_device)
    : descriptor_{open(t_device.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC)} {
  if (descriptor_ < 0) {
    throw std::runtime_error(t_device.string() + ": " + std::generic_category().message(errno));
  }
  if (!Read()) {
    close(descriptor_);
    throw std::runtime_error(t_device.string() + ": it is no accelerometer with three axes and a scale");
  }
}

InputSensor::~InputSensor() { close(descriptor_); }

std::optional<Acceleration> InputSensor::Read() {
  const auto right = ReadAxis(descriptor_, ABS_X);
  const auto upwards = ReadAxis(descriptor_, ABS_Y);
  const auto closer = ReadAxis(descriptor_, ABS_Z);
  if (!right || !upwards || !closer) {
    return std::nullopt;
  }
  return Acceleration{.x = *right, .y = *upwards, .z = *closer};
}

NamedSensor::NamedSensor(std::string t_name, Report t_report, InputPlaces t_places, Open t_open,
                         std::function<Clock::time_point()> t_now)
    : name_{std::move(t_name)},
      report_{std::move(t_report)},
      places_{std::move(t_places)},
      open_{std::move(t_open)},
      now_{std::move(t_now)} {}

std::unique_ptr<MotionSensor> NamedSensor::OpenInput(const std::filesystem::path& t_device) {
  return std::make_unique<InputSensor>(t_device);
}

std::optional<Acceleration> NamedSensor::Read() {
  Search();
  if (!sensor_) {
    return std::nullopt;
  }
  const auto sample = sensor_->Read();
  if (!sample) {
    searched_ = now_();
    Lose("the motion sensor of the joypad is gone");
  }
  return sample;
}

NamedSensor::Finding NamedSensor::Find() const {
  std::error_code error;
  std::filesystem::directory_iterator entry{places_.names, error};
  if (error) {
    return {.device = {}, .problem = places_.names.string() + " cannot be read: " + error.message()};
  }
  std::set<std::filesystem::path> joysticks;
  std::vector<std::pair<std::filesystem::path, std::filesystem::path>> sensors;  // The controller, and the device.
  // A device may go away between two steps, so nothing here throws.
  for (; !error && entry != std::filesystem::directory_iterator{}; entry.increment(error)) {
    const std::string number = entry->path().filename().string();
    std::error_code gone;
    const auto controller = std::filesystem::canonical(entry->path() / "device", gone).parent_path();
    if (gone) {
      continue;
    }
    std::ifstream file{entry->path() / "device" / "name"};
    std::string name;
    std::getline(file, name);
    if (name == name_) {
      if (number.starts_with(kEventPrefix)) {
        sensors.emplace_back(controller, places_.devices / number);
      }
    } else if (number.starts_with(kJoystickPrefix)) {
      joysticks.insert(controller);
    }
  }
  if (sensors.empty()) {
    return {.device = {}, .problem = "there is no input device called '" + name_ + "'"};
  }
  if (sensors.size() > 1 || joysticks.size() > 1) {
    return {.device = {},
            .problem = "there are " + std::to_string(std::max(sensors.size(), joysticks.size())) +
                       " joypads, and nothing tells which one the robot obeys: switch the others off"};
  }
  if (!joysticks.contains(sensors.front().first)) {
    return {.device = {}, .problem = "the motion sensor belongs to no joystick"};
  }
  return {.device = sensors.front().second, .problem = {}};
}

void NamedSensor::Lose(const std::string& t_why) {
  sensor_.reset();
  if (problem_ != t_why) {
    problem_ = t_why;
    report_(t_why, true);
  }
}

void NamedSensor::Search() {
  const auto now = now_();
  if (searched_ && now - *searched_ < kSearchPeriod) {
    return;
  }
  searched_ = now;
  const auto [device, problem] = Find();
  if (!problem.empty()) {
    Lose(problem);
    return;
  }
  if (sensor_ && device == device_) {
    return;
  }
  if (sensor_) {
    // Another one in the same second. The gap until the next search has to be seen.
    Lose("the motion sensor of the joypad is another one");
    return;
  }
  try {
    sensor_ = open_(device);
    device_ = device;
    problem_.clear();
    report_("the motion sensor of the joypad is " + device.string(), false);
  } catch (const std::runtime_error& error) {
    Lose(std::string{"the motion sensor of the joypad cannot be read: "} + error.what());
  }
}

}  // namespace hexapod::joypad

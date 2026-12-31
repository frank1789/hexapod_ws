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

#include <cerrno>
#include <fstream>
#include <stdexcept>
#include <system_error>
#include <utility>

namespace hexapod::joypad {

namespace {

constexpr const char* kEventPrefix{"event"};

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
  if (!sensor_) {
    Search();
  }
  if (!sensor_) {
    return std::nullopt;
  }
  const auto sample = sensor_->Read();
  if (!sample) {
    sensor_.reset();
    report_("the motion sensor of the joypad is gone");
  }
  return sample;
}

std::optional<std::filesystem::path> NamedSensor::Find() const {
  std::error_code error;
  std::filesystem::directory_iterator entry{places_.names, error};
  // A device may go away between two steps, so nothing here throws.
  for (; !error && entry != std::filesystem::directory_iterator{}; entry.increment(error)) {
    const std::string number = entry->path().filename().string();
    if (!number.starts_with(kEventPrefix)) {
      continue;
    }
    std::ifstream file{entry->path() / "device" / "name"};
    if (std::string name; std::getline(file, name) && name == name_) {
      return places_.devices / number;
    }
  }
  return std::nullopt;
}

void NamedSensor::Search() {
  const auto now = now_();
  if (searched_ && now - *searched_ < kSearchPeriod) {
    return;
  }
  searched_ = now;
  const auto device = Find();
  if (!device) {
    problem_.clear();
    return;
  }
  try {
    sensor_ = open_(*device);
    problem_.clear();
    report_("the motion sensor of the joypad is " + device->string());
  } catch (const std::runtime_error& error) {
    if (problem_ != error.what()) {
      problem_ = error.what();
      report_("the motion sensor of the joypad cannot be read: " + problem_);
    }
  }
}

}  // namespace hexapod::joypad

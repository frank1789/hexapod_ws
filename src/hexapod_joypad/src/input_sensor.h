/**
 * @file input_sensor.h
 * @brief The accelerometer of the PS3 joypad, as the Linux input system gives it.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef INPUT_SENSOR_H
#define INPUT_SENSOR_H

#include <chrono>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>

#include "motion_sensor.h"

namespace hexapod::joypad {

/**
 * @brief One open device, `/dev/input/event<N>`.
 *
 * It asks the kernel for the values of now and reads no events: a joypad that lies still sends none, because
 * the kernel passes on changes alone, and would look as if it were gone.
 */
class InputSensor final : public MotionSensor {
 public:
  /** @throws std::runtime_error if the device cannot be opened, or is not an accelerometer with three axes */
  explicit InputSensor(const std::filesystem::path& t_device);
  ~InputSensor() override;
  InputSensor(const InputSensor&) = delete;
  InputSensor& operator=(const InputSensor&) = delete;
  InputSensor(InputSensor&&) = delete;
  InputSensor& operator=(InputSensor&&) = delete;

  /** @brief Nothing once the joypad has gone: this device never comes back, the kernel makes another. */
  [[nodiscard]] std::optional<Acceleration> Read() override;

 private:
  int descriptor_;
};

/** @brief Where the input devices are; a test has folders of its own. */
struct InputPlaces {
  std::filesystem::path names{"/sys/class/input"};
  std::filesystem::path devices{"/dev/input"};
};

/**
 * @brief The device with a name, which may go away and come back under another number.
 *
 * It is looked for by the names in `/sys/class/input`, so no device but the right one is ever opened.
 *
 * It has to belong to the joypad whose buttons the robot obeys. `joy_node` picks that one by its place in the list of
 * SDL, which is no number of a device, and says nowhere which it took. So **there must be no doubt: a single joystick,
 * and the sensor in the same controller**, which the two share as parent in sysfs. With a second joystick there is no
 * sensor, also when it joins later: that is looked at once a second.
 */
class NamedSensor final : public MotionSensor {
 public:
  using Clock = std::chrono::steady_clock;
  /** @brief Opens a device, or throws std::runtime_error. */
  using Open = std::function<std::unique_ptr<MotionSensor>(const std::filesystem::path& t_device)>;
  /** @brief Told of a change, once: found, or why there is none, which is a problem. */
  using Report = std::function<void(const std::string& t_text, bool t_is_problem)>;

  /** @brief How long after a search, or after the sensor was lost, the next one is. So a loss is never missed. */
  static constexpr std::chrono::seconds kSearchPeriod{1};

  /** @param t_now the time, which a test makes up */
  NamedSensor(std::string t_name, Report t_report, InputPlaces t_places = {}, Open t_open = OpenInput,
              std::function<Clock::time_point()> t_now = Clock::now);

  [[nodiscard]] std::optional<Acceleration> Read() override;

  [[nodiscard]] static std::unique_ptr<MotionSensor> OpenInput(const std::filesystem::path& t_device);

 private:
  /** @brief The device to read, or in words why there is none. */
  struct Finding {
    std::filesystem::path device;
    std::string problem;
  };
  [[nodiscard]] Finding Find() const;
  void Search();
  void Lose(const std::string& t_why);

  std::string name_;
  Report report_;
  InputPlaces places_;
  Open open_;
  std::function<Clock::time_point()> now_;
  std::unique_ptr<MotionSensor> sensor_;
  std::filesystem::path device_; /**< That of the sensor. */
  std::optional<Clock::time_point> searched_;
  std::string problem_; /**< The last one told, so that it is not told every second. Empty while there is a sensor. */
};

}  // namespace hexapod::joypad

#endif  // INPUT_SENSOR_H

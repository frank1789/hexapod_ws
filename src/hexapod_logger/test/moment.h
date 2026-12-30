#ifndef HEXAPOD_LOGGER_TEST_MOMENT_H_
#define HEXAPOD_LOGGER_TEST_MOMENT_H_

#include <chrono>

#include "hexapod_logger/line.h"

namespace hexapod::logger::test {

/** @brief So long after 2026-12-30T14:02:00Z, by both clocks. */
inline Moment After(const std::chrono::milliseconds t_time) {
  using std::chrono::year;
  const std::chrono::sys_days day{year{2026} / 12 / 30};
  return {.steady = SteadyTime{std::chrono::hours{1}} + t_time,
          .wall = WallTime{day} + std::chrono::hours{14} + std::chrono::minutes{2} + t_time};
}

}  // namespace hexapod::logger::test

#endif  // HEXAPOD_LOGGER_TEST_MOMENT_H_

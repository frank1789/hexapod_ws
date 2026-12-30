/**
 * @file jump_meter.h
 * @brief The largest step of a joint between two poses, over every pose and not only those written.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_LOGGER_JUMP_METER_H_
#define HEXAPOD_LOGGER_JUMP_METER_H_

#include <functional>
#include <map>
#include <string>
#include <vector>

#include "hexapod_logger/line.h"

namespace hexapod::logger {

/**
 * @brief The poses come faster than they are written, so a jump that was undone at once would not
 * be in the file. This looks at each of them.
 */
class JumpMeter {
 public:
  struct Jump {
    std::string joint; /**< empty when there was no second pose to compare with */
    double degrees{};
    double seconds{}; /**< between the two poses: the first after a pause may be far away */
  };

  /** @brief A pose: as many degrees as names. A name without a number is left out. */
  void Update(const std::vector<std::string>& t_names, const std::vector<double>& t_degrees, SteadyTime t_now);

  /** @brief The largest since the last call. */
  Jump Take();

 private:
  struct Joint {
    double degrees{};
    SteadyTime at;
  };

  std::map<std::string, Joint, std::less<>> joints_;
  Jump largest_;
};

}  // namespace hexapod::logger

#endif  // HEXAPOD_LOGGER_JUMP_METER_H_

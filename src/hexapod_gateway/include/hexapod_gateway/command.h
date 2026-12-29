/**
 * @file command.h
 * @brief What a client may ask of the robot, and the answer it gets: see doc/gateway-protocol.md.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GATEWAY_COMMAND_H_
#define HEXAPOD_GATEWAY_COMMAND_H_

#include <cstdint>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace hexapod::gateway {

/** @brief Why a frame was not carried out. The list is closed: a client knows every name in it. */
enum class Refusal : std::uint8_t {
  kMalformed,         /**< no JSON object, or a field that is missing, unknown or of the wrong type */
  kUnknownCommand,    /**< a type that is not on the list */
  kNotImplemented,    /**< a type that is reserved for later */
  kOutOfRange,        /**< a number outside its bounds, no such gait, or no such optional topic */
  kCommandsOff,       /**< `allow_commands` is false */
  kAddressNotAllowed, /**< the client is neither on a private network nor on Tailscale */
  kRateLimited,       /**< too many commands a second */
  kRobotUnreachable,  /**< nobody on the ROS graph takes this command */
  kNoAnswer,          /**< it was sent, and the robot did not confirm it in time */
  kRobotRefused,      /**< the robot said no; `detail` holds its words */
  kStopped,           /**< a stop came first */
};

/** @brief The name of a reason on the wire. */
[[nodiscard]] std::string_view NameOf(Refusal t_refusal);

/** @brief Hold the last angles, as the button `playstation` does. */
struct Stop {};

/**
 * @brief Let the poses reach the servos, as the button `start` does.
 *
 * The ticket is the one the client held when somebody pressed the button. Only the bridge
 * knows whether it is still good, and it is never replaced by a newer one on the way: that
 * would make a press that was held up look like one of now.
 */
struct Arm {
  std::uint64_t ticket{};
};

/** @brief A change to the walk, as in GaitSettings.msg: an empty name or a zero leaves it as it is. */
struct GaitChange {
  std::string gait;
  double speed{};
  double step_length{}; /**< metres; the range is the robot's, so CommandRelay checks it */
  double step_height{}; /**< the same */
};

/** @brief The time between two motor writes. The servo node limits it; 0 is its own setting. */
struct ServoSpeed {
  std::uint32_t interval_ms{};
};

/**
 * @brief Everything a client can make the gateway do, and nothing else.
 *
 * None of them holds an angle of a joint, and none ever may: poses come from the rig alone.
 */
using Order = std::variant<Stop, Arm, GaitChange, ServoSpeed>;

/**
 * @brief Send this client a topic the hello marks as optional, or stop sending it.
 *
 * No order, on purpose: it goes no further than the gateway, changes nothing for anybody else,
 * and is answered whether or not the client may command.
 */
struct WatchRequest {
  std::string topic; /**< as the client wrote it; the server knows which exist */
  bool wanted{};
};

/** @brief One frame of a client, taken apart. */
struct CommandFrame {
  std::optional<std::int64_t> id; /**< chosen by the client; none when it could not be read */
  std::string_view command;       /**< its type, when that is one on the list; else empty */
  std::variant<Refusal, Order, WatchRequest> content{Refusal::kMalformed};
};

/** @brief Read a frame. Whatever is wrong with it becomes a reason; nothing is thrown. */
[[nodiscard]] CommandFrame ParseCommand(std::string_view t_bytes);

/** @brief Whether a frame is about what is sent to the client, right or wrong, and not about the robot. */
[[nodiscard]] bool IsAboutWatching(const CommandFrame& t_frame);

/** @brief The answer to a frame: accepted, or refused with the reason. `t_detail` is for a person. */
[[nodiscard]] std::string EncodeAnswer(std::optional<std::int64_t> t_id, std::string_view t_command,
                                       std::optional<Refusal> t_refusal, std::string_view t_detail = {});

/** @brief What the hello says to a client that may command: the types, and the bounds of each. */
[[nodiscard]] nlohmann::ordered_json CommandsOffered();

/** @brief What the hello says to a client that may not, and why. */
[[nodiscard]] nlohmann::ordered_json CommandsRefused(Refusal t_reason);

}  // namespace hexapod::gateway

#endif  // HEXAPOD_GATEWAY_COMMAND_H_

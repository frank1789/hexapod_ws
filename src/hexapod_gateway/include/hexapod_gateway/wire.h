/**
 * @file wire.h
 * @brief What goes over the WebSocket, version 1: see doc/gateway-protocol.md.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GATEWAY_WIRE_H_
#define HEXAPOD_GATEWAY_WIRE_H_

#include <cstddef>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace hexapod::gateway {

inline constexpr std::uint8_t kProtocolVersion = 1;

/** @brief Bytes in front of the JPEG: version, channel, two zeros, and the stamp. */
inline constexpr std::size_t kPictureHeaderSize = 12;

/** @brief The ends of the colours a depth picture is drawn in. */
struct DepthRange {
  double near_m{};
  double far_m{};
};

/** @brief One thing a client can expect, as the hello announces it. */
struct Feed {
  std::string name;                    /**< what the messages call it */
  std::string source;                  /**< the ROS topic it comes from */
  std::optional<std::uint8_t> channel; /**< of a picture; a feed without one is text */
  bool optional{};                     /**< sent only to a client that asked with `watch` */
  std::optional<DepthRange> range{};   /**< of a depth picture, for the legend of a viewer */
  std::string aligned_to{};            /**< the picture this one lies over exactly; empty for none */
};

/**
 * @brief The first frame of every connection.
 *
 * @param t_commands what this client may ask of the robot, from command.h
 */
[[nodiscard]] std::string EncodeHello(std::span<const Feed> t_feeds, const nlohmann::ordered_json& t_commands);

/**
 * @brief A small message, as JSON.
 *
 * Bytes that are not UTF-8 are replaced and a number that is not finite becomes null, so
 * nothing the robot says can make a frame that a client cannot parse.
 */
[[nodiscard]] std::string EncodeMessage(std::string_view t_feed, std::int64_t t_stamp_ns,
                                        const nlohmann::ordered_json& t_data);

/**
 * @brief The sign of life: that the gateway is there, and what its clock says.
 *
 * A viewer cannot see the pings of the WebSocket, and without this could not tell a gateway
 * whose topics are quiet from one that is gone. The clock is what the age of a picture is
 * told by: that of the viewer is not the one that stamped it.
 */
[[nodiscard]] std::string EncodeAlive(std::int64_t t_stamp_ns);

/** @brief A picture: the header, and the bytes of the JPEG as they came. */
[[nodiscard]] std::string EncodePicture(std::uint8_t t_channel, std::int64_t t_stamp_ns,
                                        std::span<const std::uint8_t> t_jpeg);

/** @brief Whether the bytes begin like a JPEG. Nothing here decodes one. */
[[nodiscard]] bool LooksLikeJpeg(std::span<const std::uint8_t> t_bytes);

}  // namespace hexapod::gateway

#endif  // HEXAPOD_GATEWAY_WIRE_H_

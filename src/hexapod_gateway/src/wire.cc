/**
 * @file wire.cc
 * @brief What goes over the WebSocket, version 1: see doc/gateway-protocol.md.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gateway/wire.h"

#include <algorithm>
#include <array>

namespace hexapod::gateway {

namespace {

using Json = nlohmann::ordered_json;

constexpr std::array<std::uint8_t, 3> kJpegMagic{0xFF, 0xD8, 0xFF};
constexpr unsigned kBitsPerByte = 8;
constexpr unsigned kByteMask = 0xFFU;

std::string Dump(const Json& t_json) { return t_json.dump(-1, ' ', false, Json::error_handler_t::replace); }

}  // namespace

std::string EncodeHello(const std::span<const Feed> t_feeds, const Json& t_commands) {
  Json topics = Json::array();
  for (const Feed& feed : t_feeds) {
    Json entry{{"name", feed.name}, {"kind", feed.channel ? "picture" : "text"}, {"source", feed.source}};
    if (feed.channel) {
      entry["channel"] = *feed.channel;
    }
    if (feed.optional) {
      entry["optional"] = true;
    }
    if (feed.range) {
      entry["near_m"] = feed.range->near_m;
      entry["far_m"] = feed.range->far_m;
    }
    if (!feed.aligned_to.empty()) {
      entry["aligned_to"] = feed.aligned_to;
    }
    topics.push_back(std::move(entry));
  }
  return Dump(
      Json{{"type", "hello"}, {"protocol", kProtocolVersion}, {"topics", std::move(topics)}, {"commands", t_commands}});
}

std::string EncodeMessage(const std::string_view t_feed, const std::int64_t t_stamp_ns, const Json& t_data) {
  return Dump(Json{{"topic", t_feed}, {"stamp_ns", t_stamp_ns}, {"data", t_data}});
}

std::string EncodeAlive(const std::int64_t t_stamp_ns) {
  return Dump(Json{{"type", "alive"}, {"stamp_ns", t_stamp_ns}});
}

std::string EncodePicture(const std::uint8_t t_channel, const std::int64_t t_stamp_ns,
                          const std::span<const std::uint8_t> t_jpeg) {
  std::string frame;
  frame.reserve(kPictureHeaderSize + t_jpeg.size());
  frame.push_back(static_cast<char>(kProtocolVersion));
  frame.push_back(static_cast<char>(t_channel));
  frame.append(2, '\0');
  // Byte by byte, so that the order does not depend on the machine.
  const auto stamp = static_cast<std::uint64_t>(t_stamp_ns);
  for (unsigned byte = 0; byte < sizeof(stamp); ++byte) {
    frame.push_back(static_cast<char>((stamp >> (byte * kBitsPerByte)) & kByteMask));
  }
  frame.append(t_jpeg.begin(), t_jpeg.end());
  return frame;
}

bool LooksLikeJpeg(const std::span<const std::uint8_t> t_bytes) {
  return t_bytes.size() > kJpegMagic.size() && std::ranges::equal(t_bytes.first(kJpegMagic.size()), kJpegMagic);
}

}  // namespace hexapod::gateway

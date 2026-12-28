/**
 * @file outbox.h
 * @brief What waits to be sent: the newest frame of each feed and nothing older.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GATEWAY_OUTBOX_H_
#define HEXAPOD_GATEWAY_OUTBOX_H_

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace hexapod::gateway {

/** @brief One encoded frame. Its bytes are shared by every client it goes to. */
struct Frame {
  std::size_t feed{};
  std::shared_ptr<const std::string> bytes;
  bool binary{};
};

/**
 * @brief One place per feed, so that its size does not depend on how slow the reader is.
 *
 * Everything the gateway carries is a state: the newest replaces the one before it, and a
 * client that cannot keep up misses frames instead of seeing old ones.
 */
class Outbox {
 public:
  explicit Outbox(std::size_t t_feeds);

  /**
   * @brief Put a frame in the place of its feed.
   *
   * @return true when it replaced one that was never taken
   * @throws std::out_of_range on a feed that does not exist
   */
  bool Put(Frame t_frame);

  /** @brief Forget what waits in the place of a feed, if anything does. */
  void Clear(std::size_t t_feed);

  /** @brief Take the next frame, the feeds in turn, so that none starves another. */
  [[nodiscard]] std::optional<Frame> Take();

 private:
  std::vector<std::optional<Frame>> places_;
  std::size_t next_{};
};

}  // namespace hexapod::gateway

#endif  // HEXAPOD_GATEWAY_OUTBOX_H_

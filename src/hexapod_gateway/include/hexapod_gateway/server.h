/**
 * @file server.h
 * @brief One TCP port: the web viewer over HTTP, the feeds over a WebSocket.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GATEWAY_SERVER_H_
#define HEXAPOD_GATEWAY_SERVER_H_

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "hexapod_gateway/command.h"
#include "hexapod_gateway/peer_address.h"
#include "hexapod_gateway/points_file.h"
#include "hexapod_gateway/static_site.h"

namespace hexapod::gateway {

/**
 * @brief How an order ended: nothing when it was accepted, else why not; and words for a person.
 *
 * To be called once at most, from any thread, and not after the server is gone.
 */
using Reply = std::function<void(std::optional<Refusal> t_refusal, std::string_view t_detail)>;

/** @brief What the server needs to let clients command. */
struct CommandRules {
  double client_rate_hz{}; /**< orders a second from one client; a stop is never counted */
  double total_rate_hz{};  /**< the same from all of them */

  /** @brief Carries an order out. Called on the thread of the server, and must not wait. */
  std::function<void(const Order& t_order, const std::string& t_peer, Reply t_reply)> act;

  /** @brief Whose orders are taken. Replaced only by a test, which has no foreign address. */
  std::function<bool(std::span<const std::uint8_t> t_address)> may_command = MayCommand;
};

struct ServerOptions {
  std::string address; /**< to listen on; 0.0.0.0 is every interface */
  int port{};          /**< 0 lets the system choose one, for a test */
  std::size_t feeds{}; /**< how many there are; a frame names one by its number */
  /** @brief The feeds a client gets only while it asks for them with `watch`: name and number. */
  std::map<std::string, std::size_t, std::less<>> optional_feeds{};
  std::string hello; /**< the first frame of every connection */
  /** @brief The same for a client whose address may not command; unused without `commands`. */
  std::string hello_to_strangers;
  std::size_t max_clients{};
  std::vector<std::string> allowed_hosts;     /**< names a browser may call it by, see HostAllowed() */
  std::optional<CommandRules> commands;       /**< without it every frame of a client is refused */
  std::shared_ptr<const PointsFile> points{}; /**< the point cloud of the room; null for none */
};

/** @brief Counted since the start, but for the clients, who are the ones connected now. */
struct ServerStats {
  std::uint64_t clients{};
  std::uint64_t frames_overtaken{}; /**< replaced before the server came to them: this machine is busy */
  std::uint64_t frames_dropped{};   /**< replaced by a newer one before a client could take them */
  std::uint64_t frames_discarded{}; /**< sent by clients and refused here, whatever the reason */
  std::uint64_t commands_passed{};  /**< sent by clients and handed to CommandRules::act */
};

/**
 * @brief Sends what it is given to every client, and hands on what they may ask for.
 *
 * It runs on a thread of its own. The one way out of it is CommandRules::act, which gets an
 * Order: a frame that is not on the list of command.h, or comes from an address that may not
 * command, is answered with the reason and forgotten here.
 *
 * A client may also choose which optional feeds it gets. That is between the two of them: it
 * never reaches CommandRules::act, and any client may.
 *
 * Every frame gets one answer. A client that lets too many of them pile up is disconnected.
 *
 * | Address | Answers |
 * |---|---|
 * | `/ws` | the WebSocket |
 * | `/healthz` | the counters as JSON; 503 once Beat() was not called for five seconds |
 * | `/points.pts`, `/points.json` | the point cloud, if there is one |
 * | any other | a file of the site |
 *
 * 403 to a browser that calls it by a name HostAllowed() refuses.
 */
class Server {
 public:
  /**
   * @brief Listen, and return once it does.
   *
   * @throws std::runtime_error when the address and port cannot be had
   */
  Server(ServerOptions t_options, StaticSite t_site);

  /** @brief Close every connection. Nothing may call Publish() any more. */
  ~Server();

  Server(const Server&) = delete;
  Server& operator=(const Server&) = delete;
  Server(Server&&) = delete;
  Server& operator=(Server&&) = delete;

  /** @brief Give a frame to every client, of an optional feed to those that asked. Never waits for one; from any
   * thread. */
  void Publish(std::size_t t_feed, std::string t_bytes, bool t_binary);

  /** @brief Say that the program that feeds this server is alive. */
  void Beat();

  /** @brief How many clients ask for an optional feed now; from any thread. */
  [[nodiscard]] std::size_t Watchers(std::size_t t_feed) const;

  /** @brief The port it listens on, also when the system chose it. */
  [[nodiscard]] int port() const;

  [[nodiscard]] ServerStats stats() const;

 private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace hexapod::gateway

#endif  // HEXAPOD_GATEWAY_SERVER_H_

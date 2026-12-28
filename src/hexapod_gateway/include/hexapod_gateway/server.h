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
#include <memory>
#include <string>
#include <vector>

#include "hexapod_gateway/static_site.h"

namespace hexapod::gateway {

struct ServerOptions {
  std::string address; /**< to listen on; 0.0.0.0 is every interface */
  int port{};          /**< 0 lets the system choose one, for a test */
  std::size_t feeds{}; /**< how many there are; a frame names one by its number */
  std::string hello;   /**< the first frame of every connection */
  std::size_t max_clients{};
  std::vector<std::string> allowed_hosts; /**< names a browser may call it by, see HostAllowed() */
};

/** @brief Counted since the start, but for the clients, who are the ones connected now. */
struct ServerStats {
  std::uint64_t clients{};
  std::uint64_t frames_overtaken{}; /**< replaced before the server came to them: this machine is busy */
  std::uint64_t frames_dropped{};   /**< replaced by a newer one before a client could take them */
  std::uint64_t frames_discarded{}; /**< sent by clients, and not read */
};

/**
 * @brief Sends what it is given to every client, and does nothing with what they send.
 *
 * It runs on a thread of its own. There is no callback out of it: what a client sends is
 * counted and forgotten here, so it cannot reach the ROS side at all.
 *
 * | Address | Answers |
 * |---|---|
 * | `/ws` | the WebSocket |
 * | `/healthz` | the counters as JSON; 503 once Beat() was not called for five seconds |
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

  /** @brief Give a frame to every client. Never waits for one; from any thread. */
  void Publish(std::size_t t_feed, std::string t_bytes, bool t_binary);

  /** @brief Say that the program that feeds this server is alive. */
  void Beat();

  /** @brief The port it listens on, also when the system chose it. */
  [[nodiscard]] int port() const;

  [[nodiscard]] ServerStats stats() const;

 private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace hexapod::gateway

#endif  // HEXAPOD_GATEWAY_SERVER_H_

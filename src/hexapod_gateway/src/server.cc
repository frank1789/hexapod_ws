/**
 * @file server.cc
 * @brief One TCP port: the web viewer over HTTP, the feeds over a WebSocket.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gateway/server.h"

#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <uwebsockets/App.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <format>
#include <future>
#include <mutex>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <utility>
#include <vector>

#include "hexapod_gateway/outbox.h"

namespace hexapod::gateway {

namespace {

using Clock = std::chrono::steady_clock;

// Nothing a client sends is read, so there is no reason to accept much of it.
constexpr unsigned kLongestClientFrame = 1024;
// Without a word for this long, pings and their answers included, a client is gone.
constexpr std::uint16_t kIdleTimeoutS = 30;
// What the kernel may hold for a client beyond what is on its way. Its own limit grows to
// megabytes, which is seconds of pictures: a slow client would be shown the past.
constexpr int kUnsentLimitBytes = 128 * 1024;
constexpr auto kSilentFeederLimit = std::chrono::seconds(5);

constexpr std::string_view kNotBuiltPage =
    "The gateway is running, but the web viewer was not built into this image.\n"
    "Godot exports it on x86-64 only. The WebSocket is at /ws.\n";

constexpr std::string_view kUnknownNamePage =
    "The gateway does not know itself by this name. Open it by its IP address, or add the\n"
    "name to allowed_hosts (HEXAPOD_GATEWAY_HOSTS), see doc/gateway-protocol.md.\n";

struct Client {
  Outbox outbox{0};  // uWebSockets wants a default; Upgrade() gives the real size
};

using Socket = uWS::WebSocket<false, true, Client>;
using Response = uWS::HttpResponse<false>;

int DescriptorOf(Socket* t_socket) {
  // uSockets hands the descriptor over inside a pointer.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return static_cast<int>(reinterpret_cast<std::intptr_t>(t_socket->getNativeHandle()));
}

// Sends what the connection takes now and the rest whenever it takes more, without a copy.
void SendBody(Response* t_response, const std::string_view t_body) {
  if (t_response->tryEnd(t_body, t_body.size()).second) {
    return;
  }
  t_response->onAborted([] {});
  t_response->onWritable([t_response, t_body](const std::uintmax_t t_offset) {
    return t_response->tryEnd(t_body.substr(t_offset), t_body.size()).first;
  });
}

void SendAsset(Response* t_response, uWS::HttpRequest* t_request, const Asset& t_asset) {
  const bool unchanged = t_request->getHeader("if-none-match") == t_asset.etag;
  const bool compressed =
      !t_asset.gzip.empty() && t_request->getHeader("accept-encoding").find("gzip") != std::string_view::npos;
  t_response->writeStatus(unchanged ? "304 Not Modified" : "200 OK");
  t_response->writeHeader("ETag", t_asset.etag);
  // Ask every time, and be told that it did not change: a new viewer is seen at once.
  t_response->writeHeader("Cache-Control", "no-cache");
  if (unchanged) {
    t_response->endWithoutBody();
    return;
  }
  t_response->writeHeader("Content-Type", t_asset.content_type);
  t_response->writeHeader("X-Content-Type-Options", "nosniff");
  if (!t_asset.gzip.empty()) {
    t_response->writeHeader("Vary", "Accept-Encoding");
  }
  if (compressed) {
    t_response->writeHeader("Content-Encoding", "gzip");
  }
  SendBody(t_response, compressed ? t_asset.gzip : t_asset.body);
}

}  // namespace

class Server::Impl {
 public:
  Impl(ServerOptions t_options, StaticSite t_site)
      : options_(std::move(t_options)), site_(std::move(t_site)), mailbox_(options_.feeds) {
    Beat();
    std::promise<int> listening;
    std::future<int> port = listening.get_future();
    // The thread owns it: set_value() may still be running when get() has returned here.
    thread_ = std::thread([this, promise = std::move(listening)]() mutable { Run(std::move(promise)); });
    port_ = port.get();
    if (port_ <= 0) {
      thread_.join();
      throw std::runtime_error(
          std::format("cannot listen on {} port {}: is it taken?", options_.address, options_.port));
    }
  }

  ~Impl() {
    if (thread_.joinable()) {
      loop_->defer([this] { app_->close(); });
      thread_.join();
    }
  }

  Impl(const Impl&) = delete;
  Impl& operator=(const Impl&) = delete;
  Impl(Impl&&) = delete;
  Impl& operator=(Impl&&) = delete;

  void Publish(Frame t_frame) {
    {
      const std::scoped_lock lock(mailbox_mutex_);
      if (mailbox_.Put(std::move(t_frame))) {
        ++frames_overtaken_;
      }
      if (std::exchange(delivery_due_, true)) {
        return;
      }
    }
    loop_->defer([this] { Deliver(); });
  }

  void Beat() { fed_at_ = Clock::now().time_since_epoch().count(); }

  [[nodiscard]] int port() const { return port_; }

  [[nodiscard]] ServerStats stats() const {
    return {.clients = client_count_,
            .frames_overtaken = frames_overtaken_,
            .frames_dropped = frames_dropped_,
            .frames_discarded = frames_discarded_};
  }

 private:
  void Run(std::promise<int> t_listening) {
    uWS::App app;
    app_ = &app;
    loop_ = uWS::Loop::get();
    app.get("/healthz", [this](Response* t_response, uWS::HttpRequest* t_request) {
      if (KnownByName(t_response, t_request)) {
        AnswerHealth(t_response);
      }
    });
    app.ws<Client>("/ws", Behaviour());
    app.get("/*", [this](Response* t_response, uWS::HttpRequest* t_request) {
      if (KnownByName(t_response, t_request)) {
        AnswerFile(t_response, t_request);
      }
    });
    app.any("/*", [](Response* t_response, uWS::HttpRequest* /*request*/) {
      t_response->writeStatus("405 Method Not Allowed")->writeHeader("Allow", "GET")->end();
    });

    int port = 0;
    // Exclusive: by default two gateways would share the port, and the clients, silently.
    app.listen(options_.address, options_.port, LIBUS_LISTEN_EXCLUSIVE_PORT, [&port](us_listen_socket_t* t_socket) {
      if (t_socket != nullptr) {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        port = us_socket_local_port(0, reinterpret_cast<us_socket_t*>(t_socket));
      }
    });
    t_listening.set_value(port);
    if (port > 0) {
      app.run();
    }
  }

  uWS::App::WebSocketBehavior<Client> Behaviour() {
    uWS::App::WebSocketBehavior<Client> behaviour;
    behaviour.compression = uWS::DISABLED;
    behaviour.maxPayloadLength = kLongestClientFrame;
    behaviour.idleTimeout = kIdleTimeoutS;
    behaviour.upgrade = [this](Response* t_response, uWS::HttpRequest* t_request, us_socket_context_t* t_context) {
      Upgrade(t_response, t_request, t_context);
    };
    behaviour.open = [this](Socket* t_socket) { Open(t_socket); };
    // Not from inside this callback: uSockets 0.8.8 stops waiting for room when it returns,
    // unless a write failed, and us_socket_write2, which sends the long frames, does not say
    // that it did. The rest of a frame written in part would stay here until the next ping.
    behaviour.drain = [this](Socket* t_socket) {
      loop_->defer([this, t_socket] {
        if (clients_.contains(t_socket)) {
          Pump(t_socket);
        }
      });
    };
    behaviour.message = [this](Socket* /*socket*/, std::string_view /*bytes*/, uWS::OpCode /*code*/) {
      ++frames_discarded_;
    };
    behaviour.close = [this](Socket* t_socket, int /*code*/, std::string_view /*reason*/) {
      clients_.erase(t_socket);
      client_count_ = clients_.size();
    };
    return behaviour;
  }

  // Whether the request may go on; answers it when not.
  bool KnownByName(Response* t_response, uWS::HttpRequest* t_request) const {
    if (HostAllowed(t_request->getHeader("host"), options_.allowed_hosts)) {
      return true;
    }
    t_response->writeStatus("403 Forbidden")
        ->writeHeader("Content-Type", "text/plain; charset=utf-8")
        ->end(kUnknownNamePage);
    return false;
  }

  void Upgrade(Response* t_response, uWS::HttpRequest* t_request, us_socket_context_t* t_context) {
    // Every browser sends Origin here. A program does not, and could write any Host it likes.
    if (!t_request->getHeader("origin").empty() && !KnownByName(t_response, t_request)) {
      return;
    }
    if (!OriginAllowed(t_request->getHeader("origin"), t_request->getHeader("host"))) {
      t_response->writeStatus("403 Forbidden")->end("this page may not read the robot\n");
      return;
    }
    if (clients_.size() >= options_.max_clients) {
      t_response->writeStatus("503 Service Unavailable")->end("too many viewers\n");
      return;
    }
    t_response->upgrade<Client>({.outbox = Outbox(options_.feeds)}, t_request->getHeader("sec-websocket-key"),
                                t_request->getHeader("sec-websocket-protocol"),
                                t_request->getHeader("sec-websocket-extensions"), t_context);
  }

  void Open(Socket* t_socket) {
    const int limit = kUnsentLimitBytes;
    // A refusal costs only the freshness of a slow client, so it is not an error.
    static_cast<void>(setsockopt(DescriptorOf(t_socket), IPPROTO_TCP, TCP_NOTSENT_LOWAT, &limit, sizeof(limit)));
    clients_.insert(t_socket);
    client_count_ = clients_.size();
    t_socket->send(options_.hello, uWS::OpCode::TEXT);
  }

  void Deliver() {
    std::vector<Frame> frames;
    {
      const std::scoped_lock lock(mailbox_mutex_);
      delivery_due_ = false;
      while (auto frame = mailbox_.Take()) {
        frames.push_back(*std::move(frame));
      }
    }
    for (Socket* const socket : clients_) {
      for (const Frame& frame : frames) {
        if (socket->getUserData()->outbox.Put(frame)) {
          ++frames_dropped_;
        }
      }
      Pump(socket);
    }
  }

  // One frame at a time, and only into an empty buffer: what waits longer is replaced in
  // the outbox by something newer.
  static void Pump(Socket* t_socket) {
    while (t_socket->getBufferedAmount() == 0) {
      const std::optional<Frame> frame = t_socket->getUserData()->outbox.Take();
      if (!frame) {
        return;
      }
      t_socket->send(*frame->bytes, frame->binary ? uWS::OpCode::BINARY : uWS::OpCode::TEXT);
    }
  }

  void AnswerHealth(Response* t_response) const {
    const auto silent_for = Clock::now().time_since_epoch() - Clock::duration(fed_at_.load());
    const bool healthy = silent_for < kSilentFeederLimit;
    const ServerStats now = stats();
    t_response->writeStatus(healthy ? "200 OK" : "503 Service Unavailable")
        ->writeHeader("Content-Type", "application/json")
        ->end(std::format(
            R"({{"healthy":{},"clients":{},"frames_overtaken":{},"frames_dropped":{},"frames_discarded":{}}})"
            "\n",
            healthy, now.clients, now.frames_overtaken, now.frames_dropped, now.frames_discarded));
  }

  void AnswerFile(Response* t_response, uWS::HttpRequest* t_request) const {
    const std::string_view path = t_request->getUrl();
    if (site_.empty() && path == "/") {
      t_response->writeHeader("Content-Type", "text/plain; charset=utf-8")->end(kNotBuiltPage);
      return;
    }
    const Asset* const asset = site_.Find(path);
    if (asset == nullptr) {
      t_response->writeStatus("404 Not Found")->end("no such file\n");
      return;
    }
    SendAsset(t_response, t_request, *asset);
  }

  ServerOptions options_;
  StaticSite site_;

  std::mutex mailbox_mutex_;
  Outbox mailbox_;
  bool delivery_due_{};

  std::atomic<Clock::rep> fed_at_;
  std::atomic<std::uint64_t> client_count_;
  std::atomic<std::uint64_t> frames_overtaken_;
  std::atomic<std::uint64_t> frames_dropped_;
  std::atomic<std::uint64_t> frames_discarded_;

  // Only the thread of the server touches these, once it runs.
  std::unordered_set<Socket*> clients_;
  uWS::App* app_{};
  uWS::Loop* loop_{};

  int port_{};
  std::thread thread_;
};

Server::Server(ServerOptions t_options, StaticSite t_site)
    : impl_(std::make_unique<Impl>(std::move(t_options), std::move(t_site))) {}

Server::~Server() = default;

void Server::Publish(const std::size_t t_feed, std::string t_bytes, const bool t_binary) {
  impl_->Publish(
      {.feed = t_feed, .bytes = std::make_shared<const std::string>(std::move(t_bytes)), .binary = t_binary});
}

void Server::Beat() { impl_->Beat(); }

int Server::port() const { return impl_->port(); }

ServerStats Server::stats() const { return impl_->stats(); }

}  // namespace hexapod::gateway

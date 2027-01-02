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

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <format>
#include <future>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <utility>
#include <variant>
#include <vector>

#include "hexapod_gateway/outbox.h"
#include "hexapod_gateway/rate_limit.h"

namespace hexapod::gateway {

namespace {

using Clock = std::chrono::steady_clock;

// The longest command is a tenth of it. A longer frame ends the connection.
constexpr unsigned kLongestClientFrame = 1024;
// Answers a client may be owed. A person never gets there, only a program that does not read.
constexpr std::size_t kMostUnanswered = 64;
constexpr int kPolicyViolation = 1008;  // RFC 6455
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
  Outbox outbox{0};        // uWebSockets wants a default; Upgrade() gives the real size
  std::uint64_t number{};  // never used twice, unlike the address of its socket
  bool may_command{};
  std::optional<Allowance> allowance;
  std::unordered_set<std::size_t> watched;  // the optional feeds it asked for
  std::deque<std::string> answers;          // these are never replaced by newer ones
  std::size_t unanswered{};                 // handed on, and no word yet
  bool is_leaving{};                        // owed too much; closed as soon as this read is through
  bool is_stopped{};                        // since it is leaving
};

using Socket = uWS::WebSocket<false, true, Client>;
using Response = uWS::HttpResponse<false>;

int DescriptorOf(Socket* t_socket) {
  // uSockets hands the descriptor over inside a pointer.
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return static_cast<int>(reinterpret_cast<std::intptr_t>(t_socket->getNativeHandle()));
}

std::span<const std::uint8_t> AddressOf(Socket* t_socket) {
  const std::string_view bytes = t_socket->getRemoteAddress();
  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
  return {reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()};
}

// Sends what the connection takes now and the rest whenever it takes more, without a copy.
// The asset the body is part of is held until then: a newer one may have taken its place.
void SendBody(Response* t_response, const std::string_view t_body, std::shared_ptr<const Asset> t_asset) {
  if (t_response->tryEnd(t_body, t_body.size()).second) {
    return;
  }
  t_response->onAborted([] {});
  t_response->onWritable([t_response, t_body, asset = std::move(t_asset)](const std::uintmax_t t_offset) {
    return t_response->tryEnd(t_body.substr(t_offset), t_body.size()).first;
  });
}

void SendAsset(Response* t_response, uWS::HttpRequest* t_request, std::shared_ptr<const Asset> t_shared) {
  const Asset& asset = *t_shared;
  const bool unchanged = t_request->getHeader("if-none-match") == asset.etag;
  const bool compressed =
      !asset.gzip.empty() && t_request->getHeader("accept-encoding").find("gzip") != std::string_view::npos;
  t_response->writeStatus(unchanged ? "304 Not Modified" : "200 OK");
  t_response->writeHeader("ETag", asset.etag);
  // For the viewer: ask every time, and be told that it did not change, so a new one is seen at once.
  t_response->writeHeader("Cache-Control", asset.cache_control);
  if (unchanged) {
    t_response->endWithoutBody();
    return;
  }
  t_response->writeHeader("Content-Type", asset.content_type);
  t_response->writeHeader("X-Content-Type-Options", "nosniff");
  if (!asset.gzip.empty()) {
    t_response->writeHeader("Vary", "Accept-Encoding");
  }
  if (compressed) {
    t_response->writeHeader("Content-Encoding", "gzip");
  }
  const std::string_view body = compressed ? asset.gzip : asset.body;
  SendBody(t_response, body, std::move(t_shared));
}

}  // namespace

class Server::Impl {
 public:
  Impl(ServerOptions t_options, StaticSite t_site)
      : options_(std::move(t_options)),
        site_(std::move(t_site)),
        mailbox_(options_.feeds),
        is_optional_(options_.feeds),
        watchers_(options_.feeds) {
    for (const auto& [name, feed] : options_.optional_feeds) {
      is_optional_.at(feed) = true;
    }
    if (options_.commands) {
      allowance_.emplace(options_.commands->total_rate_hz);
      // Made and thrown away: a rate that makes no sense must stop the start, not a client.
      static_cast<void>(Allowance(options_.commands->client_rate_hz));
    }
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

  [[nodiscard]] std::size_t Watchers(const std::size_t t_feed) const { return watchers_.at(t_feed); }

  void Beat() { fed_at_ = Clock::now().time_since_epoch().count(); }

  [[nodiscard]] int port() const { return port_; }

  [[nodiscard]] ServerStats stats() const {
    return {.clients = client_count_,
            .frames_overtaken = frames_overtaken_,
            .frames_dropped = frames_dropped_,
            .frames_discarded = frames_discarded_,
            .commands_passed = commands_passed_};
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
    behaviour.drain = [this](Socket* t_socket) { PumpSoon(t_socket); };
    behaviour.message = [this](Socket* t_socket, std::string_view t_bytes, uWS::OpCode t_code) {
      Take(t_socket, t_code == uWS::OpCode::TEXT ? ParseCommand(t_bytes) : CommandFrame{});
    };
    behaviour.close = [this](Socket* t_socket, int /*code*/, std::string_view /*reason*/) {
      clients_.erase(t_socket);
      client_count_ = clients_.size();
      CountWatchers();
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
    Client client;
    client.outbox = Outbox(options_.feeds);
    client.number = ++last_number_;
    t_response->upgrade<Client>(std::move(client), t_request->getHeader("sec-websocket-key"),
                                t_request->getHeader("sec-websocket-protocol"),
                                t_request->getHeader("sec-websocket-extensions"), t_context);
  }

  void Open(Socket* t_socket) {
    const int limit = kUnsentLimitBytes;
    // A refusal costs only the freshness of a slow client, so it is not an error.
    static_cast<void>(setsockopt(DescriptorOf(t_socket), IPPROTO_TCP, TCP_NOTSENT_LOWAT, &limit, sizeof(limit)));
    clients_.insert(t_socket);
    client_count_ = clients_.size();
    if (!options_.commands) {
      t_socket->send(options_.hello, uWS::OpCode::TEXT);
      return;
    }
    // From the connection itself: a header is only what the client says of itself.
    Client& client = *t_socket->getUserData();
    client.may_command = options_.commands->may_command(AddressOf(t_socket));
    client.allowance.emplace(options_.commands->client_rate_hz);
    t_socket->send(client.may_command ? options_.hello : options_.hello_to_strangers, uWS::OpCode::TEXT);
  }

  // Why a frame is not handed on; nothing when it is.
  std::optional<Refusal> WhyNot(Client& t_client, const CommandFrame& t_frame) {
    if (!options_.commands) {
      return Refusal::kCommandsOff;
    }
    if (!t_client.may_command) {
      return Refusal::kAddressNotAllowed;
    }
    if (const auto* const refusal = std::get_if<Refusal>(&t_frame.content)) {
      return *refusal;
    }
    // Before the rates: a stop is taken however much was asked before it, and by whom.
    if (std::holds_alternative<Stop>(std::get<Order>(t_frame.content))) {
      return std::nullopt;
    }
    const auto now = Allowance::Clock::now();
    if (!t_client.allowance->Take(now) || !allowance_->Take(now)) {
      return Refusal::kRateLimited;
    }
    return std::nullopt;
  }

  void Take(Socket* t_socket, const CommandFrame& t_frame) {
    Client& client = *t_socket->getUserData();
    if (client.is_leaving) {
      TakeLastStop(t_socket, t_frame);
      return;
    }
    if (IsAboutWatching(t_frame)) {
      const auto refusal = ChangeWatched(client, t_frame);
      frames_discarded_ += refusal ? 1 : 0;
      client.answers.push_back(EncodeAnswer(t_frame.id, t_frame.command, refusal));
      PumpSoon(t_socket);
    } else if (const auto refusal = WhyNot(client, t_frame)) {
      ++frames_discarded_;
      client.answers.push_back(EncodeAnswer(t_frame.id, t_frame.command, refusal));
      PumpSoon(t_socket);
    } else {
      HandOn(t_socket, t_frame);
    }
    if (client.unanswered + client.answers.size() > kMostUnanswered) {
      // Not at once: a stop may follow in what was read already.
      client.is_leaving = true;
      loop_->defer([this, t_socket] {
        if (clients_.contains(t_socket) && t_socket->getUserData()->is_leaving) {
          t_socket->end(kPolicyViolation, "too many frames without reading the answers");
        }
      });
    }
  }

  // Asked before WhyNot(), so that it needs neither allow_commands nor an address that may
  // command: whoever may see the robot may choose what to see.
  std::optional<Refusal> ChangeWatched(Client& t_client, const CommandFrame& t_frame) {
    if (const auto* const refusal = std::get_if<Refusal>(&t_frame.content)) {
      return *refusal;
    }
    const auto& request = std::get<WatchRequest>(t_frame.content);
    const auto feed = options_.optional_feeds.find(request.topic);
    if (feed == options_.optional_feeds.end()) {
      return Refusal::kOutOfRange;
    }
    if (request.wanted) {
      t_client.watched.insert(feed->second);
    } else {
      t_client.watched.erase(feed->second);
      t_client.outbox.Clear(feed->second);
    }
    CountWatchers();
    return std::nullopt;
  }

  void CountWatchers() {
    for (const auto& [name, feed] : options_.optional_feeds) {
      watchers_.at(feed) = static_cast<std::size_t>(std::ranges::count_if(
          clients_, [feed = feed](Socket* t_socket) { return t_socket->getUserData()->watched.contains(feed); }));
    }
  }

  void HandOn(Socket* t_socket, const CommandFrame& t_frame) {
    Client& client = *t_socket->getUserData();
    ++commands_passed_;
    ++client.unanswered;
    options_.commands->act(
        std::get<Order>(t_frame.content), std::string(t_socket->getRemoteAddressAsText()),
        [this, number = client.number, frame_id = t_frame.id, command = t_frame.command](
            const std::optional<Refusal> t_refusal, const std::string_view t_detail) {
          loop_->defer([this, number, answer = EncodeAnswer(frame_id, command, t_refusal, t_detail)]() mutable {
            Answer(number, std::move(answer));
          });
        });
  }

  // From a client that is being disconnected, a stop and nothing else. One is enough: all
  // that is still to come was read together, and is over before anybody can arm again.
  void TakeLastStop(Socket* t_socket, const CommandFrame& t_frame) {
    Client& client = *t_socket->getUserData();
    const auto* const order = std::get_if<Order>(&t_frame.content);
    if (client.is_stopped || order == nullptr || !std::holds_alternative<Stop>(*order) || WhyNot(client, t_frame)) {
      ++frames_discarded_;
      return;
    }
    client.is_stopped = true;
    HandOn(t_socket, t_frame);
  }

  // The client may have left since it asked.
  void Answer(const std::uint64_t t_number, std::string t_answer) {
    const auto found = std::ranges::find_if(
        clients_, [t_number](Socket* t_socket) { return t_socket->getUserData()->number == t_number; });
    if (found == clients_.end()) {
      return;
    }
    Client& client = *(*found)->getUserData();
    --client.unanswered;
    client.answers.push_back(std::move(t_answer));
    Pump(*found);
  }

  // Not from inside a callback of the socket, see Behaviour().
  void PumpSoon(Socket* t_socket) {
    loop_->defer([this, t_socket] {
      if (clients_.contains(t_socket)) {
        Pump(t_socket);
      }
    });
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
      Client& client = *socket->getUserData();
      for (const Frame& frame : frames) {
        if (is_optional_.at(frame.feed) && !client.watched.contains(frame.feed)) {
          continue;
        }
        if (client.outbox.Put(frame)) {
          ++frames_dropped_;
        }
      }
      Pump(socket);
    }
  }

  // One frame at a time, and only into an empty buffer: what waits longer is replaced in
  // the outbox by something newer. An answer goes before any of them.
  static void Pump(Socket* t_socket) {
    Client& client = *t_socket->getUserData();
    while (t_socket->getBufferedAmount() == 0) {
      if (!client.answers.empty()) {
        t_socket->send(client.answers.front(), uWS::OpCode::TEXT);
        client.answers.pop_front();
        continue;
      }
      const std::optional<Frame> frame = client.outbox.Take();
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
            R"({{"healthy":{},"clients":{},"frames_overtaken":{},"frames_dropped":{},"frames_discarded":{},"commands_passed":{}}})"
            "\n",
            healthy, now.clients, now.frames_overtaken, now.frames_dropped, now.frames_discarded, now.commands_passed));
  }

  void AnswerFile(Response* t_response, uWS::HttpRequest* t_request) const {
    const std::string_view path = t_request->getUrl();
    if (site_.empty() && path == "/") {
      t_response->writeHeader("Content-Type", "text/plain; charset=utf-8")->end(kNotBuiltPage);
      return;
    }
    std::shared_ptr<const Asset> asset = options_.points ? options_.points->Find(path) : nullptr;
    if (!asset) {
      // The site stays as long as the server, so nobody has to hold a file of it.
      asset = std::shared_ptr<const Asset>(std::shared_ptr<const Asset>(), site_.Find(path));
    }
    if (!asset) {
      t_response->writeStatus("404 Not Found")->end("no such file\n");
      return;
    }
    SendAsset(t_response, t_request, std::move(asset));
  }

  ServerOptions options_;
  StaticSite site_;

  std::mutex mailbox_mutex_;
  Outbox mailbox_;
  bool delivery_due_{};

  std::vector<bool> is_optional_;                   // by the number of the feed
  std::vector<std::atomic<std::size_t>> watchers_;  // the same

  std::atomic<Clock::rep> fed_at_;
  std::atomic<std::uint64_t> client_count_;
  std::atomic<std::uint64_t> frames_overtaken_;
  std::atomic<std::uint64_t> frames_dropped_;
  std::atomic<std::uint64_t> frames_discarded_;
  std::atomic<std::uint64_t> commands_passed_;

  // Only the thread of the server touches these, once it runs.
  std::unordered_set<Socket*> clients_;
  std::uint64_t last_number_{};
  std::optional<Allowance> allowance_;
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

std::size_t Server::Watchers(const std::size_t t_feed) const { return impl_->Watchers(t_feed); }

void Server::Beat() { impl_->Beat(); }

int Server::port() const { return impl_->port(); }

ServerStats Server::stats() const { return impl_->stats(); }

}  // namespace hexapod::gateway

/**
 * @file loopback_client.h
 * @brief A client of the server over 127.0.0.1, small enough to misbehave on purpose.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GATEWAY_TEST_LOOPBACK_CLIENT_H_
#define HEXAPOD_GATEWAY_TEST_LOOPBACK_CLIENT_H_

#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace hexapod::gateway::test {

/** @brief A frame that arrived: its opcode, 1 text, 2 binary, 8 close, and its bytes. */
struct Received {
  int opcode{};
  std::string bytes;
};

class LoopbackClient {
 public:
  static constexpr std::string_view kHost = "192.168.1.63:8090";

  explicit LoopbackClient(const int t_port, const int t_receive_buffer = 0)
      : socket_(::socket(AF_INET, SOCK_STREAM, 0)) {
    if (socket_ < 0) {
      throw std::runtime_error("cannot open a socket");
    }
    if (t_receive_buffer > 0) {
      setsockopt(socket_, SOL_SOCKET, SO_RCVBUF, &t_receive_buffer, sizeof(t_receive_buffer));
    }
    const timeval patience{.tv_sec = 5, .tv_usec = 0};
    setsockopt(socket_, SOL_SOCKET, SO_RCVTIMEO, &patience, sizeof(patience));
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<std::uint16_t>(t_port));
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (::connect(socket_, std::bit_cast<const sockaddr*>(&address), sizeof(address)) != 0) {
      ::close(socket_);
      throw std::runtime_error("cannot connect");
    }
  }
  ~LoopbackClient() { ::close(socket_); }
  LoopbackClient(const LoopbackClient&) = delete;
  LoopbackClient& operator=(const LoopbackClient&) = delete;
  LoopbackClient(LoopbackClient&&) = delete;
  LoopbackClient& operator=(LoopbackClient&&) = delete;

  void Send(const std::string_view t_bytes) const { ::send(socket_, t_bytes.data(), t_bytes.size(), MSG_NOSIGNAL); }

  /** @brief Everything up to the empty line that ends the header of an answer. */
  std::string ReadHeader() {
    std::string header;
    while (!header.ends_with("\r\n\r\n")) {
      const auto byte = Read(1);
      if (!byte) {
        break;
      }
      header += *byte;
    }
    return header;
  }

  /** @brief So many bytes, or nothing when the other side closed or fell silent. */
  std::optional<std::string> Read(const std::size_t t_size) const {
    std::string bytes(t_size, '\0');
    std::size_t have = 0;
    while (have < t_size) {
      const ssize_t got = ::recv(socket_, bytes.data() + have, t_size - have, 0);
      if (got <= 0) {
        return std::nullopt;
      }
      have += static_cast<std::size_t>(got);
    }
    return bytes;
  }

  /** @brief Ask for a file, and give back the whole answer. */
  std::string Get(const std::string_view t_path, const std::string_view t_extra = "",
                  const std::string_view t_host = kHost) {
    Send("GET " + std::string(t_path) + " HTTP/1.1\r\nHost: " + std::string(t_host) + "\r\n" + std::string(t_extra) +
         "\r\n");
    std::string answer = ReadHeader();
    constexpr std::string_view kLength = "Content-Length: ";
    if (const auto at = answer.find(kLength); at != std::string::npos) {
      answer += Read(std::stoul(answer.substr(at + kLength.size()))).value_or("");
    }
    return answer;
  }

  /** @brief Ask for the WebSocket; gives back the header of the answer. */
  std::string Upgrade(const std::string_view t_extra = "", const std::string_view t_host = kHost) {
    Send("GET /ws HTTP/1.1\r\nHost: " + std::string(t_host) +
         "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
         "Sec-WebSocket-Version: 13\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n" +
         std::string(t_extra) + "\r\n");
    return ReadHeader();
  }

  /** @brief Whether a read would find something at once. */
  [[nodiscard]] bool Readable() const {
    pollfd descriptor{.fd = socket_, .events = POLLIN, .revents = 0};
    return ::poll(&descriptor, 1, 0) > 0;
  }

  std::optional<Received> ReadFrame() const {
    const auto head = Read(2);
    if (!head) {
      return std::nullopt;
    }
    constexpr int kOpcodeMask = 0x0F;
    std::uint64_t size = static_cast<std::uint8_t>((*head)[1]);
    const std::size_t extra = size == 127 ? 8 : size == 126 ? 2 : 0;
    if (extra > 0) {
      const auto longer = Read(extra);
      if (!longer) {
        return std::nullopt;
      }
      size = 0;
      for (const char byte : *longer) {
        size = size << 8U | static_cast<std::uint8_t>(byte);
      }
    }
    auto bytes = Read(size);
    if (!bytes) {
      return std::nullopt;
    }
    return Received{.opcode = (*head)[0] & kOpcodeMask, .bytes = *std::move(bytes)};
  }

  /** @brief A frame as a client must send it, masked; here with zeros, which change nothing. */
  static std::string Frame(const int t_opcode, const std::string_view t_bytes) {
    std::string frame(1, static_cast<char>(0x80 | t_opcode));
    if (t_bytes.size() < 126) {
      frame += static_cast<char>(0x80U | t_bytes.size());
    } else {
      frame += static_cast<char>(0xFE);
      frame += static_cast<char>(t_bytes.size() >> 8U);
      frame += static_cast<char>(t_bytes.size() & 0xFFU);
    }
    frame.append(4, '\0');
    return frame.append(t_bytes);
  }

  void SendFrame(const int t_opcode, const std::string_view t_bytes) const { Send(Frame(t_opcode, t_bytes)); }

 private:
  int socket_;
};

}  // namespace hexapod::gateway::test

#endif  // HEXAPOD_GATEWAY_TEST_LOOPBACK_CLIENT_H_

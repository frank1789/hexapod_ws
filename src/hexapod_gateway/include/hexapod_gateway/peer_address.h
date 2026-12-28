/**
 * @file peer_address.h
 * @brief Which addresses may command the robot.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GATEWAY_PEER_ADDRESS_H_
#define HEXAPOD_GATEWAY_PEER_ADDRESS_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

namespace hexapod::gateway {

/** @brief An IPv6 address. IPv4 is held as ::ffff:a.b.c.d, which is how a socket of both reports it. */
using AddressBytes = std::array<std::uint8_t, 16>;

/** @brief All addresses that share their first bits. */
struct AddressRange {
  std::string_view name;
  AddressBytes first;
  unsigned bits;
};

/** @brief Bits in front of an IPv4 address inside an IPv6 one. */
inline constexpr unsigned kMappedBits = 96;

/** @brief An IPv4 address as ::ffff:a.b.c.d. */
[[nodiscard]] constexpr AddressBytes Mapped(const std::array<std::uint8_t, 4>& t_address) {
  return {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0xFF, t_address[0], t_address[1], t_address[2], t_address[3]};
}

/**
 * @brief The networks whose clients may command: this machine, private ones, and Tailscale.
 *
 * The ranges of Tailscale are from https://tailscale.com/docs/reference/reserved-ip-addresses,
 * read on 28 December 2026. An internet provider may use 100.64.0.0/10 too (RFC 6598), and
 * then its other customers look the same from here.
 */
// The numbers are the addresses, and the name of each stands beside it.
// NOLINTBEGIN(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)
inline constexpr std::array kCommandRanges{
    AddressRange{.name = "loopback 127.0.0.0/8", .first = Mapped({127, 0, 0, 0}), .bits = kMappedBits + 8},
    AddressRange{.name = "RFC 1918 10.0.0.0/8", .first = Mapped({10, 0, 0, 0}), .bits = kMappedBits + 8},
    AddressRange{.name = "RFC 1918 172.16.0.0/12", .first = Mapped({172, 16, 0, 0}), .bits = kMappedBits + 12},
    AddressRange{.name = "RFC 1918 192.168.0.0/16", .first = Mapped({192, 168, 0, 0}), .bits = kMappedBits + 16},
    AddressRange{.name = "Tailscale 100.64.0.0/10", .first = Mapped({100, 64, 0, 0}), .bits = kMappedBits + 10},
    AddressRange{.name = "loopback ::1/128", .first = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}, .bits = 128},
    AddressRange{.name = "link-local fe80::/10", .first = {0xFE, 0x80}, .bits = 10},
    // Holds that of Tailscale, which is named so that it is not lost if this one ever goes.
    AddressRange{.name = "unique local fc00::/7", .first = {0xFC}, .bits = 7},
    AddressRange{.name = "Tailscale fd7a:115c:a1e0::/48", .first = {0xFD, 0x7A, 0x11, 0x5C, 0xA1, 0xE0}, .bits = 48}};
// NOLINTEND(cppcoreguidelines-avoid-magic-numbers,readability-magic-numbers)

/**
 * @brief Whether a client at this address may command.
 *
 * @param t_address of the other end of the TCP connection, four or sixteen bytes in the order of
 * the network; anything else is refused. Never something the client wrote, such as a header.
 */
[[nodiscard]] bool MayCommand(std::span<const std::uint8_t> t_address);

}  // namespace hexapod::gateway

#endif  // HEXAPOD_GATEWAY_PEER_ADDRESS_H_

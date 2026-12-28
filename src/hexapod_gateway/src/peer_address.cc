/**
 * @file peer_address.cc
 * @brief Which addresses may command the robot.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gateway/peer_address.h"

#include <algorithm>

namespace hexapod::gateway {

namespace {

constexpr std::size_t kIpv4Size = 4;
constexpr unsigned kBitsPerByte = 8;
constexpr unsigned kByteMask = 0xFFU;

bool Within(const AddressBytes& t_address, const AddressRange& t_range) {
  const std::size_t whole = t_range.bits / kBitsPerByte;
  if (!std::ranges::equal(std::span(t_address).first(whole), std::span(t_range.first).first(whole))) {
    return false;
  }
  const unsigned rest = t_range.bits % kBitsPerByte;
  if (rest == 0) {
    return true;
  }
  const unsigned mask = (kByteMask << (kBitsPerByte - rest)) & kByteMask;
  return (t_address.at(whole) & mask) == (t_range.first.at(whole) & mask);
}

}  // namespace

bool MayCommand(const std::span<const std::uint8_t> t_address) {
  AddressBytes address{};
  if (t_address.size() == kIpv4Size) {
    address = Mapped({t_address[0], t_address[1], t_address[2], t_address[3]});
  } else if (t_address.size() == address.size()) {
    std::ranges::copy(t_address, address.begin());
  } else {
    return false;
  }
  return std::ranges::any_of(kCommandRanges,
                             [&address](const AddressRange& t_range) { return Within(address, t_range); });
}

}  // namespace hexapod::gateway

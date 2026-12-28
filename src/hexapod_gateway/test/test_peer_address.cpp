#include <arpa/inet.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "hexapod_gateway/peer_address.h"

namespace hexapod::gateway {
namespace {

// cspell:ignore febf fbff
// The bytes of an address the way a socket gives them.
std::vector<std::uint8_t> Bytes(const std::string& t_text) {
  const bool is_v6 = t_text.find(':') != std::string::npos;
  std::vector<std::uint8_t> bytes(is_v6 ? 16 : 4);
  EXPECT_EQ(inet_pton(is_v6 ? AF_INET6 : AF_INET, t_text.c_str(), bytes.data()), 1) << t_text;
  return bytes;
}

TEST(PeerAddress, BothSidesOfEachBoundaryOfIpv4) {
  for (const std::string address :
       {"127.0.0.0", "127.0.0.1", "127.255.255.255", "10.0.0.0", "10.255.255.255", "172.16.0.0", "172.31.255.255",
        "192.168.0.0", "192.168.255.255", "100.64.0.0", "100.127.255.255"}) {
    EXPECT_TRUE(MayCommand(Bytes(address))) << address;
    EXPECT_TRUE(MayCommand(Bytes("::ffff:" + address))) << "mapped " << address;
  }
  for (const std::string address :
       {"126.255.255.255", "128.0.0.0", "9.255.255.255", "11.0.0.0", "172.15.255.255", "172.32.0.0", "192.167.255.255",
        "192.169.0.0", "100.63.255.255", "100.128.0.0", "0.0.0.0", "169.254.1.1", "8.8.8.8", "255.255.255.255"}) {
    EXPECT_FALSE(MayCommand(Bytes(address))) << address;
    EXPECT_FALSE(MayCommand(Bytes("::ffff:" + address))) << "mapped " << address;
  }
}

TEST(PeerAddress, BothSidesOfEachBoundaryOfIpv6) {
  for (const std::string address : {"::1", "fe80::", "fe80::1", "febf:ffff:ffff:ffff:ffff:ffff:ffff:ffff",
                                    "fc00::", "fdff:ffff:ffff:ffff:ffff:ffff:ffff:ffff",
                                    "fd7a:115c:a1e0::", "fd7a:115c:a1e0:ffff:ffff:ffff:ffff:ffff"}) {
    EXPECT_TRUE(MayCommand(Bytes(address))) << address;
  }
  for (const std::string address :
       {"::", "::2", "fe7f:ffff::1", "fec0::", "fbff:ffff::1", "fe00::", "2001:db8::1", "2606:4700::1111", "ff02::1",
        "::10.0.0.1", "64:ff9b::10.0.0.1", "::fffe:10.0.0.1"}) {
    EXPECT_FALSE(MayCommand(Bytes(address))) << address;
  }
}

// It lies inside fc00::/7, so the test above would pass without it.
TEST(PeerAddress, TheTableNamesBothRangesOfTailscale) {
  EXPECT_EQ(std::ranges::count_if(kCommandRanges,
                                  [](const AddressRange& t_range) { return t_range.name.starts_with("Tailscale"); }),
            2);
}

TEST(PeerAddress, WhatIsNoAddressMayNotCommand) {
  EXPECT_FALSE(MayCommand({}));
  EXPECT_FALSE(MayCommand(std::vector<std::uint8_t>{127}));
  EXPECT_FALSE(MayCommand(std::vector<std::uint8_t>(17, 0)));
}

}  // namespace
}  // namespace hexapod::gateway

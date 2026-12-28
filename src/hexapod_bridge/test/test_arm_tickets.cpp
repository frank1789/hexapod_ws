/**
 * @file test_arm_tickets.cpp
 * @brief Tests for the tickets that a request to arm over the network carries.
 *
 * SPDX-License-Identifier: MIT
 *
 * Time is passed in, so nothing is waited for.
 */

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <stdexcept>

#include "hexapod_bridge/arm_tickets.h"

namespace {

using hexapod::bridge::ArmTickets;
using std::chrono::milliseconds;

const ArmTickets::TimePoint kStart{std::chrono::hours{1}};
constexpr milliseconds kWindow{1000};
constexpr milliseconds kHalf{500};
constexpr milliseconds kInstant{1};
constexpr std::uint64_t kSeed{7};

TEST(ArmTickets, RefusesAWindowThatIsNotPositive) {
  EXPECT_THROW((ArmTickets{milliseconds{0}, kSeed}), std::invalid_argument);
  EXPECT_THROW((ArmTickets{milliseconds{-1}, kSeed}), std::invalid_argument);
}

TEST(ArmTickets, AcceptsNothingBeforeOneWasIssued) {
  const ArmTickets tickets{kWindow, kSeed};
  EXPECT_FALSE(tickets.Accepts(ArmTickets::kNone, kStart));
  EXPECT_FALSE(tickets.Accepts(1, kStart));
}

TEST(ArmTickets, KeepsATicketForHalfTheWindowAndAcceptsItForAllOfIt) {
  ArmTickets tickets{kWindow, kSeed};
  const auto first = tickets.Current(kStart);
  EXPECT_NE(first, ArmTickets::kNone);
  EXPECT_EQ(tickets.Current(kStart + kHalf - kInstant), first);
  const auto second = tickets.Current(kStart + kHalf);
  EXPECT_NE(second, first);
  EXPECT_TRUE(tickets.Accepts(second, kStart + kHalf));
  EXPECT_TRUE(tickets.Accepts(first, kStart + kWindow - kInstant));
  EXPECT_FALSE(tickets.Accepts(first, kStart + kWindow));
}

TEST(ArmTickets, OneThatWasNotReplacedEndsAllTheSame) {
  ArmTickets tickets{kWindow, kSeed};
  const auto ticket = tickets.Current(kStart);
  EXPECT_FALSE(tickets.Accepts(ticket, kStart + kWindow));
}

TEST(ArmTickets, RevokingEndsTheOneBeforeToo) {
  ArmTickets tickets{kWindow, kSeed};
  const auto first = tickets.Current(kStart);
  const auto second = tickets.Current(kStart + kHalf);
  tickets.RevokeAll();
  EXPECT_FALSE(tickets.Accepts(first, kStart + kHalf));
  EXPECT_FALSE(tickets.Accepts(second, kStart + kHalf));
  const auto third = tickets.Current(kStart + kHalf);
  EXPECT_NE(third, second);
  EXPECT_TRUE(tickets.Accepts(third, kStart + kHalf));
}

TEST(ArmTickets, AnotherStartIssuesOthers) {
  ArmTickets before{kWindow, kSeed};
  ArmTickets after{kWindow, kSeed + 1};
  const auto old = before.Current(kStart);
  after.Current(kStart);
  EXPECT_FALSE(after.Accepts(old, kStart));
}

}  // namespace

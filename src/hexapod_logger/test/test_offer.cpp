#include <gtest/gtest.h>

#include <string>

#include "hexapod_logger/offer.h"

namespace hexapod::logger {
namespace {

struct Case {
  bool offered;
  bool asked;
  bool fits;
};

// The two that ask, one by one: more than was asked for fits, less does not.
constexpr Case kCases[]{{false, false, true}, {false, true, false}, {true, false, true}, {true, true, true}};

TEST(FindMismatch, ReliabilityAndDurability) {
  for (const Case& reliable : kCases) {
    for (const Case& kept : kCases) {
      const auto found =
          FindMismatch({"a/msg/A", reliable.offered, kept.offered}, {"a/msg/A", reliable.asked, kept.asked});
      SCOPED_TRACE(testing::Message() << "reliable " << reliable.offered << " for " << reliable.asked << ", kept "
                                      << kept.offered << " for " << kept.asked);
      ASSERT_EQ(found.has_value(), !reliable.fits || !kept.fits);
      if (found) {
        EXPECT_EQ(found->offered, reliable.fits ? "volatile" : "best effort");
        EXPECT_EQ(found->asked, reliable.fits ? "transient local" : "reliable");
      }
    }
  }
}

TEST(FindMismatch, AnotherTypeNeverFits) {
  const auto found = FindMismatch({"a/msg/A", true, true}, {"a/msg/B", false, false});
  ASSERT_TRUE(found);
  EXPECT_EQ(found->offered, "a/msg/A");
  EXPECT_EQ(found->asked, "a/msg/B");
}

}  // namespace
}  // namespace hexapod::logger

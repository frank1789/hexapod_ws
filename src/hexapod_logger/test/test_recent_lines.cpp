#include <gtest/gtest.h>

#include <stdexcept>
#include <string>

#include "hexapod_logger/recent_lines.h"

namespace hexapod::logger {
namespace {

TEST(RecentLines, KeepsTheNewestUnderTheirNumbers) {
  RecentLines lines(3);
  EXPECT_EQ(lines.first(), 0U);
  for (int i = 0; i < 5; ++i) {
    lines.Add({.source = "n", .text = std::to_string(i), .at = {}});
  }
  ASSERT_EQ(lines.lines().size(), 3U);
  EXPECT_EQ(lines.first(), 2U);
  EXPECT_EQ(lines.next(), 5U);
  EXPECT_EQ(lines.lines().front().text, "2");
}

TEST(RecentLines, CutsALongTextBetweenTwoCharacters) {
  RecentLines lines(1);
  // Two bytes each, and the limit falls into the middle of one.
  std::string text = "x";
  while (text.size() < 1000) {
    text += "\xc3\xa8";
  }
  lines.Add({.source = "n", .text = text, .at = {}});
  const std::string& cut = lines.lines().front().text;
  EXPECT_TRUE(cut.ends_with("\xc3\xa8..."));
  EXPECT_LE(cut.size(), RecentLines::kLongestText + 3);
}

TEST(RecentLines, NeedsRoomForOne) { EXPECT_THROW(RecentLines(0), std::invalid_argument); }

}  // namespace
}  // namespace hexapod::logger

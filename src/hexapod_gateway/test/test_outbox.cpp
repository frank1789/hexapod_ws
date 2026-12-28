#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>

#include "hexapod_gateway/outbox.h"

namespace hexapod::gateway {
namespace {

Frame Make(const std::size_t t_feed, const std::string& t_bytes) {
  return {.feed = t_feed, .bytes = std::make_shared<const std::string>(t_bytes), .binary = false};
}

TEST(Outbox, GivesNothingWhenEmpty) {
  Outbox outbox(2);
  EXPECT_FALSE(outbox.Take());
  EXPECT_FALSE(Outbox(0).Take());
}

TEST(Outbox, KeepsOnlyTheNewestOfAFeedAndSaysSo) {
  Outbox outbox(1);
  EXPECT_FALSE(outbox.Put(Make(0, "old")));
  EXPECT_TRUE(outbox.Put(Make(0, "new")));
  const auto frame = outbox.Take();
  ASSERT_TRUE(frame);
  EXPECT_EQ(*frame->bytes, "new");
  EXPECT_FALSE(outbox.Take());
  EXPECT_FALSE(outbox.Put(Make(0, "next"))) << "a frame that was taken is not a dropped one";
}

TEST(Outbox, OneFeedDoesNotReplaceAnother) {
  Outbox outbox(2);
  EXPECT_FALSE(outbox.Put(Make(0, "a")));
  EXPECT_FALSE(outbox.Put(Make(1, "b")));
  EXPECT_EQ(*outbox.Take()->bytes, "a");
  EXPECT_EQ(*outbox.Take()->bytes, "b");
}

TEST(Outbox, ABusyFeedDoesNotStarveTheOthers) {
  Outbox outbox(2);
  outbox.Put(Make(0, "busy"));
  outbox.Put(Make(1, "quiet"));
  EXPECT_EQ(outbox.Take()->feed, 0U);
  outbox.Put(Make(0, "busy again"));
  EXPECT_EQ(outbox.Take()->feed, 1U);
}

TEST(Outbox, ForgetsWhatWaitsOfOneFeed) {
  Outbox outbox(2);
  outbox.Put(Make(0, "a"));
  outbox.Put(Make(1, "b"));
  outbox.Clear(0);
  outbox.Clear(0);
  EXPECT_EQ(outbox.Take()->feed, 1U);
  EXPECT_FALSE(outbox.Take());
}

TEST(Outbox, RefusesAFeedThatDoesNotExist) {
  Outbox outbox(2);
  EXPECT_THROW(outbox.Clear(2), std::out_of_range);
  EXPECT_THROW(outbox.Put(Make(2, "x")), std::out_of_range);
}

}  // namespace
}  // namespace hexapod::gateway

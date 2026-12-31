#include <gtest/gtest.h>

#include <chrono>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

#include "hexapod_logger/topic_watch.h"
#include "moment.h"

namespace hexapod::logger {
namespace {

using namespace std::chrono_literals;

SteadyTime At(const std::chrono::milliseconds t_time) { return test::After(t_time).steady; }

// Every 100 ms from t_from, so many times.
void Beat(TopicWatch& t_watch, TopicWatch::Topic& t_topic, const std::chrono::milliseconds t_from, const int t_times) {
  for (int i = 0; i < t_times; ++i) {
    static_cast<void>(t_watch.Mark(t_topic, 50, At(t_from + (i * 100ms))));
  }
}

TEST(TopicWatch, SaysOnceThatATopicFellSilentAndHowLongItWasGone) {
  TopicWatch watch(2s, {});
  auto& topic = watch.Add("/gait/state", At(0ms));
  Beat(watch, topic, 0ms, 11);  // the last at 1 s
  EXPECT_TRUE(watch.Check(At(2900ms)).empty());
  const auto silent = watch.Check(At(3s));
  ASSERT_EQ(silent.size(), 1U);
  EXPECT_EQ(silent[0].what, "topic_silent");
  EXPECT_EQ(silent[0].level, Level::kWarn);
  EXPECT_EQ(silent[0].data["topic"], "/gait/state");
  EXPECT_EQ(silent[0].data["seconds"], 2.0);
  EXPECT_TRUE(watch.Check(At(60s)).empty()) << "once";

  const auto back = watch.Mark(topic, 50, At(61s));
  ASSERT_TRUE(back);
  EXPECT_EQ(back->what, "topic_back");
  EXPECT_EQ(back->data["seconds"], 60.0);
  EXPECT_FALSE(watch.Mark(topic, 50, At(61100ms)));
}

TEST(TopicWatch, ATopicWithoutABeatIsNeverMissed) {
  TopicWatch watch(2s, {"/joypad/button"});
  auto& once = watch.Add("/robot_description", At(0ms));
  auto& slow = watch.Add("/slow", At(0ms));
  auto& held = watch.Add("/joypad/button", At(0ms));
  watch.Add("/never", At(0ms));
  static_cast<void>(watch.Mark(once, 50, At(0ms)));
  for (int i = 0; i < 20; ++i) {
    static_cast<void>(watch.Mark(slow, 50, At(i * 3000ms)));
  }
  Beat(watch, held, 0ms, 50);
  EXPECT_TRUE(watch.Check(At(3h)).empty());
}

// Once a second is so slow that one lost message reaches the two seconds of silence.
TEST(TopicWatch, OneLostMessageOfTheGaitDefaultsIsNoSilence) {
  const std::string topic{"/gait/defaults"};
  const auto fell_silent = [&topic](TopicWatch t_watch) {
    auto& defaults = t_watch.Add(topic, At(0ms));
    for (int i = 0; i < 8; ++i) {
      static_cast<void>(t_watch.Mark(defaults, 50, At(i * 1000ms)));
    }
    return !t_watch.Check(At(9s)).empty();
  };
  EXPECT_TRUE(fell_silent(TopicWatch(2s, {})));
  EXPECT_FALSE(fell_silent(TopicWatch(2s, {topic})));

  std::ifstream file(CONFIGURATION);
  std::ostringstream text;
  text << file.rdbuf();
  EXPECT_NE(text.str().find("- \"" + topic + "\""), std::string::npos) << "it is among the irregular_topics";
}

TEST(TopicWatch, CountsWhatCameAndTheLongestPause) {
  TopicWatch watch(2s, {});
  auto& topic = watch.Add("/a", At(0ms));
  watch.Add("/b", At(0ms));
  Beat(watch, topic, 0ms, 50);  // the last at 4.9 s
  Beat(watch, topic, 6s, 40);   // the last at 9.9 s
  auto rates = watch.TakeRates(At(10s));
  ASSERT_EQ(rates.size(), 2U);
  EXPECT_DOUBLE_EQ(rates[0].hz, 9.0);
  EXPECT_NEAR(rates[0].longest_gap_s, 1.1, 1e-9);
  EXPECT_NEAR(rates[0].age_s.value(), 0.1, 1e-9);
  EXPECT_NEAR(rates[0].kilobytes_s, 0.45, 1e-9);
  EXPECT_EQ(rates[1].hz, 0.0);
  EXPECT_FALSE(rates[1].age_s) << "never heard is no age";

  rates = watch.TakeRates(At(20s));
  EXPECT_EQ(rates[0].hz, 0.0) << "from the beginning again";
  EXPECT_NEAR(rates[0].longest_gap_s, 10.1, 1e-9) << "a pause that has not ended counts";
}

TEST(TopicWatch, ATopicFoundLateIsCountedFromThenOn) {
  TopicWatch watch(2s, {});
  static_cast<void>(watch.TakeRates(At(0s)));
  auto& topic = watch.Add("/late", At(9s));
  Beat(watch, topic, 9s, 10);
  EXPECT_NEAR(watch.TakeRates(At(10s))[0].hz, 10.0, 1e-9);
}

TEST(TopicWatch, AForgottenTopicIsGone) {
  TopicWatch watch(2s, {});
  Beat(watch, watch.Add("/a", At(0ms)), 0ms, 20);
  watch.Remove("/a");
  EXPECT_TRUE(watch.Check(At(1h)).empty());
  EXPECT_TRUE(watch.TakeRates(At(1h)).empty());
}

TEST(TopicWatch, ANumberThatWasLeftOutIsAMessageMissed) {
  TopicWatch watch(2s, {});
  auto& topic = watch.Add("/gait/state", At(0ms));
  const TopicWatch::PublisherId one{1};
  const TopicWatch::PublisherId other{2};
  // Whoever joins late has missed nothing, and each publisher counts for itself.
  TopicWatch::Number(topic, one, 100);
  TopicWatch::Number(topic, other, 7);
  TopicWatch::Number(topic, one, 101);
  TopicWatch::Number(topic, other, 8);
  EXPECT_EQ(watch.TakeRates(At(1s))[0].missed, 0U);
  TopicWatch::Number(topic, one, 105);
  TopicWatch::Number(topic, other, 10);
  EXPECT_EQ(watch.TakeRates(At(2s))[0].missed, 4U);
  EXPECT_EQ(watch.TakeRates(At(3s))[0].missed, 0U) << "each is told once";
}

TEST(TopicWatch, SaysOnceThatATopicSomebodyOffersWasNeverHeard) {
  TopicWatch watch(2s, {});
  auto& topic = watch.Add("/gait/state", At(0ms));
  EXPECT_FALSE(watch.Expect(topic, false, At(10s))) << "nobody offers it";
  EXPECT_FALSE(watch.Expect(topic, true, At(20s)));
  EXPECT_FALSE(watch.Expect(topic, true, At(25s)));
  const auto unheard = watch.Expect(topic, true, At(26s));
  ASSERT_TRUE(unheard);
  EXPECT_EQ(unheard->what, "topic_never_heard");
  EXPECT_EQ(unheard->level, Level::kWarn);
  EXPECT_FALSE(watch.Expect(topic, true, At(60s))) << "once";

  auto& heard = watch.Add("/motion_enabled", At(0ms));
  static_cast<void>(watch.Mark(heard, 0, At(1s)));
  EXPECT_FALSE(watch.Expect(heard, true, At(2s)));
  EXPECT_FALSE(watch.Expect(heard, true, At(60s))) << "that it fell silent is another event";
}

TEST(TopicWatch, SaysWhyATopicIsNeverHeardWhereThatIsUsual) {
  TopicWatch watch(2s, {});
  auto& topic = watch.Add("/joypad/state", At(0ms));
  EXPECT_FALSE(watch.Expect(topic, true, At(0s), "the joypad is off"));
  const auto unheard = watch.Expect(topic, true, At(6s), "the joypad is off");
  ASSERT_TRUE(unheard);
  EXPECT_EQ(unheard->level, Level::kInfo) << "an alarm at every start teaches to overlook the others";
  EXPECT_EQ(unheard->text, "/joypad/state: somebody offers it for 6 s and nothing was ever heard: the joypad is off");
}

TEST(TopicWatch, NeedsALimit) { EXPECT_THROW(TopicWatch(0s, {}), std::invalid_argument); }

}  // namespace
}  // namespace hexapod::logger

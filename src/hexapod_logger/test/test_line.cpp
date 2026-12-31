#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>

#include "hexapod_logger/line.h"
#include "moment.h"

namespace hexapod::logger {
namespace {

using namespace std::chrono_literals;

using namespace std::chrono_literals;
using test::After;

// One of each kind. tools/robot_log/robot_log.py is tested with the same file, so a field that is
// renamed here fails there too.
TEST(Line, EachKindIsTheRecordedOne) {
  std::ifstream file(FIXTURES "/each_kind.jsonl");
  std::ostringstream recorded;
  recorded << file.rdbuf();

  std::string written = EncodeFileHeader("2026-12-30T14:02:00.000Z", 3, After(0ms).wall) + "\n";
  written += EncodeSaid({.level = Level::kWarn,
                         .node = "hexapod_bridge",
                         .text = "ARMED: the poses move the robot, from: walk",
                         .file = "/ws/src/hexapod_bridge/src/bridge_node.cc",
                         .line = 516,
                         .stamp = After(990ms).wall},
                        After(1s).wall) +
             "\n";
  written += EncodeEvent({.level = Level::kWarn,
                          .what = "stopped",
                          .source = "motion",
                          .text = "the robot stopped: STOP (playstation) was pressed",
                          .data = {{"why", "STOP (playstation) was pressed"}},
                          .at = After(1900ms).wall},
                         After(2s).wall) +
             "\n";
  written += EncodeData("/joint_command", {{"deg", {{"L_coxaA", 90.5}}}, {"messages", 5}}, After(2990ms).wall,
                        After(3s).wall) +
             "\n";
  written += EncodeRates({{.topic = "/gait/state", .hz = 49.96, .longest_gap_s = 0.031, .age_s = 0.012},
                          {.topic = "/robot_description"}},
                         10.0, {{"armed", nullptr}}, After(4s).wall) +
             "\n";
  EXPECT_EQ(written, recorded.str());
}

TEST(Line, TheTimeIsUtcWithMilliseconds) {
  EXPECT_EQ(FormatUtc(After(1234ms).wall), "2026-12-30T14:02:01.234Z");
  EXPECT_EQ(FormatUtc(After(1234ms).wall + 999us), "2026-12-30T14:02:01.234Z") << "never rounded into the future";
}

// A node may say anything, and one line has to stay one line that can be read back.
TEST(Line, WhateverANodeSaysStaysOneLineOfJson) {
  const std::string bad = std::string{"a\nb\"c\\ "} + '\xff' + std::string(1, '\0') + "d";
  const std::string line = EncodeSaid({.node = "n", .text = bad, .file = "", .stamp = After(0s).wall}, After(0s).wall);
  EXPECT_EQ(line.find('\n'), std::string::npos);
  EXPECT_TRUE(Json::parse(line)["text"].get<std::string>().starts_with("a\nb\"c\\ "));
}

TEST(Line, ALongTextIsCut) {
  const Json line =
      Json::parse(EncodeSaid({.node = "n", .text = std::string(100000, 'x'), .file = "", .stamp = {}}, {}));
  EXPECT_LT(line["text"].get<std::string>().size(), 5000U);
}

TEST(Line, ANumberThatIsNoneIsNull) {
  const std::string line = EncodeData("/x", {{"v", Rounded(std::numeric_limits<double>::quiet_NaN(), 2)}}, {}, {});
  EXPECT_TRUE(Json::parse(line)["data"]["v"].is_null());
  EXPECT_FALSE(Json::parse(line).contains("stamp")) << "none is made up for a message without";
}

TEST(Line, RoundsWithoutMinusZero) {
  EXPECT_EQ(Json(Rounded(-0.0001, 2)).dump(), "0.0");
  EXPECT_DOUBLE_EQ(Rounded(1.006, 2), 1.01);
}

TEST(Line, LevelsAreThoseOfRos) {
  for (const auto& [number, name] : {std::pair{0, "debug"},
                                     {10, "debug"},
                                     {20, "info"},
                                     {30, "warn"},
                                     {35, "warn"},
                                     {40, "error"},
                                     {50, "fatal"},
                                     {255, "fatal"}}) {
    EXPECT_EQ(NameOf(LevelOf(static_cast<std::uint8_t>(number))), name) << number;
  }
}

// A message waits in its queue until it is fetched, and the pauses are worked out from this.
TEST(Line, AMessageCameWhenItsStampSaysWithinTheLastFetchAndThisOne) {
  const Moment now = test::After(10s);
  const SteadyTime last_fetch = test::After(9900ms).steady;
  const Moment at = ArrivedAt(test::After(9960ms).wall, last_fetch, now);
  EXPECT_EQ(at.steady, test::After(9960ms).steady);
  EXPECT_EQ(at.wall, test::After(9960ms).wall);
  // The clock of the stamp was set in between: an hour back, an hour ahead, and no stamp at all.
  EXPECT_EQ(ArrivedAt(now.wall - 1h, last_fetch, now).steady, last_fetch);
  EXPECT_EQ(ArrivedAt(now.wall + 1h, last_fetch, now).steady, now.steady);
  EXPECT_EQ(ArrivedAt(WallTime{}, last_fetch, now).steady, last_fetch);
}

TEST(Line, TheRatesNameMissedMessagesOnlyWhenThereAreAny) {
  const auto rates = Json::parse(EncodeRates({{.topic = "/whole"}, {.topic = "/holes", .missed = 3}}, 10.0,
                                             Json::object(), test::After(0ms).wall));
  EXPECT_FALSE(rates["topics"]["/whole"].contains("missed"));
  EXPECT_EQ(rates["topics"]["/holes"]["missed"], 3);
}

}  // namespace
}  // namespace hexapod::logger

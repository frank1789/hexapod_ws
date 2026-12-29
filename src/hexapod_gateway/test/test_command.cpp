#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "fixture.h"
#include "hexapod_gait/gait_engine.h"
#include "hexapod_gait/gait_table.h"
#include "hexapod_gait/step_limits.h"
#include "hexapod_gateway/command.h"

namespace hexapod::gateway {
namespace {

using gait::GaitEngine;
using test::FixtureLines;

// Why a frame is refused, or nothing when it is an order.
std::optional<Refusal> Why(const std::string& t_bytes) {
  const CommandFrame frame = ParseCommand(t_bytes);
  const auto* const refusal = std::get_if<Refusal>(&frame.content);
  return refusal == nullptr ? std::nullopt : std::optional(*refusal);
}

template <typename Kind>
Kind OrderIn(const std::string& t_bytes) {
  const CommandFrame frame = ParseCommand(t_bytes);
  return std::get<Kind>(std::get<Order>(frame.content));
}

std::string WithSpeed(const double t_speed) {
  return R"({"type":"gait_settings","id":1,"speed":)" + std::to_string(t_speed) + "}";
}

TEST(Command, TheRecordedOnesAreRead) {
  const auto lines = FixtureLines("commands.jsonl");
  ASSERT_EQ(lines.size(), 8U);
  for (std::size_t line = 0; line < lines.size(); ++line) {
    EXPECT_EQ(ParseCommand(lines[line]).id, static_cast<std::int64_t>(line) + 1) << lines[line];
  }
  EXPECT_NO_THROW(OrderIn<Stop>(lines[0]));
  EXPECT_EQ(OrderIn<Arm>(lines[1]).ticket, 13'835'058'055'282'163'713U) << "to the last digit";
  EXPECT_EQ(OrderIn<GaitChange>(lines[2]).gait, "wave");
  EXPECT_EQ(OrderIn<GaitChange>(lines[2]).speed, 0.0) << "left as it is";
  EXPECT_EQ(OrderIn<GaitChange>(lines[3]).gait, "") << "left as it is";
  EXPECT_EQ(OrderIn<GaitChange>(lines[3]).speed, 0.5);
  EXPECT_EQ(OrderIn<GaitChange>(lines[4]).gait, "tripod");
  EXPECT_EQ(OrderIn<GaitChange>(lines[4]).speed, 2.0);
  EXPECT_EQ(OrderIn<ServoSpeed>(lines[5]).interval_ms, 200U);
  EXPECT_EQ(Why(lines[6]), Refusal::kNotImplemented);
  EXPECT_EQ(ParseCommand(lines[6]).command, "goal");
  EXPECT_EQ(OrderIn<GaitChange>(lines[4]).step_length, 0.0) << "left as it is";
  EXPECT_EQ(OrderIn<GaitChange>(lines[4]).step_height, 0.0) << "left as it is";
  EXPECT_EQ(OrderIn<GaitChange>(lines[7]).step_length, 0.08);
  EXPECT_EQ(OrderIn<GaitChange>(lines[7]).step_height, 0.04);
  EXPECT_EQ(OrderIn<GaitChange>(lines[7]).gait, "") << "left as it is";
  EXPECT_EQ(OrderIn<GaitChange>(lines[7]).speed, 0.0) << "left as it is";
}

TEST(Command, TheRecordedAnswersAreWritten) {
  const std::vector<std::string> answers{
      EncodeAnswer(1, "stop", std::nullopt, "stopped"),
      EncodeAnswer(2, "arm", std::nullopt, "armed"),
      EncodeAnswer(3, "gait_settings", std::nullopt),
      EncodeAnswer(6, "servo_speed", std::nullopt),
      EncodeAnswer(std::nullopt, "", Refusal::kMalformed),
      EncodeAnswer(8, "", Refusal::kUnknownCommand),
      EncodeAnswer(7, "goal", Refusal::kNotImplemented),
      EncodeAnswer(4, "gait_settings", Refusal::kOutOfRange),
      EncodeAnswer(2, "arm", Refusal::kCommandsOff),
      EncodeAnswer(2, "arm", Refusal::kAddressNotAllowed),
      EncodeAnswer(3, "gait_settings", Refusal::kRateLimited),
      EncodeAnswer(6, "servo_speed", Refusal::kRobotUnreachable, "no hexapod_servomotor on the ROS graph"),
      EncodeAnswer(1, "stop", Refusal::kNoAnswer, "sent, but the bridge did not confirm it"),
      EncodeAnswer(2, "arm", Refusal::kRobotRefused, "no valid pose is arriving"),
      EncodeAnswer(2, "arm", Refusal::kStopped, "a stop came first, arm again to move"),
      EncodeAnswer(1, "watch", std::nullopt),
      EncodeAnswer(2, "unwatch", std::nullopt),
      EncodeAnswer(3, "watch", Refusal::kOutOfRange),
      EncodeAnswer(8, "gait_settings", Refusal::kOutOfRange, "the robot takes a step_length from 0.02 to 0.1 m")};
  EXPECT_EQ(answers, FixtureLines("answers.jsonl"));
}

TEST(Command, TheRecordedWatchesAreReadAndAreNoOrders) {
  const auto lines = FixtureLines("watch.jsonl");
  ASSERT_EQ(lines.size(), 3U);
  const auto expect = [&lines](const std::size_t t_line, const std::string& t_topic, const bool t_wanted) {
    const CommandFrame frame = ParseCommand(lines[t_line]);
    EXPECT_EQ(frame.id, static_cast<std::int64_t>(t_line) + 1);
    EXPECT_TRUE(IsAboutWatching(frame));
    EXPECT_FALSE(std::holds_alternative<Order>(frame.content)) << "the robot must never hear of it";
    const auto* const request = std::get_if<WatchRequest>(&frame.content);
    ASSERT_NE(request, nullptr) << lines[t_line];
    EXPECT_EQ(request->topic, t_topic);
    EXPECT_EQ(request->wanted, t_wanted);
  };
  expect(0, "depth", true);
  expect(1, "depth", false);
  expect(2, "infrared", true);
  for (const std::string& line : FixtureLines("commands.jsonl")) {
    EXPECT_FALSE(IsAboutWatching(ParseCommand(line))) << line;
  }
}

TEST(Command, AWatchNamesOneTopicAndNothingElse) {
  for (const std::string bytes :
       {R"({"type":"watch","id":1})", R"({"type":"watch","topic":"depth"})", R"({"type":"watch","id":1,"topic":2})",
        R"({"type":"unwatch","id":1,"topic":["depth"]})", R"({"type":"unwatch","id":1,"topic":null})",
        R"({"type":"watch","id":1,"topic":"depth","rate_hz":30})"}) {
    EXPECT_EQ(Why(bytes), Refusal::kMalformed) << bytes;
    EXPECT_TRUE(IsAboutWatching(ParseCommand(bytes))) << bytes;
  }
}

// An old viewer shows the types of the hello as what it can command.
TEST(Command, WatchingIsNotOfferedAsACommandOfTheRobot) {
  EXPECT_EQ(CommandsOffered().dump().find("watch"), std::string::npos);
}

TEST(Command, WhatIsNotAProperFrameIsMalformed) {
  for (const std::string bytes : {"",
                                  "garbage",
                                  "null",
                                  "[]",
                                  "7",
                                  R"("arm")",
                                  "{}",
                                  R"({"id":1})",
                                  R"({"type":"arm","ticket":"7"})",
                                  R"({"type":5,"id":1})",
                                  R"({"type":null,"id":1})",
                                  R"({"type":["arm"],"id":1})",
                                  R"({"type":"arm","id":"1","ticket":"7"})",
                                  R"({"type":"arm","id":-1,"ticket":"7"})",
                                  R"({"type":"arm","id":1.5,"ticket":"7"})",
                                  R"({"type":"arm","id":9007199254740992,"ticket":"7"})",
                                  R"({"type":"arm","id":1,"ticket":"7")",
                                  R"({"type":"arm","id":1,"ticket":"7"}{})",
                                  R"({"type":"arm","id":1})",
                                  R"({"type":"arm","id":1,"ticket":"7","force":true})",
                                  R"({"topic":"/joint_command","data":{"position":[0.0]}})",
                                  "{\"type\":\"arm\",\"id\":1,\"ticket\":\"7\",\"\xFF\":1}"}) {
    EXPECT_EQ(Why(bytes), Refusal::kMalformed) << bytes;
  }
}

TEST(Command, OnlyTheListExists) {
  for (const std::string type :
       {"joint_command", "motion_enabled", "disarm", "ARM", "arm ", "", "/hexapod_bridge/arm"}) {
    const std::string bytes = R"({"type":")" + type + R"(","id":1})";
    EXPECT_EQ(Why(bytes), Refusal::kUnknownCommand) << type;
    EXPECT_EQ(ParseCommand(bytes).command, "") << "the words of a client are not repeated";
  }
}

// Its value is for the bridge to judge, its form is not.
TEST(Command, ATicketIsAWholeNumberOf64BitsWrittenAsText) {
  const auto why = [](const std::string& t_ticket) {
    return Why(R"({"type":"arm","id":1,"ticket":)" + t_ticket + "}");
  };
  for (const std::string good : {R"("7")", R"("0")", R"("18446744073709551615")"}) {
    EXPECT_EQ(why(good), std::nullopt) << good;
  }
  EXPECT_EQ(OrderIn<Arm>(R"({"type":"arm","id":1,"ticket":"18446744073709551615"})").ticket,
            std::numeric_limits<std::uint64_t>::max());
  for (const std::string bad :
       {"7", "null", "[]", "{}", "true", R"("")", R"(" 7")", R"("7 ")", R"("+7")", R"("-7")", R"("7.0")", R"("0x7")",
        R"("1e3")", R"("newest")", R"("7\u0000")", R"("18446744073709551616")", R"("000000000000000000007")"}) {
    EXPECT_EQ(why(bad), Refusal::kMalformed) << bad;
  }
}

// The one frame that is carried out with a mistake in it: whoever sent it wants stillness.
TEST(Command, AStopNeedsNothingButItsName) {
  for (const std::string bytes :
       {R"({"type":"stop"})", R"({"type":"stop","id":"x"})", R"({"type":"stop","id":3,"why":1})"}) {
    EXPECT_EQ(Why(bytes), std::nullopt) << bytes;
  }
  EXPECT_EQ(Why(R"({"type":"stop")"), Refusal::kMalformed) << "half a frame says nothing";
}

// Against the package that walks, not against a copy of its numbers.
TEST(Command, TheBoundsOfTheWalkAreThoseOfTheGaitNode) {
  for (const auto& gait : gait::kGaits) {
    EXPECT_EQ(OrderIn<GaitChange>(R"({"type":"gait_settings","id":1,"gait":")" + std::string(gait.name) + "\"}").gait,
              gait.name);
  }
  EXPECT_EQ(Why(WithSpeed(GaitEngine::kMinPace)), std::nullopt);
  EXPECT_EQ(Why(WithSpeed(GaitEngine::kMaxPace)), std::nullopt);
  EXPECT_EQ(Why(WithSpeed(GaitEngine::kMinPace - 0.001)), Refusal::kOutOfRange);
  EXPECT_EQ(Why(WithSpeed(GaitEngine::kMaxPace + 0.001)), Refusal::kOutOfRange);
  const auto offered = CommandsOffered();
  EXPECT_EQ(offered["types"][2]["speed_min"], GaitEngine::kMinPace);
  EXPECT_EQ(offered["types"][2]["speed_max"], GaitEngine::kMaxPace);
  EXPECT_EQ(offered["types"][2]["gaits"].size(), gait::kGaits.size());
}

TEST(Command, AWalkThatMakesNoSenseIsRefused) {
  EXPECT_EQ(Why(R"({"type":"gait_settings","id":1})"), Refusal::kMalformed) << "it changes nothing";
  EXPECT_EQ(Why(R"({"type":"gait_settings","id":1,"gait":5})"), Refusal::kMalformed);
  EXPECT_EQ(Why(R"({"type":"gait_settings","id":1,"speed":"1"})"), Refusal::kMalformed);
  EXPECT_EQ(Why(R"({"type":"gait_settings","id":1,"speed":null})"), Refusal::kMalformed);
  EXPECT_EQ(Why(R"({"type":"gait_settings","id":1,"speed":1,"step_width":0.1})"), Refusal::kMalformed);
  EXPECT_EQ(Why(R"({"type":"gait_settings","id":1,"speed":1e999})"), Refusal::kMalformed);
  for (const std::string gait : {"", "gallop", "WAVE"}) {
    EXPECT_EQ(Why(R"({"type":"gait_settings","id":1,"speed":1,"gait":")" + gait + "\"}"), Refusal::kOutOfRange) << gait;
  }
  EXPECT_EQ(Why(WithSpeed(0.0)), Refusal::kOutOfRange) << "in the message of ROS it means: as it is";
}

// The range is the robot's, and CommandRelay asks it. Here only what no robot could mean is refused.
TEST(Command, AStepIsAboveZeroAndNotLongerThanAnyRobotTakes) {
  const auto why = [](const std::string& t_field, const std::string& t_value) {
    return Why(R"({"type":"gait_settings","id":1,")" + t_field + "\":" + t_value + "}");
  };
  const std::map<std::string, double> most{{"step_length", gait::kLongestStep}, {"step_height", gait::kHighestStep}};
  for (const auto& [field, limit] : most) {
    EXPECT_EQ(why(field, "0.001"), std::nullopt) << field;
    EXPECT_EQ(why(field, std::to_string(limit)), std::nullopt) << field;
    for (const std::string& bad : {std::to_string(limit + 0.001), std::string("0"), std::string("0.0"),
                                   std::string("-0.05"), std::string("8"), std::string("1e300")}) {
      EXPECT_EQ(why(field, bad), Refusal::kOutOfRange) << field << bad;
    }
    for (const std::string bad : {"null", "true", "\"0.05\"", "[0.05]", "{}", "1e999", "NaN"}) {
      EXPECT_EQ(why(field, bad), Refusal::kMalformed) << field << bad;
    }
  }
}

// A client may send only what the hello offers: this is how it tells this gateway from an older one.
TEST(Command, TheHelloNamesTheFieldsOfTheWalkThatAreTaken) {
  const auto walk = CommandsOffered()["types"][2];
  EXPECT_EQ(walk["fields"].dump(), R"(["gait","speed","step_length","step_height"])");
  EXPECT_FALSE(walk.contains("step_length_max")) << "the range is in the feed gait, from the robot";
}

TEST(Command, AServoSpeedIsAWholeNumberThatTheMessageHolds) {
  const auto why = [](const std::string& t_interval) {
    return Why(R"({"type":"servo_speed","id":1,"interval_ms":)" + t_interval + "}");
  };
  EXPECT_EQ(why("0"), std::nullopt) << "the robot's own";
  EXPECT_EQ(why("4294967295"), std::nullopt) << "the servo node limits it, not the gateway";
  EXPECT_EQ(why("4294967296"), Refusal::kOutOfRange);
  EXPECT_EQ(why("-1"), Refusal::kOutOfRange);
  EXPECT_EQ(why("99.5"), Refusal::kMalformed);
  EXPECT_EQ(why("\"100\""), Refusal::kMalformed);
  EXPECT_EQ(Why(R"({"type":"servo_speed","id":1})"), Refusal::kMalformed);
}

}  // namespace
}  // namespace hexapod::gateway

#include <gtest/gtest.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <mutex>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <variant>
#include <vector>

#include "hexapod_gateway/server.h"
#include "loopback_client.h"

namespace hexapod::gateway {
namespace {

using namespace std::chrono_literals;
using test::LoopbackClient;

constexpr int kText = 1;
constexpr int kBinary = 2;
constexpr std::size_t kPictureFeed = 0;
constexpr std::size_t kTextFeed = 1;
constexpr std::size_t kLayerFeed = 2;

// Its buffer is small, but larger than a segment of the loopback: below that TCP crawls.
constexpr int kSmallBuffer = 256 * 1024;
constexpr std::size_t kLargePicture = 500'000;
// Longer than any frame the server accepts from a client.
constexpr std::size_t kTooLong = 60'000;
// One more than the five seconds after which the server calls its feeder silent.
constexpr auto kFeederGone = 5200ms;

ServerOptions Options() {
  return {.address = "127.0.0.1",
          .port = 0,
          .feeds = 3,
          .optional_feeds = {{"layer", kLayerFeed}},
          .hello = "hello",
          .hello_to_strangers = "stranger",
          .max_clients = 3,
          .allowed_hosts = {},
          .commands = std::nullopt};
}

const std::string kStopFrame = R"({"type":"stop","id":1})";
const std::string kArmFrame = R"({"type":"arm","id":2,"ticket":"7"})";
constexpr std::string_view kAccepted = R"("result":"accepted")";

// The far side of the server: keeps what it is handed, and answers at once unless told not to.
class Robot {
 public:
  CommandRules Rules(const double t_client_rate_hz = 5.0, const double t_total_rate_hz = 100.0) {
    return {.client_rate_hz = t_client_rate_hz,
            .total_rate_hz = t_total_rate_hz,
            .act = [this](const Order& t_order, const std::string& t_peer, const Reply& t_reply) {
              const std::scoped_lock lock(mutex_);
              (std::holds_alternative<Stop>(t_order) ? stops_ : others_) += 1;
              peer_ = t_peer;
              replies_.push_back(t_reply);
              if (answers_) {
                t_reply(std::nullopt, {});
              }
            }};
  }

  void KeepQuiet() { answers_ = false; }
  void AnswerAll() {
    const std::scoped_lock lock(mutex_);
    for (const Reply& reply : replies_) {
      reply(Refusal::kRobotRefused, "no");
    }
  }
  int stops() const {
    const std::scoped_lock lock(mutex_);
    return stops_;
  }
  int others() const {
    const std::scoped_lock lock(mutex_);
    return others_;
  }
  std::string peer() const {
    const std::scoped_lock lock(mutex_);
    return peer_;
  }

 private:
  mutable std::mutex mutex_;
  bool answers_ = true;
  int stops_ = 0;
  int others_ = 0;
  std::string peer_;
  std::vector<Reply> replies_;
};

ServerOptions With(CommandRules t_rules) {
  ServerOptions options = Options();
  options.commands = std::move(t_rules);
  return options;
}

std::string Next(const LoopbackClient& t_client) {
  const auto frame = t_client.ReadFrame();
  return frame ? frame->bytes : "nothing came";
}

bool Eventually(const std::function<bool()>& t_condition) {
  const auto deadline = std::chrono::steady_clock::now() + 5s;
  while (!t_condition()) {
    if (std::chrono::steady_clock::now() > deadline) {
      return false;
    }
    std::this_thread::sleep_for(5ms);
  }
  return true;
}

void Join(LoopbackClient& t_client) {
  ASSERT_TRUE(t_client.Upgrade().starts_with("HTTP/1.1 101"));
  const auto hello = t_client.ReadFrame();
  ASSERT_TRUE(hello);
  EXPECT_EQ(hello->opcode, kText);
  EXPECT_EQ(hello->bytes, "hello");
}

TEST(Server, GreetsAndSendsBothKindsOfFrame) {
  Server server(Options(), StaticSite());
  LoopbackClient client(server.port());
  Join(client);
  server.Publish(kTextFeed, "text", false);
  auto frame = client.ReadFrame();
  ASSERT_TRUE(frame);
  EXPECT_EQ(frame->opcode, kText);
  EXPECT_EQ(frame->bytes, "text");
  const std::string picture(200'000, 'p');
  server.Publish(kPictureFeed, picture, true);
  frame = client.ReadFrame();
  ASSERT_TRUE(frame);
  EXPECT_EQ(frame->opcode, kBinary);
  EXPECT_EQ(frame->bytes, picture);
}

TEST(Server, ASlowClientMissesFramesAndTheOthersDoNot) {
  Server server(Options(), StaticSite());
  LoopbackClient slow(server.port(), kSmallBuffer);
  LoopbackClient fast(server.port());
  Join(slow);
  Join(fast);

  // Fifty megabytes, which the slow client does not read. The fast one is waited for, so
  // that each frame it misses would be the fault of the slow one.
  constexpr int kPictures = 100;
  // What the buffers on the way hold is a few pictures; the rest has to be dropped.
  constexpr std::uint64_t kFewestDropped = 80;
  constexpr std::size_t kMostLate = kPictures - kFewestDropped;
  for (int number = 0; number < kPictures; ++number) {
    server.Publish(kPictureFeed, std::format("{:03}", number) + std::string(kLargePicture, 'p'), true);
    const auto frame = fast.ReadFrame();
    ASSERT_TRUE(frame);
    ASSERT_EQ(frame->bytes.substr(0, 3), std::format("{:03}", number));
  }
  EXPECT_GT(server.stats().frames_dropped, kFewestDropped);

  // It then gets the few that were on their way, in order, and the newest last.
  std::vector<std::string> late;
  while (late.empty() || late.back() != std::format("{:03}", kPictures - 1)) {
    const auto frame = slow.ReadFrame();
    ASSERT_TRUE(frame);
    late.push_back(frame->bytes.substr(0, 3));
  }
  EXPECT_LT(late.size(), kMostLate);
  EXPECT_TRUE(std::ranges::is_sorted(late));
}

// A frame sent the moment the buffer had drained used to stop half way for good, in about
// four resumptions of ten, so one resumption is not enough to notice.
TEST(Server, AClientThatPausesGetsTheNewestFrameEachTimeItResumes) {
  Server server(Options(), StaticSite());
  LoopbackClient client(server.port(), kSmallBuffer);
  Join(client);
  constexpr int kRounds = 60;
  constexpr int kPicturesInARound = 4;
  for (int round = 0; round < kRounds; ++round) {
    for (int number = 0; number < kPicturesInARound; ++number) {
      server.Publish(kPictureFeed, std::format("{:02}{:02}", round, number) + std::string(kLargePicture, 'p'), true);
      std::this_thread::sleep_for(3ms);
    }
    const std::string newest = std::format("{:02}{:02}", round, kPicturesInARound - 1);
    std::string seen;
    while (seen != newest) {
      const auto frame = client.ReadFrame();
      ASSERT_TRUE(frame) << "stopped after " << seen << ", waiting for " << newest;
      seen = frame->bytes.substr(0, newest.size());
    }
  }
}

// They used to be counted, and logged, as dropped for slow clients.
TEST(Server, FramesOvertakenInsideAreNoFaultOfAClient) {
  Server server(Options(), StaticSite());
  constexpr int kBurst = 5000;
  for (int number = 0; number < kBurst; ++number) {
    server.Publish(kTextFeed, "text", false);
  }
  EXPECT_GT(server.stats().frames_overtaken, 0U);
  EXPECT_EQ(server.stats().frames_dropped, 0U) << "nobody was connected";
}

TEST(Server, WithoutCommandsEveryFrameIsRefusedAndForgotten) {
  Server server(Options(), StaticSite());
  LoopbackClient client(server.port());
  Join(client);
  client.SendFrame(kText, kStopFrame);
  EXPECT_EQ(Next(client), R"({"type":"answer","id":1,"command":"stop","result":"refused","reason":"commands_off"})");
  client.SendFrame(kText, R"({"topic":"/joint_command","data":{}})");
  EXPECT_NE(Next(client).find("commands_off"), std::string::npos);
  client.SendFrame(kBinary, std::string("\x00\xFF\x01", 3));
  EXPECT_NE(Next(client).find("commands_off"), std::string::npos);
  EXPECT_EQ(server.stats().frames_discarded, 3U);
  EXPECT_EQ(server.stats().commands_passed, 0U);
}

TEST(Server, HandsAnOrderOnAndAnswersOnce) {
  Robot robot;
  Server server(With(robot.Rules()), StaticSite());
  LoopbackClient client(server.port());
  Join(client);
  client.SendFrame(kText, kArmFrame);
  EXPECT_EQ(Next(client), R"({"type":"answer","id":2,"command":"arm","result":"accepted"})");
  EXPECT_EQ(robot.others(), 1);
  EXPECT_EQ(robot.peer(), "127.0.0.1");
  // The next frame is the next answer: there was one, and it went to nobody else.
  LoopbackClient other(server.port());
  Join(other);
  client.SendFrame(kText, kStopFrame);
  EXPECT_EQ(Next(client), R"({"type":"answer","id":1,"command":"stop","result":"accepted"})");
  server.Publish(kTextFeed, "text", false);
  EXPECT_EQ(Next(other), "text");
  EXPECT_EQ(server.stats().commands_passed, 2U);
  EXPECT_EQ(server.stats().frames_discarded, 0U);
}

const std::string kWatchFrame = R"({"type":"watch","id":5,"topic":"layer"})";
const std::string kUnwatchFrame = R"({"type":"unwatch","id":6,"topic":"layer"})";

// With commands off, which is what the station runs with: seeing is not commanding.
TEST(Server, SendsAnOptionalFeedOnlyToWhoAskedAndOnlyUntilItDoesNotWantIt) {
  Server server(Options(), StaticSite());
  LoopbackClient viewer(server.port());
  LoopbackClient other(server.port());
  Join(viewer);
  Join(other);
  EXPECT_EQ(server.Watchers(kLayerFeed), 0U);
  server.Publish(kLayerFeed, "for nobody", true);
  viewer.SendFrame(kText, kWatchFrame);
  EXPECT_EQ(Next(viewer), R"({"type":"answer","id":5,"command":"watch","result":"accepted"})")
      << "and nothing from before";
  EXPECT_EQ(server.Watchers(kLayerFeed), 1U);
  EXPECT_EQ(server.Watchers(kTextFeed), 0U) << "counted for optional feeds only";

  server.Publish(kLayerFeed, "layer", true);
  EXPECT_EQ(Next(viewer), "layer");
  server.Publish(kTextFeed, "text", false);
  EXPECT_EQ(Next(viewer), "text");
  EXPECT_EQ(Next(other), "text") << "it never asked, so this is the first it gets";

  viewer.SendFrame(kText, kUnwatchFrame);
  EXPECT_EQ(Next(viewer), R"({"type":"answer","id":6,"command":"unwatch","result":"accepted"})");
  EXPECT_EQ(server.Watchers(kLayerFeed), 0U);
  server.Publish(kLayerFeed, "too late", true);
  server.Publish(kTextFeed, "after", false);
  EXPECT_EQ(Next(viewer), "after");
  EXPECT_EQ(server.stats().frames_discarded, 0U);
  EXPECT_EQ(server.stats().commands_passed, 0U);
}

TEST(Server, WatchingTwiceIsWatchingOnceAndLeavingEndsIt) {
  Server server(Options(), StaticSite());
  {
    LoopbackClient viewer(server.port());
    Join(viewer);
    viewer.SendFrame(kText, kWatchFrame);
    viewer.SendFrame(kText, kWatchFrame);
    EXPECT_NE(Next(viewer).find(kAccepted), std::string::npos);
    EXPECT_NE(Next(viewer).find(kAccepted), std::string::npos);
    EXPECT_EQ(server.Watchers(kLayerFeed), 1U);
  }
  EXPECT_TRUE(Eventually([&server] { return server.Watchers(kLayerFeed) == 0; }));
}

TEST(Server, RefusesToWatchWhatIsNotOptional) {
  Server server(Options(), StaticSite());
  LoopbackClient viewer(server.port());
  Join(viewer);
  for (const std::string topic : {"text", "", "2", "/joint_command", "LAYER"}) {
    viewer.SendFrame(kText, R"({"type":"watch","id":5,"topic":")" + topic + "\"}");
    EXPECT_NE(Next(viewer).find(R"("reason":"out_of_range")"), std::string::npos) << topic;
  }
  viewer.SendFrame(kText, R"({"type":"watch","id":5})");
  EXPECT_NE(Next(viewer).find(R"("reason":"malformed")"), std::string::npos) << "and not commands_off";
  EXPECT_EQ(server.Watchers(kLayerFeed), 0U);
  EXPECT_EQ(server.stats().frames_discarded, 6U);
}

TEST(Server, WhoMayNotCommandMayStillChooseWhatToSee) {
  Robot robot;
  CommandRules rules = robot.Rules();
  rules.may_command = [](const std::span<const std::uint8_t> /*address*/) { return false; };
  Server server(With(std::move(rules)), StaticSite());
  LoopbackClient viewer(server.port());
  viewer.Upgrade();
  EXPECT_EQ(Next(viewer), "stranger");
  viewer.SendFrame(kText, kWatchFrame);
  EXPECT_NE(Next(viewer).find(kAccepted), std::string::npos);
  EXPECT_EQ(robot.others() + robot.stops(), 0);
}

// A viewer that switches a layer on and off all day must not use up what it may ask of the robot.
TEST(Server, WatchingReachesNoRobotAndCountsForNoRate) {
  Robot robot;
  Server server(With(robot.Rules(1.0, 1.0)), StaticSite());
  LoopbackClient viewer(server.port());
  Join(viewer);
  constexpr int kTimes = 20;
  for (int time = 0; time < kTimes; ++time) {
    viewer.SendFrame(kText, kWatchFrame);
    EXPECT_NE(Next(viewer).find(kAccepted), std::string::npos);
  }
  EXPECT_EQ(robot.others() + robot.stops(), 0);
  viewer.SendFrame(kText, kArmFrame);
  EXPECT_NE(Next(viewer).find(kAccepted), std::string::npos);
  EXPECT_EQ(robot.others(), 1);
}

TEST(Server, HostileFramesReachNobody) {
  Robot robot;
  Server server(With(robot.Rules()), StaticSite());
  LoopbackClient client(server.port());
  Join(client);
  client.SendFrame(kText, R"({"type":"joint_command","id":9,"position":[0.0]})");
  EXPECT_NE(Next(client).find("unknown_command"), std::string::npos);
  client.SendFrame(kText, "garbage");
  EXPECT_NE(Next(client).find("malformed"), std::string::npos);
  client.SendFrame(kBinary, kArmFrame);
  EXPECT_NE(Next(client).find("malformed"), std::string::npos) << "a command is text";
  client.SendFrame(kText, R"({"type":"goal","id":4,"x":1})");
  EXPECT_NE(Next(client).find("not_implemented"), std::string::npos);
  EXPECT_EQ(robot.others(), 0);
  EXPECT_EQ(server.stats().frames_discarded, 4U);
  // Nothing of it is held against a stop.
  client.SendFrame(kText, kStopFrame);
  EXPECT_NE(Next(client).find(kAccepted), std::string::npos);
  EXPECT_EQ(robot.stops(), 1);
}

TEST(Server, AStrangerIsToldSoAndCannotEvenStop) {
  Robot robot;
  CommandRules rules = robot.Rules();
  rules.may_command = [](const std::span<const std::uint8_t> t_address) {
    EXPECT_EQ(t_address.size(), 4U);
    return false;
  };
  Server server(With(std::move(rules)), StaticSite());
  LoopbackClient client(server.port());
  EXPECT_TRUE(client.Upgrade("X-Forwarded-For: 192.168.1.2\r\n").starts_with("HTTP/1.1 101"));
  EXPECT_EQ(Next(client), "stranger");
  for (const std::string& frame : {kArmFrame, kStopFrame}) {
    client.SendFrame(kText, frame);
    EXPECT_NE(Next(client).find(R"("reason":"address_not_allowed")"), std::string::npos);
  }
  EXPECT_EQ(robot.others() + robot.stops(), 0);
  EXPECT_EQ(server.stats().frames_discarded, 2U);
  server.Publish(kTextFeed, "text", false);
  EXPECT_EQ(Next(client), "text") << "it may still watch";
}

TEST(Server, TooManyCommandsAreRefusedAndAStopNever) {
  Robot robot;
  Server server(With(robot.Rules(5.0)), StaticSite());
  LoopbackClient client(server.port());
  Join(client);
  int refused = 0;
  constexpr int kCommands = 20;
  for (int number = 0; number < kCommands; ++number) {
    client.SendFrame(kText, kArmFrame);
    refused += Next(client).find("rate_limited") == std::string::npos ? 0 : 1;
  }
  EXPECT_GE(refused, kCommands - 7) << "five at once, and what a slow machine gives time for";
  EXPECT_EQ(robot.others(), kCommands - refused);
  for (int number = 0; number < kCommands; ++number) {
    client.SendFrame(kText, kStopFrame);
    EXPECT_NE(Next(client).find(kAccepted), std::string::npos);
  }
  EXPECT_EQ(robot.stops(), kCommands);
}

TEST(Server, TheLimitOfAllClientsIsShared) {
  Robot robot;
  Server server(With(robot.Rules(10.0, 1.0)), StaticSite());
  LoopbackClient first(server.port());
  LoopbackClient second(server.port());
  Join(first);
  Join(second);
  first.SendFrame(kText, kArmFrame);
  EXPECT_NE(Next(first).find(kAccepted), std::string::npos);
  second.SendFrame(kText, kArmFrame);
  EXPECT_NE(Next(second).find("rate_limited"), std::string::npos);
  second.SendFrame(kText, kStopFrame);
  EXPECT_NE(Next(second).find(kAccepted), std::string::npos);
}

TEST(Server, AnAnswerForSomebodyWhoLeftIsForgotten) {
  Robot robot;
  robot.KeepQuiet();
  Server server(With(robot.Rules()), StaticSite());
  {
    LoopbackClient client(server.port());
    Join(client);
    client.SendFrame(kText, kArmFrame);
    EXPECT_TRUE(Eventually([&robot] { return robot.others() == 1; }));
  }
  EXPECT_TRUE(Eventually([&server] { return server.stats().clients == 0; }));
  LoopbackClient next(server.port());
  Join(next);
  robot.AnswerAll();
  server.Publish(kTextFeed, "text", false);
  EXPECT_EQ(Next(next), "text") << "it was not for this one";
}

// Answers are not replaced by newer ones, so a client must not be able to pile them up.
TEST(Server, AClientOwedTooManyAnswersIsDisconnectedAndItsStopsWereTaken) {
  Robot robot;
  robot.KeepQuiet();
  Server server(With(robot.Rules()), StaticSite());
  LoopbackClient client(server.port());
  Join(client);
  constexpr int kMostUnanswered = 64;
  for (int number = 0; number < 2 * kMostUnanswered; ++number) {
    client.SendFrame(kText, kStopFrame);
  }
  EXPECT_TRUE(Eventually([&server] { return server.stats().clients == 0; }));
  // And perhaps one more, which came in together with the frame that was too many.
  EXPECT_GE(robot.stops(), kMostUnanswered + 1);
  EXPECT_LE(robot.stops(), kMostUnanswered + 2);
  robot.AnswerAll();
  LoopbackClient next(server.port());
  Join(next);
}

TEST(Server, AStopBehindTooManyFramesIsTakenBeforeTheConnectionIsClosed) {
  constexpr int kTooMany = 100;
  Robot robot;
  Server server(With(robot.Rules()), StaticSite());
  LoopbackClient client(server.port());
  Join(client);
  std::string flood;
  for (int number = 0; number < kTooMany; ++number) {
    flood += LoopbackClient::Frame(kText, "garbage");
  }
  flood += LoopbackClient::Frame(kText, kArmFrame);
  flood += LoopbackClient::Frame(kText, kStopFrame);
  flood += LoopbackClient::Frame(kText, kArmFrame);
  client.Send(flood);
  EXPECT_TRUE(Eventually([&server] { return server.stats().clients == 0; }));
  EXPECT_EQ(robot.stops(), 1);
  EXPECT_EQ(robot.others(), 0) << "only a stop is worth taking from it";
}

TEST(Server, RefusesARateThatIsNone) {
  Robot robot;
  EXPECT_THROW(Server(With(robot.Rules(0.0)), StaticSite()), std::invalid_argument);
  EXPECT_THROW(Server(With(robot.Rules(1.0, 0.0)), StaticSite()), std::invalid_argument);
}

TEST(Server, ClosesOnAFrameThatIsTooLongOrMalformedAndServesTheOthers) {
  Server server(Options(), StaticSite());
  LoopbackClient good(server.port());
  Join(good);
  LoopbackClient oversized(server.port());
  Join(oversized);
  oversized.SendFrame(kBinary, std::string(kTooLong, 'x'));
  LoopbackClient malformed(server.port());
  Join(malformed);
  malformed.Send(std::string(64, '\xFF'));
  EXPECT_TRUE(Eventually([&server] { return server.stats().clients == 1; }));
  EXPECT_EQ(server.stats().frames_discarded, 0U);
  server.Publish(kTextFeed, "text", false);
  const auto frame = good.ReadFrame();
  ASSERT_TRUE(frame);
  EXPECT_EQ(frame->bytes, "text");
}

TEST(Server, SurvivesBytesThatAreNotHttp) {
  Server server(Options(), StaticSite());
  LoopbackClient(server.port()).Send(std::string("\x16\x03\x01\x00garbage\r\n\r\n", 15));
  LoopbackClient client(server.port());
  Join(client);
}

TEST(Server, RefusesAPageFromElsewhereAndOneClientTooMany) {
  Server server(Options(), StaticSite());
  EXPECT_TRUE(
      LoopbackClient(server.port()).Upgrade("Origin: http://elsewhere.example\r\n").starts_with("HTTP/1.1 403"));
  LoopbackClient first(server.port());
  EXPECT_TRUE(first.Upgrade("Origin: http://192.168.1.63:8090\r\n").starts_with("HTTP/1.1 101"));
  LoopbackClient second(server.port());
  Join(second);
  LoopbackClient third(server.port());
  Join(third);
  EXPECT_TRUE(LoopbackClient(server.port()).Upgrade().starts_with("HTTP/1.1 503"));
}

// DNS rebinding: the page came from a name of the attacker, which now leads here, so Origin
// and Host agree.
TEST(Server, RefusesABrowserThatCallsItByANameNobodyListed) {
  ServerOptions options = Options();
  options.allowed_hosts = {"raspberrypi4"};
  Server server(options, StaticSite());
  constexpr std::string_view kStranger = "elsewhere.example:8090";
  EXPECT_TRUE(LoopbackClient(server.port())
                  .Upgrade("Origin: http://elsewhere.example:8090\r\n", kStranger)
                  .starts_with("HTTP/1.1 403"));
  const std::string page = LoopbackClient(server.port()).Get("/", "", kStranger);
  EXPECT_TRUE(page.starts_with("HTTP/1.1 403")) << page;
  EXPECT_NE(page.find("allowed_hosts"), std::string::npos) << page;
  EXPECT_TRUE(LoopbackClient(server.port()).Get("/healthz", "", kStranger).starts_with("HTTP/1.1 403"));

  EXPECT_TRUE(LoopbackClient(server.port()).Get("/", "", "raspberrypi4:8090").starts_with("HTTP/1.1 200"));
  EXPECT_TRUE(LoopbackClient(server.port())
                  .Upgrade("Origin: http://raspberrypi4:8090\r\n", "raspberrypi4:8090")
                  .starts_with("HTTP/1.1 101"));
  // The Linux and the Windows program: no Origin, and any name that leads here.
  EXPECT_TRUE(LoopbackClient(server.port()).Upgrade("", "station:8090").starts_with("HTTP/1.1 101"));
}

TEST(Server, AClientThatLeavesIsForgotten) {
  Server server(Options(), StaticSite());
  {
    LoopbackClient client(server.port());
    Join(client);
    EXPECT_EQ(server.stats().clients, 1U);
  }
  EXPECT_TRUE(Eventually([&server] { return server.stats().clients == 0; }));
  server.Publish(kTextFeed, "to nobody", false);
}

TEST(Server, AnswersAboutItsHealth) {
  Server server(Options(), StaticSite());
  const std::string answer = LoopbackClient(server.port()).Get("/healthz");
  EXPECT_TRUE(answer.starts_with("HTTP/1.1 200")) << answer;
  EXPECT_NE(answer.find(R"("clients":0)"), std::string::npos) << answer;
  // Nobody calls Beat() here.
  std::this_thread::sleep_for(kFeederGone);
  EXPECT_TRUE(LoopbackClient(server.port()).Get("/healthz").starts_with("HTTP/1.1 503"));
  server.Beat();
  EXPECT_TRUE(LoopbackClient(server.port()).Get("/healthz").starts_with("HTTP/1.1 200"));
}

TEST(Server, SaysThatTheWebViewerWasNotBuilt) {
  Server server(Options(), StaticSite());
  const std::string answer = LoopbackClient(server.port()).Get("/");
  EXPECT_TRUE(answer.starts_with("HTTP/1.1 200")) << answer;
  EXPECT_NE(answer.find("not built"), std::string::npos) << answer;
  EXPECT_TRUE(LoopbackClient(server.port()).Get("/index.wasm").starts_with("HTTP/1.1 404"));
}

TEST(Server, ServesFilesWholeCompressedOrNotAtAll) {
  const std::filesystem::path root = std::filesystem::temp_directory_path() / std::format("test_server_{}", getpid());
  std::filesystem::create_directories(root);
  const std::string large(20'000'000, 'w');
  std::ofstream(root / "index.html") << "<html>";
  std::ofstream(root / "index.wasm") << large;
  std::ofstream(root / "index.wasm.gz") << "small";
  Server server(Options(), StaticSite(root));
  std::filesystem::remove_all(root);

  const std::string whole = LoopbackClient(server.port()).Get("/index.wasm");
  EXPECT_TRUE(whole.starts_with("HTTP/1.1 200"));
  EXPECT_TRUE(whole.ends_with("\r\n\r\n" + large)) << whole.size();

  const std::string compressed = LoopbackClient(server.port()).Get("/index.wasm", "Accept-Encoding: gzip, br\r\n");
  EXPECT_NE(compressed.find("Content-Encoding: gzip"), std::string::npos);
  EXPECT_TRUE(compressed.ends_with("\r\n\r\nsmall"));

  constexpr std::string_view kTag = "ETag: ";
  const auto tag = compressed.substr(compressed.find(kTag) + kTag.size(), 18);
  EXPECT_TRUE(
      LoopbackClient(server.port()).Get("/index.wasm", "If-None-Match: " + tag + "\r\n").starts_with("HTTP/1.1 304"));

  EXPECT_TRUE(LoopbackClient(server.port()).Get("/../../etc/passwd").starts_with("HTTP/1.1 404"));
}

TEST(Server, RefusesAPortThatIsTaken) {
  const Server first(Options(), StaticSite());
  ServerOptions options = Options();
  options.port = first.port();
  EXPECT_THROW(Server(options, StaticSite()), std::runtime_error);
}

}  // namespace
}  // namespace hexapod::gateway

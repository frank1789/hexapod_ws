#include <gtest/gtest.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <stdexcept>
#include <string>
#include <thread>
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

// Its buffer is small, but larger than a segment of the loopback: below that TCP crawls.
constexpr int kSmallBuffer = 256 * 1024;
constexpr std::size_t kLargePicture = 500'000;
// Longer than any frame the server accepts from a client.
constexpr std::size_t kTooLong = 60'000;
// One more than the five seconds after which the server calls its feeder silent.
constexpr auto kFeederGone = 5200ms;

ServerOptions Options() {
  return {.address = "127.0.0.1", .port = 0, .feeds = 2, .hello = "hello", .max_clients = 3, .allowed_hosts = {}};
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

TEST(Server, WhatAClientSendsIsCountedAndForgotten) {
  Server server(Options(), StaticSite());
  LoopbackClient client(server.port());
  Join(client);
  client.SendFrame(kText, R"({"topic":"/joint_command","data":{}})");
  client.SendFrame(kBinary, std::string("\x00\xFF\x01", 3));
  EXPECT_TRUE(Eventually([&server] { return server.stats().frames_discarded == 2; }));
  server.Publish(kTextFeed, "still here", false);
  const auto frame = client.ReadFrame();
  ASSERT_TRUE(frame);
  EXPECT_EQ(frame->bytes, "still here");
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

#include <gtest/gtest.h>
#include <unistd.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "hexapod_gateway/points_file.h"
#include "hexapod_gateway/server.h"
#include "loopback_client.h"

namespace hexapod::gateway {
namespace {

using test::LoopbackClient;

constexpr std::size_t kHeader = 64;
constexpr std::size_t kPoint = 9;

// As it is on the disk. That of fixture.h takes the last line end away.
std::string Fixture(const std::string& t_name) {
  std::ifstream file(std::filesystem::path(FIXTURES) / t_name, std::ios::binary);
  return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// The header of the fixture with another number in it, and as many bytes behind it as asked.
std::string With(const std::size_t t_at, const std::uint32_t t_word, const std::size_t t_points = 5) {
  std::string bytes = Fixture("points.pts");
  for (std::size_t byte = 0; byte < 4; ++byte) {
    bytes.at(t_at + byte) = static_cast<char>(t_word >> (8 * byte));
  }
  bytes.resize(kHeader + kPoint * t_points, 'p');
  return bytes;
}

std::string Why(const std::string& t_bytes) { return WhyNoPoints(t_bytes).value_or("nothing"); }

class PointsFileTest : public testing::Test {
 protected:
  void SetUp() override { std::filesystem::create_directories(folder_); }
  void TearDown() override { std::filesystem::remove_all(folder_); }

  // As the tool does it: under another name first.
  void Write(const std::string& t_name, const std::string& t_bytes) const {
    std::ofstream(folder_ / "unfinished", std::ios::binary) << t_bytes;
    std::filesystem::rename(folder_ / "unfinished", folder_ / t_name);
  }
  void WriteFixture() const {
    for (const std::string name : {"points.pts", "points.pts.gz", "points.json"}) {
      Write(name, Fixture(name));
    }
  }

  std::filesystem::path folder_ = std::filesystem::temp_directory_path() / std::format("test_points_{}", getpid());
  PointsFile points_{folder_ / "points.pts"};
};

TEST(Crc32, IsThatOfGzip) {
  EXPECT_EQ(Crc32(""), 0U);
  EXPECT_EQ(Crc32("123456789"), 0xCBF43926U);
}

TEST(WhyNoPoints, TellsWhatIsWrongWithAFile) {
  const std::string good = Fixture("points.pts");
  ASSERT_EQ(good.size(), kHeader + 5 * kPoint);
  EXPECT_EQ(WhyNoPoints(good), std::nullopt);
  EXPECT_EQ(Why(""), "it is no PTS1 file");
  EXPECT_EQ(Why(good.substr(0, kHeader - 1)), "it is no PTS1 file");
  EXPECT_EQ(Why("PTS2" + good.substr(4)), "it is no PTS1 file");
  EXPECT_EQ(Why(With(4, 65)), "it is no PTS1 file") << "another length of the header";
  EXPECT_EQ(Why(With(12, 2)), "it is no PTS1 file") << "neither measured nor made up";
  EXPECT_EQ(Why(With(12, 1)), "nothing") << "made-up density, which the viewer says";
  EXPECT_EQ(Why(With(8, 0, 0)), "there is no point in it");
  EXPECT_EQ(Why(good + "p"), "it has 110 bytes, and 5 points take 109");
  EXPECT_EQ(Why(good.substr(0, good.size() - 1)), "it has 108 bytes, and 5 points take 109");
  // Nine times this is a small number again in 32 bits.
  EXPECT_NE(Why(With(8, 0xFFFFFFFF)).find("more than 1000000"), std::string::npos);
  EXPECT_EQ(Why(With(8, PointsFile::kMostPoints, PointsFile::kMostPoints)), "nothing");
  EXPECT_NE(Why(With(8, PointsFile::kMostPoints + 1, PointsFile::kMostPoints + 1)).find("more than"),
            std::string::npos);
}

TEST(WhyNoPoints, EveryNumberOfTheBoxIsOne) {
  constexpr std::uint32_t kNan = 0x7FC00000;
  constexpr std::uint32_t kInfinity = 0x7F800000;
  constexpr std::uint32_t kMinusOne = 0xBF800000;
  for (std::size_t at = 16; at <= 40; at += 4) {
    EXPECT_EQ(Why(With(at, kNan)), "its box or its gap is no size") << at;
    EXPECT_EQ(Why(With(at, kInfinity)), "its box or its gap is no size") << at;
    // A corner may well be below zero, a size not.
    EXPECT_EQ(Why(With(at, kMinusOne)), at < 28 ? "nothing" : "its box or its gap is no size") << at;
  }
}

TEST_F(PointsFileTest, HasNothingWithoutAFile) {
  EXPECT_TRUE(points_.Refresh()) << "the first look says what is there";
  EXPECT_FALSE(points_.report().is_served);
  EXPECT_NE(points_.report().words.find("points.pts: it is not there"), std::string::npos);
  EXPECT_EQ(points_.Find("/points.pts"), nullptr);
  EXPECT_FALSE(points_.Refresh()) << "nothing changed, so nothing is said again";
}

TEST_F(PointsFileTest, GivesTheFileItsPackedCopyAndItsSheet) {
  WriteFixture();
  ASSERT_TRUE(points_.Refresh());
  EXPECT_TRUE(points_.report().is_served);
  EXPECT_TRUE(points_.report().words.ends_with("points.pts, 5 points")) << points_.report().words;
  const auto points = points_.Find("/points.pts");
  const auto sheet = points_.Find("/points.json");
  ASSERT_NE(points, nullptr);
  ASSERT_NE(sheet, nullptr);
  EXPECT_EQ(points->body, Fixture("points.pts"));
  EXPECT_EQ(points->gzip, Fixture("points.pts.gz"));
  EXPECT_EQ(points->etag, "\"c44fca77\"");
  EXPECT_EQ(sheet->body, Fixture("points.json"));
  EXPECT_EQ(sheet->content_type, "application/json");
  EXPECT_EQ(points->cache_control, "no-store");
  EXPECT_EQ(sheet->cache_control, "no-store");
}

TEST_F(PointsFileTest, NothingButTheTwoAddressesIsAnswered) {
  WriteFixture();
  points_.Refresh();
  for (const std::string& path :
       {std::string("/"), std::string(), std::string("points.pts"), std::string("/points.pts.gz"),
        std::string("/points.pts/"), std::string("/../points.pts"), (folder_ / "points.pts").string()}) {
    EXPECT_EQ(points_.Find(path), nullptr) << path;
  }
}

// The age of other points, or other points than the sheet counts, would be a lie.
TEST_F(PointsFileTest, LeavesOutWhatBelongsToOtherPoints) {
  WriteFixture();
  const std::string other = With(40, 0x3F000000);
  Write("points.pts", other);
  ASSERT_TRUE(points_.Refresh());
  EXPECT_TRUE(points_.report().is_served);
  EXPECT_NE(points_.report().words.find("no .pts.gz"), std::string::npos);
  EXPECT_NE(points_.report().words.find("no .json"), std::string::npos);
  ASSERT_NE(points_.Find("/points.pts"), nullptr);
  EXPECT_EQ(points_.Find("/points.pts")->body, other);
  EXPECT_TRUE(points_.Find("/points.pts")->gzip.empty());
  EXPECT_EQ(points_.Find("/points.json"), nullptr);
  // Only the sheet came after it.
  Write("points.json", std::format(R"({{"crc32":"{:08x}"}})", Crc32(other)));
  EXPECT_TRUE(points_.Refresh());
  EXPECT_NE(points_.Find("/points.json"), nullptr);
}

TEST_F(PointsFileTest, ASheetThatIsNoneIsLeftOut) {
  WriteFixture();
  for (const std::string& text : {std::string("{"), std::string("[]"), std::string("\"c44fca77\""), std::string("{}"),
                                  std::string(R"({"crc32":3293563511})"), std::string(R"({"crc32":null})"),
                                  R"({"crc32":"c44fca77","more":")" + std::string(70'000, 'x') + "\"}"}) {
    Write("points.json", text);
    ASSERT_TRUE(points_.Refresh());
    EXPECT_NE(points_.Find("/points.pts"), nullptr);
    EXPECT_EQ(points_.Find("/points.json"), nullptr) << text.substr(0, 40);
  }
}

TEST_F(PointsFileTest, ReadsAgainWhatChangedAndForgetsWhatIsGoneOrBroken) {
  WriteFixture();
  points_.Refresh();
  const auto before = points_.Find("/points.pts");
  EXPECT_FALSE(points_.Refresh());
  EXPECT_EQ(points_.Find("/points.pts"), before) << "not read twice";

  // As many bytes and as old as the one before: `cp -p` and `mv` do that.
  const auto time = std::filesystem::last_write_time(folder_ / "points.pts");
  Write("points.pts", With(40, 0x3F000000));
  std::filesystem::last_write_time(folder_ / "points.pts", time);
  EXPECT_TRUE(points_.Refresh());
  ASSERT_NE(points_.Find("/points.pts"), nullptr);
  EXPECT_NE(points_.Find("/points.pts")->etag, before->etag);
  EXPECT_EQ(before->body, Fixture("points.pts")) << "whoever is being sent the old one gets all of it";

  Write("points.pts", "not points at all");
  EXPECT_TRUE(points_.Refresh());
  EXPECT_FALSE(points_.report().is_served);
  EXPECT_EQ(points_.Find("/points.pts"), nullptr) << "the old one is not served in its place";
  EXPECT_EQ(points_.Find("/points.json"), nullptr);

  WriteFixture();
  EXPECT_TRUE(points_.Refresh());
  EXPECT_NE(points_.Find("/points.pts"), nullptr);
  std::filesystem::remove(folder_ / "points.pts");
  EXPECT_TRUE(points_.Refresh());
  EXPECT_EQ(points_.Find("/points.pts"), nullptr);
}

TEST_F(PointsFileTest, ALongerFileThanTheLimitIsNotEvenRead) {
  Write("points.pts", Fixture("points.pts"));
  std::filesystem::resize_file(folder_ / "points.pts", std::uintmax_t{1} << 40U);  // sparse: it takes no room
  EXPECT_TRUE(points_.Refresh());
  EXPECT_FALSE(points_.report().is_served);
  EXPECT_NE(points_.report().words.find("longer than the 9000064 bytes of 1000000 points"), std::string::npos);
  std::filesystem::remove(folder_ / "points.pts");
  std::filesystem::create_directory(folder_ / "points.pts");
  EXPECT_TRUE(points_.Refresh());
  EXPECT_FALSE(points_.report().is_served) << "a folder";
}

ServerOptions OptionsWith(std::shared_ptr<const PointsFile> t_points) {
  return {.address = "127.0.0.1",
          .port = 0,
          .feeds = 1,
          .optional_feeds = {},
          .hello = "hello",
          .hello_to_strangers = "stranger",
          .max_clients = 1,
          .allowed_hosts = {},
          .commands = std::nullopt,
          .points = std::move(t_points)};
}

TEST_F(PointsFileTest, TheServerAnswersWithIt) {
  const auto points = std::make_shared<PointsFile>(folder_ / "points.pts");
  const Server server(OptionsWith(points), StaticSite());
  EXPECT_TRUE(LoopbackClient(server.port()).Get("/points.pts").starts_with("HTTP/1.1 404"));
  EXPECT_TRUE(LoopbackClient(server.port()).Get("/points.json").starts_with("HTTP/1.1 404"));

  WriteFixture();
  points->Refresh();
  const std::string plain = LoopbackClient(server.port()).Get("/points.pts");
  EXPECT_TRUE(plain.starts_with("HTTP/1.1 200"));
  EXPECT_TRUE(plain.ends_with("\r\n\r\n" + Fixture("points.pts")));
  EXPECT_NE(plain.find("Cache-Control: no-store\r\n"), std::string::npos);
  EXPECT_NE(plain.find("ETag: \"c44fca77\"\r\n"), std::string::npos);
  EXPECT_NE(plain.find("X-Content-Type-Options: nosniff\r\n"), std::string::npos);
  const std::string packed = LoopbackClient(server.port()).Get("/points.pts", "Accept-Encoding: gzip\r\n");
  EXPECT_NE(packed.find("Content-Encoding: gzip\r\n"), std::string::npos);
  EXPECT_TRUE(packed.ends_with("\r\n\r\n" + Fixture("points.pts.gz")));
  EXPECT_TRUE(LoopbackClient(server.port()).Get("/points.json").ends_with("\r\n\r\n" + Fixture("points.json")));

  // The same door as for every other file.
  EXPECT_TRUE(LoopbackClient(server.port()).Get("/points.pts", "", "elsewhere.example").starts_with("HTTP/1.1 403"));
  EXPECT_TRUE(LoopbackClient(server.port()).Get("/points.pts.gz").starts_with("HTTP/1.1 404"));
}

TEST_F(PointsFileTest, WithoutAFileNamedTheAddressesAreUnknown) {
  const Server server(OptionsWith(nullptr), StaticSite());
  EXPECT_TRUE(LoopbackClient(server.port()).Get("/points.pts").starts_with("HTTP/1.1 404"));
  EXPECT_TRUE(LoopbackClient(server.port()).Get("/points.json").starts_with("HTTP/1.1 404"));
}

// Larger than what a connection takes at once, and replaced before the client has read it.
TEST_F(PointsFileTest, AClientGetsAllOfTheFileItWasBeingSent) {
  constexpr std::uint32_t kMany = PointsFile::kMostPoints;
  constexpr int kSmallBuffer = 256 * 1024;
  const std::string large = With(8, kMany, kMany);
  Write("points.pts", large);
  const auto points = std::make_shared<PointsFile>(folder_ / "points.pts");
  points->Refresh();
  const Server server(OptionsWith(points), StaticSite());
  LoopbackClient client(server.port(), kSmallBuffer);
  client.Send("GET /points.pts HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n");
  ASSERT_TRUE(client.ReadHeader().starts_with("HTTP/1.1 200"));
  const std::weak_ptr<const Asset> sent = points->Find("/points.pts");
  Write("points.pts", "gone");
  points->Refresh();
  ASSERT_EQ(points->Find("/points.pts"), nullptr);
  EXPECT_FALSE(sent.expired()) << "held for the one it is sent to";
  const auto body = client.Read(large.size());
  ASSERT_TRUE(body);
  EXPECT_TRUE(*body == large);
}

}  // namespace
}  // namespace hexapod::gateway

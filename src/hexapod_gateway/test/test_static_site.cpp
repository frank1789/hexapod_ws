#include <gtest/gtest.h>
#include <unistd.h>

#include <filesystem>
#include <format>
#include <fstream>
#include <string>
#include <vector>

#include "hexapod_gateway/static_site.h"

namespace hexapod::gateway {
namespace {

class StaticSiteTest : public testing::Test {
 protected:
  void SetUp() override {
    std::filesystem::create_directories(root_ / "assets");
    Write(base_ / "secret.txt", "secret");
    Write(root_ / "index.html", "<html>");
    Write(root_ / "index.wasm", "wasm");
    Write(root_ / "index.wasm.gz", "small");
    Write(root_ / "assets" / "icon.png", "png");
  }
  void TearDown() override { std::filesystem::remove_all(base_); }

  static void Write(const std::filesystem::path& t_file, const std::string& t_text) {
    std::ofstream(t_file, std::ios::binary) << t_text;
  }

  std::filesystem::path base_ = std::filesystem::temp_directory_path() / std::format("test_static_site_{}", getpid());
  std::filesystem::path root_ = base_ / "web";
};

TEST_F(StaticSiteTest, FindsFilesByTheirAddress) {
  const StaticSite site(root_);
  ASSERT_NE(site.Find("/"), nullptr);
  EXPECT_EQ(site.Find("/")->body, "<html>");
  EXPECT_EQ(site.Find("/"), site.Find("/index.html"));
  ASSERT_NE(site.Find("/assets/icon.png"), nullptr);
  EXPECT_EQ(site.Find("/assets/icon.png")->content_type, "image/png");
}

TEST_F(StaticSiteTest, KeepsTheCompressedCopyBesideTheFile) {
  const StaticSite site(root_);
  ASSERT_NE(site.Find("/index.wasm"), nullptr);
  EXPECT_EQ(site.Find("/index.wasm")->body, "wasm");
  EXPECT_EQ(site.Find("/index.wasm")->gzip, "small");
  EXPECT_EQ(site.Find("/index.wasm")->content_type, "application/wasm");
  EXPECT_TRUE(site.Find("/index.html")->gzip.empty());
  EXPECT_EQ(site.Find("/index.wasm.gz"), nullptr);
}

TEST_F(StaticSiteTest, NothingOutsideTheDirectoryCanBeNamed) {
  const StaticSite site(root_);
  for (const std::string& path :
       {std::string("/../secret.txt"), std::string("/assets/../../secret.txt"), std::string("/%2e%2e/secret.txt"),
        std::string("/..%2fsecret.txt"), std::string("/..\\secret.txt"), std::string("../secret.txt"),
        (base_ / "secret.txt").string(), "/" + (base_ / "secret.txt").string(), std::string("/etc/passwd"),
        std::string("/assets"), std::string("/assets/"), std::string(), std::string("/index.html\0", 12)}) {
    EXPECT_EQ(site.Find(path), nullptr) << path;
  }
}

TEST_F(StaticSiteTest, IsEmptyWithoutAnIndex) {
  EXPECT_TRUE(StaticSite().empty());
  EXPECT_TRUE(StaticSite("").empty());
  EXPECT_TRUE(StaticSite(root_ / "missing").empty());
  EXPECT_TRUE(StaticSite(root_ / "assets").empty());
  EXPECT_EQ(StaticSite().Find("/"), nullptr);
  EXPECT_FALSE(StaticSite(root_).empty());
}

TEST_F(StaticSiteTest, TheTagChangesWithTheFile) {
  const std::string before = StaticSite(root_).Find("/")->etag;
  EXPECT_EQ(StaticSite(root_).Find("/")->etag, before);
  Write(root_ / "index.html", "<html lang>");
  EXPECT_NE(StaticSite(root_).Find("/")->etag, before);
}

TEST(OriginAllowed, OnlyThePageOfThisGatewayAndProgramsWithoutOne) {
  EXPECT_TRUE(OriginAllowed("", "robot:8090"));
  EXPECT_TRUE(OriginAllowed("http://robot:8090", "robot:8090"));
  EXPECT_TRUE(OriginAllowed("https://Robot.example", "robot.example"));
  EXPECT_FALSE(OriginAllowed("https://elsewhere.example", "robot:8090"));
  EXPECT_FALSE(OriginAllowed("http://robot:9000", "robot:8090"));
  EXPECT_FALSE(OriginAllowed("http://robot:8090.elsewhere.example", "robot:8090"));
  EXPECT_FALSE(OriginAllowed("null", "robot:8090"));
}

TEST(HostAllowed, AddressesAndLocalhostWithoutBeingAsked) {
  for (const std::string host : {"192.168.1.63:8090", "192.168.1.63", "127.0.0.1:8090", "0.0.0.0:8090",
                                 "localhost:8090", "LocalHost", "[::1]:8090", "[fd7a:115c:a1e0::1]"}) {
    EXPECT_TRUE(HostAllowed(host, {})) << host;
  }
}

TEST(HostAllowed, ANameOnlyWhenItIsListed) {
  const std::vector<std::string> names{"raspberrypi4", "station.local"};
  EXPECT_FALSE(HostAllowed("raspberrypi4:8090", {}));
  EXPECT_TRUE(HostAllowed("raspberrypi4:8090", names));
  EXPECT_TRUE(HostAllowed("RaspberryPi4", names));
  EXPECT_TRUE(HostAllowed("station.local:8090", names));
  EXPECT_FALSE(HostAllowed("station", names));
}

TEST(HostAllowed, NoNameThatOnlyLooksLikeOne) {
  const std::vector<std::string> names{"raspberrypi4"};
  for (const std::string host :
       {"", ":8090", "elsewhere.example:8090", "192.168.1.63.elsewhere.example:8090", "localhost.elsewhere.example",
        "raspberrypi4.elsewhere.example:8090", "elsewhere.example:raspberrypi4", "192.168.1", "[::1", "[]:8090",
        "[elsewhere.example]:8090", "[::1].elsewhere.example:8090", "[192.168.1.63]", "::1"}) {
    EXPECT_FALSE(HostAllowed(host, names)) << host;
  }
}

}  // namespace
}  // namespace hexapod::gateway

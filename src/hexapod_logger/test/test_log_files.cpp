#include <gtest/gtest.h>
#include <stdlib.h>
#include <sys/resource.h>

#include <chrono>
#include <csignal>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

#include "hexapod_logger/log_files.h"
#include "moment.h"

namespace hexapod::logger {
namespace {

namespace fs = std::filesystem;
using namespace std::chrono_literals;
using test::After;

constexpr std::uintmax_t kFile = 10'000;

class LogFilesTest : public testing::Test {
 protected:
  void SetUp() override {
    std::string name = (fs::temp_directory_path() / "hexapod_log_XXXXXX").string();
    ASSERT_NE(mkdtemp(name.data()), nullptr);
    directory_ = name;
  }
  void TearDown() override { fs::remove_all(directory_); }

  static LogLimits Limits() {
    return {.file_bytes = kFile, .total_bytes = 5 * kFile, .min_free_bytes = 0, .file_age = 24h, .keep = 720h};
  }

  [[nodiscard]] std::vector<fs::path> Files() const {
    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(directory_)) {
      files.push_back(entry.path());
    }
    std::ranges::sort(files);
    return files;
  }

  static std::vector<std::string> LinesOf(const fs::path& t_file) {
    std::ifstream file(t_file);
    std::vector<std::string> lines;
    for (std::string line; std::getline(file, line);) {
      lines.push_back(line);
    }
    return lines;
  }

  [[nodiscard]] std::uintmax_t Total() const {
    std::uintmax_t total = 0;
    for (const auto& file : Files()) {
      total += fs::file_size(file);
    }
    return total;
  }

  fs::path directory_;
};

TEST_F(LogFilesTest, BeginsEachFileWithAHeader) {
  LogFiles log(directory_ / "new" / "folder", Limits(), "run");
  log.Write("one", After(0ms));
  log.Write("two", After(1ms));
  log.Flush(After(1ms));
  EXPECT_EQ(log.file(), "hexapod-20261230T140200000Z.jsonl");
  const auto lines = LinesOf(directory_ / "new" / "folder" / log.file());
  ASSERT_EQ(lines.size(), 3U);
  EXPECT_EQ(Json::parse(lines[0])["kind"], "file");
  EXPECT_EQ(Json::parse(lines[0])["run"], "run");
  EXPECT_EQ(lines[2], "two");
  EXPECT_EQ(log.problem(), "");
}

TEST_F(LogFilesTest, NoFileGrowsPastItsSizeAndAllTogetherStayBelowTheirs) {
  LogFiles log(directory_, Limits(), "run");
  const std::string line(999, 'x');
  for (int i = 0; i < 200; ++i) {
    log.Write(line, After(i * 10ms));
    log.Flush(After(i * 10ms));
    ASSERT_LE(Total(), Limits().total_bytes) << i;
  }
  const auto files = Files();
  EXPECT_GE(files.size(), 4U) << "it keeps what it may";
  for (const auto& file : files) {
    EXPECT_LE(fs::file_size(file), kFile);
  }
  EXPECT_EQ(files.back().filename(), log.file()) << "the oldest went";
  EXPECT_EQ(log.lost(), 0U);
}

TEST_F(LogFilesTest, AnOldFileIsFollowedByTheNext) {
  LogFiles log(directory_, Limits(), "run");
  log.Write("one", After(0ms));
  log.Write("two", After(23h));
  EXPECT_EQ(Files().size(), 1U);
  log.Write("three", After(24h));
  EXPECT_EQ(Files().size(), 2U);
}

TEST_F(LogFilesTest, DeletesWhatIsTooOldAndNothingThatIsNotItsOwn) {
  const auto old = fs::file_time_type::clock::now() - 24h * 60;
  std::vector<fs::path> mine;
  for (const char* name : {"hexapod-20200101T000000000Z.jsonl", "hexapod-notes.jsonl", "hexapod-20200101.jsonl",
                           "holiday.jpg", "hexapod-20200101T000000000Z.jsonl.bak"}) {
    std::ofstream(directory_ / name) << std::string(100'000, 'x');
    fs::last_write_time(directory_ / name, old);
  }
  LogFiles log(directory_, Limits(), "run");
  log.Write("one", Now());
  EXPECT_FALSE(fs::exists(directory_ / "hexapod-20200101T000000000Z.jsonl"));
  for (const char* name :
       {"hexapod-notes.jsonl", "hexapod-20200101.jsonl", "holiday.jpg", "hexapod-20200101T000000000Z.jsonl.bak"}) {
    EXPECT_TRUE(fs::exists(directory_ / name)) << name;
  }
}

// A node that is started again and again leaves many files with nothing in them.
TEST_F(LogFilesTest, ManySmallFilesCountWithTheirBlocks) {
  for (int i = 0; i < 100; ++i) {
    LogFiles log(directory_, Limits(), "run");
    log.Write("one", After(i * 1s));
  }
  EXPECT_LE(Files().size(), 11U);
}

TEST_F(LogFilesTest, TwoRunsInOneMillisecondDoNotWriteOverEachOther) {
  LogFiles one(directory_, Limits(), "one");
  LogFiles two(directory_, Limits(), "two");
  one.Write("1", After(0ms));
  two.Write("2", After(0ms));
  EXPECT_EQ(Files().size(), 2U);
}

// A folder that cannot be made, even by root: its parent is a file.
TEST_F(LogFilesTest, SaysWhyItCannotWriteAndGoesOnWhenItCan) {
  const fs::path in_the_way = directory_ / "file";
  std::ofstream(in_the_way) << "x";
  LogFiles log(in_the_way / "log", Limits(), "run");
  log.Write("lost", After(0ms));
  log.Write("lost", After(1s));
  EXPECT_NE(log.problem().find("file/log"), std::string::npos) << log.problem();
  EXPECT_EQ(log.file(), "");
  EXPECT_EQ(log.lost(), 2U);

  fs::remove(in_the_way);
  log.Write("lost", After(4900ms));
  EXPECT_EQ(log.lost(), 3U) << "it does not try all the time";
  log.Write("kept", After(5s));
  EXPECT_EQ(log.problem(), "");
  log.Flush(After(5s));
  const auto lines = LinesOf(in_the_way / "log" / log.file());
  ASSERT_EQ(lines.size(), 2U);
  EXPECT_EQ(Json::parse(lines[0])["lost"], 3) << "the file says what is missing before it";
}

// As a full disk does it: the system takes a part and then refuses.
TEST_F(LogFilesTest, ADiskThatRefusesInTheMiddleIsNoticed) {
  rlimit before{};
  ASSERT_EQ(getrlimit(RLIMIT_FSIZE, &before), 0);
  const auto handler = std::signal(SIGXFSZ, SIG_IGN);
  LogFiles log(directory_, Limits(), "run");
  log.Write("kept", After(0ms));
  log.Flush(After(0ms));
  rlimit little = before;
  little.rlim_cur = 1000;
  ASSERT_EQ(setrlimit(RLIMIT_FSIZE, &little), 0);
  for (int i = 0; i < 5; ++i) {
    log.Write(std::string(400, 'x'), After(1s));
  }
  log.Flush(After(1s));
  const std::string problem = log.problem();
  const auto lost = log.lost();
  setrlimit(RLIMIT_FSIZE, &before);
  static_cast<void>(std::signal(SIGXFSZ, handler));
  EXPECT_NE(problem, "");
  EXPECT_EQ(lost, 5U);
  log.Write("again", After(7s));
  EXPECT_EQ(log.problem(), "");
  EXPECT_EQ(Files().size(), 2U) << "not into the file that may end in half a line";
}

// A disk that stays full is tried every five seconds, for days perhaps.
TEST_F(LogFilesTest, AFileThatCannotEvenBeBegunIsNotLeftBehind) {
  rlimit before{};
  ASSERT_EQ(getrlimit(RLIMIT_FSIZE, &before), 0);
  const auto handler = std::signal(SIGXFSZ, SIG_IGN);
  rlimit none = before;
  none.rlim_cur = 0;
  ASSERT_EQ(setrlimit(RLIMIT_FSIZE, &none), 0);
  LogFiles log(directory_, Limits(), "run");
  log.Write("lost", After(0ms));
  log.Write("lost", After(6s));
  const std::string problem = log.problem();
  const auto left = Files().size();
  setrlimit(RLIMIT_FSIZE, &before);
  static_cast<void>(std::signal(SIGXFSZ, handler));
  EXPECT_NE(problem, "");
  EXPECT_EQ(left, 0U);
  log.Write("kept", After(12s));
  EXPECT_EQ(log.problem(), "");
  EXPECT_EQ(Files().size(), 1U);
}

TEST_F(LogFilesTest, LeavesTheDiskItsFreeSpace) {
  LogLimits limits = Limits();
  limits.min_free_bytes = std::numeric_limits<std::uintmax_t>::max();
  LogFiles log(directory_, limits, "run");
  log.Write("one", After(0ms));
  EXPECT_NE(log.problem().find("left on the disk"), std::string::npos) << log.problem();
  EXPECT_TRUE(Files().empty());
}

TEST_F(LogFilesTest, RefusesLimitsThatMakeNoSense) {
  const auto with = [this](const auto& t_change) {
    LogLimits limits = Limits();
    t_change(limits);
    return LogFiles(directory_, limits, "run");
  };
  EXPECT_THROW(LogFiles("", Limits(), "run"), std::invalid_argument);
  EXPECT_THROW(with([](LogLimits& t_limits) { t_limits.total_bytes = kFile; }), std::invalid_argument);
  EXPECT_THROW(with([](LogLimits& t_limits) { t_limits.file_bytes = 0; }), std::invalid_argument);
  EXPECT_THROW(with([](LogLimits& t_limits) { t_limits.file_age = 0h; }), std::invalid_argument);
  EXPECT_THROW(with([](LogLimits& t_limits) { t_limits.keep = 0h; }), std::invalid_argument);
}

}  // namespace
}  // namespace hexapod::logger

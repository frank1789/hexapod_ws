/**
 * @file test_child_process.cpp
 * @brief A program started and fed through a pipe.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "hexapod_perception/child_process.h"

namespace {

using hexapod::perception::ChildProcess;
using std::chrono_literals::operator""ms;

/** @brief More than a pipe holds, so a write of it has to wait for the reader. */
constexpr std::size_t kMoreThanAPipeHolds{300000};
/** @brief A prime, so that the pattern does not line up with any buffer. */
constexpr std::size_t kPatternLength{251};

/** @brief As the node does: a write into a program that has gone must fail, not kill. */
class ChildProcessTest : public ::testing::Test {
 protected:
  void SetUp() override { std::signal(SIGPIPE, SIG_IGN); }
};

TEST_F(ChildProcessTest, TheProgramReceivesEveryByteInOrder) {
  const std::string path = ::testing::TempDir() + "child_process_received.bin";
  std::remove(path.c_str());

  std::vector<std::uint8_t> sent(kMoreThanAPipeHolds);
  for (std::size_t index = 0; index < sent.size(); ++index) {
    sent[index] = static_cast<std::uint8_t>(index % kPatternLength);
  }
  {
    ChildProcess program{{"sh", "-c", "cat > '" + path + "'"}};
    program.Write(sent);
    EXPECT_EQ(program.Close(5000ms), 0);
  }

  std::ifstream file{path, std::ios::binary};
  const std::vector<char> read{std::istreambuf_iterator<char>{file}, std::istreambuf_iterator<char>{}};
  ASSERT_EQ(read.size(), sent.size());
  EXPECT_TRUE(std::equal(sent.begin(), sent.end(), read.begin(),
                         [](const std::uint8_t t_sent, const char t_read) {
                           return t_sent == static_cast<std::uint8_t>(t_read);
                         }));
  std::remove(path.c_str());
}

TEST_F(ChildProcessTest, CloseReportsWhatTheProgramExitedWith) {
  ChildProcess program{{"sh", "-c", "cat > /dev/null; exit 7"}};
  EXPECT_EQ(program.Close(5000ms), 7);
  // Asking again answers the same, without waiting for anything.
  EXPECT_EQ(program.Close(0ms), 7);
}

TEST_F(ChildProcessTest, WritingToAProgramThatHasGoneFails) {
  ChildProcess program{{"sh", "-c", "exit 0"}};
  const std::vector<std::uint8_t> bytes(1 << 20);
  // The program may still be exiting on the first try: keep writing until the
  // pipe has no reader, which it must have within the patience of the test.
  const auto deadline = std::chrono::steady_clock::now() + 5000ms;
  bool failed = false;
  while (!failed && std::chrono::steady_clock::now() < deadline) {
    try {
      program.Write(bytes);
      std::this_thread::sleep_for(10ms);
    } catch (const std::runtime_error&) {
      failed = true;
    }
  }
  EXPECT_TRUE(failed);
}

TEST_F(ChildProcessTest, AProgramThatDoesNotStopIsKilled) {
  ChildProcess program{{"sh", "-c", "exec sleep 60 < /dev/null"}};
  const auto before = std::chrono::steady_clock::now();
  EXPECT_FALSE(program.Close(100ms).has_value());
  EXPECT_LT(std::chrono::steady_clock::now() - before, 5000ms);
}

TEST_F(ChildProcessTest, WritingAfterCloseFails) {
  ChildProcess program{{"cat"}};
  program.Close(5000ms);
  const std::vector<std::uint8_t> bytes(8);
  EXPECT_THROW(program.Write(bytes), std::runtime_error);
}

TEST_F(ChildProcessTest, AProgramThatDoesNotExistIsAnError) {
  EXPECT_THROW((ChildProcess{{"hexapod-no-such-program"}}), std::runtime_error);
  EXPECT_THROW((ChildProcess{{}}), std::invalid_argument);
}

}  // namespace

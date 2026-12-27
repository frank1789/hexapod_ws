/**
 * @file child_process.cc
 * @brief A program this one started, fed through its standard input.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_perception/child_process.h"

#include <fcntl.h>
#include <signal.h>  // NOLINT(modernize-deprecated-headers): kill and sigset_t are POSIX, not <csignal>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <cstddef>
#include <stdexcept>
#include <system_error>
#include <thread>
#include <utility>

// POSIX leaves the declaration of the environment to the program, and it is
// what it is: a global that is not const.
// NOLINTNEXTLINE(readability-redundant-declaration,cppcoreguidelines-avoid-non-const-global-variables)
extern char** environ;

namespace hexapod::perception {

namespace {

constexpr std::chrono::milliseconds kPoll{20};
constexpr std::chrono::milliseconds kPatienceWhenDestroyed{5000};

std::string Reason(const int t_error) { return std::generic_category().message(t_error); }

/** @brief What the program exited with, when it has; empty for a signal. */
std::optional<int> ExitCode(const int t_status) {
  if (WIFEXITED(t_status)) {
    return WEXITSTATUS(t_status);
  }
  return std::nullopt;
}

}  // namespace

ChildProcess::ChildProcess(std::vector<std::string> t_command) {
  if (t_command.empty() || t_command.front().empty()) {
    throw std::invalid_argument("there is no program to start");
  }

  std::array<int, 2> ends{};
  // O_CLOEXEC keeps both ends out of every other program started from here;
  // the one below gets its copy of the reading end through dup2.
  if (::pipe2(ends.data(), O_CLOEXEC) != 0) {
    throw std::runtime_error("no pipe for " + t_command.front() + ": " + Reason(errno));
  }
  const int reading = ends[0];
  const int writing = ends[1];

  std::vector<char*> arguments;
  arguments.reserve(t_command.size() + 1);
  for (auto& argument : t_command) {
    arguments.push_back(argument.data());
  }
  arguments.push_back(nullptr);

  posix_spawn_file_actions_t actions{};
  posix_spawnattr_t attributes{};
  posix_spawn_file_actions_init(&actions);
  posix_spawnattr_init(&attributes);
  posix_spawn_file_actions_adddup2(&actions, reading, STDIN_FILENO);

  // This process ignores SIGPIPE; the program must not inherit that, or it
  // would write for ever into a connection that has gone.
  sigset_t defaults{};
  sigemptyset(&defaults);
  sigaddset(&defaults, SIGPIPE);
  posix_spawnattr_setsigdefault(&attributes, &defaults);
  posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETSIGDEF);

  pid_t process{-1};
  const int failure = ::posix_spawnp(&process, arguments.front(), &actions, &attributes, arguments.data(), environ);
  posix_spawn_file_actions_destroy(&actions);
  posix_spawnattr_destroy(&attributes);
  ::close(reading);
  if (failure != 0) {
    ::close(writing);
    throw std::runtime_error(t_command.front() + " could not be started: " + Reason(failure));
  }
  process_ = process;
  input_ = writing;
}

ChildProcess::~ChildProcess() {
  try {
    Close(kPatienceWhenDestroyed);
  } catch (...) {  // NOLINT(bugprone-empty-catch): a destructor has nobody to tell
  }
}

void ChildProcess::Write(const std::span<const std::uint8_t> t_bytes) const {
  if (input_ < 0) {
    throw std::runtime_error("the program's input is closed");
  }
  std::size_t written{0};
  while (written < t_bytes.size()) {
    const auto rest = t_bytes.subspan(written);
    const auto count = ::write(input_, rest.data(), rest.size());
    if (count > 0) {
      written += static_cast<std::size_t>(count);
    } else if (count < 0 && errno == EPIPE) {
      throw std::runtime_error("the program closed its input");
    } else if (count < 0 && errno != EINTR) {
      throw std::runtime_error("writing to the program failed: " + Reason(errno));
    }
  }
}

std::optional<int> ChildProcess::Close(const std::chrono::milliseconds t_patience) {
  if (input_ >= 0) {
    ::close(input_);
    input_ = -1;
  }
  if (process_ < 0) {
    return status_;
  }

  const auto deadline = std::chrono::steady_clock::now() + t_patience;
  int status{0};
  for (;;) {
    const auto done = ::waitpid(process_, &status, WNOHANG);
    if (done == process_) {
      break;
    }
    if (done < 0 && errno != EINTR) {
      // Somebody else collected it: there is no status left to read.
      process_ = -1;
      return status_;
    }
    if (std::chrono::steady_clock::now() >= deadline) {
      ::kill(process_, SIGKILL);
      while (::waitpid(process_, &status, 0) < 0 && errno == EINTR) {
      }
      break;
    }
    std::this_thread::sleep_for(kPoll);
  }
  process_ = -1;
  status_ = ExitCode(status);
  return status_;
}

}  // namespace hexapod::perception

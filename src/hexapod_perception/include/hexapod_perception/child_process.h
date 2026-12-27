/**
 * @file child_process.h
 * @brief A program this one started, fed through its standard input.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_PERCEPTION_CHILD_PROCESS_H_
#define HEXAPOD_PERCEPTION_CHILD_PROCESS_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace hexapod::perception {

/**
 * @brief Starts a program found on the PATH and owns the pipe into it.
 *
 * The program keeps this one's standard output and error. Writing to one that
 * has gone raises SIGPIPE, which ends a process that has not said otherwise:
 * whoever uses this class ignores that signal first, and the write then fails
 * with an exception instead.
 */
class ChildProcess {
 public:
  /**
   * @param t_command the program and its arguments
   * @throws std::invalid_argument if the command is empty
   * @throws std::runtime_error if the pipe or the program could not be started
   */
  explicit ChildProcess(std::vector<std::string> t_command);

  /** @brief Closes the input and waits for the program, as Close() does. */
  ~ChildProcess();

  ChildProcess(const ChildProcess&) = delete;
  ChildProcess& operator=(const ChildProcess&) = delete;
  ChildProcess(ChildProcess&&) = delete;
  ChildProcess& operator=(ChildProcess&&) = delete;

  /**
   * @brief Hand all the bytes to the program, waiting while it is busy.
   *
   * @throws std::runtime_error if the program closed its input or the write failed
   */
  void Write(std::span<const std::uint8_t> t_bytes) const;

  /**
   * @brief Close the input and wait for the program to finish what it has.
   *
   * @param t_patience how long to wait before the program is killed
   * @return what the program exited with; empty if it was ended by a signal,
   *         this one's included
   */
  std::optional<int> Close(std::chrono::milliseconds t_patience);

 private:
  int process_{-1};
  int input_{-1};
  std::optional<int> status_;
};

}  // namespace hexapod::perception

#endif  // HEXAPOD_PERCEPTION_CHILD_PROCESS_H_

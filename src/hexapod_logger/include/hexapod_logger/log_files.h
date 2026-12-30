/**
 * @file log_files.h
 * @brief Writes the lines to files that take each other's place, and never fills the disk.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_LOGGER_LOG_FILES_H_
#define HEXAPOD_LOGGER_LOG_FILES_H_

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "hexapod_logger/line.h"

namespace hexapod::logger {

struct LogLimits {
  std::uintmax_t file_bytes{};     /**< a file that would grow past this is followed by the next */
  std::uintmax_t total_bytes{};    /**< of all files together, the one being written included */
  std::uintmax_t min_free_bytes{}; /**< nothing is written while the disk has less left */
  std::chrono::hours file_age{};   /**< a file older than this is followed by the next */
  std::chrono::hours keep{};       /**< a file nobody wrote to for this long is deleted */
};

/**
 * @brief The files of the log: `hexapod-20261230T140203123Z.jsonl`, by the time each was begun.
 *
 * It never throws once it is made. When a line cannot be written it is counted as lost, problem()
 * says why, and a new file is tried every kRetry: the folder may come back. Whoever owns this has
 * to say problem() aloud.
 *
 * The oldest files make room before a new one is begun, so all of them together stay below
 * `total_bytes`. It deletes only files whose names it could have given. If it cannot delete, it
 * does not write.
 */
class LogFiles {
 public:
  static constexpr std::chrono::seconds kRetry{5};

  /**
   * @throws std::invalid_argument on limits that make no sense: the total has to hold two files,
   * so that there is always one before the one being written
   */
  LogFiles(std::filesystem::path t_directory, const LogLimits& t_limits, std::string t_run);

  /** @brief Write one line; its end is added here. */
  void Write(std::string_view t_line, const Moment& t_now);

  /** @brief Hand what was written to the system, and look at the space that is left. */
  void Flush(const Moment& t_now);

  /** @brief Why lines are being lost now; empty while they are written. */
  [[nodiscard]] const std::string& problem() const noexcept { return problem_; }

  /** @brief The name of the file being written, empty when there is none. */
  [[nodiscard]] std::string file() const { return file_ ? path_.filename().string() : ""; }

  /** @brief Lines no file took, since the start. */
  [[nodiscard]] std::uint64_t lost() const noexcept { return lost_; }

 private:
  struct Closer {
    void operator()(std::FILE* t_file) const noexcept;
  };

  bool Open(const Moment& t_now);
  bool MakeRoom(WallTime t_now);
  bool HasSpace();
  void Close(const Moment& t_now);
  void Fail(std::string t_problem, const Moment& t_now);

  std::filesystem::path directory_;
  LogLimits limits_;
  std::string run_;

  std::filesystem::path path_;
  std::unique_ptr<std::FILE, Closer> file_;
  std::uintmax_t written_{};
  std::uint64_t unflushed_{}; /**< lines the system has not taken yet */
  SteadyTime begun_{};
  std::optional<SteadyTime> failed_;
  std::string problem_;
  std::uint64_t lost_{};
  std::uint64_t lost_told_{};
};

}  // namespace hexapod::logger

#endif  // HEXAPOD_LOGGER_LOG_FILES_H_

/**
 * @file log_files.cc
 * @brief Writes the lines to files that take each other's place, and never fills the disk.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_logger/log_files.h"

#include <algorithm>
#include <cerrno>
#include <format>
#include <stdexcept>
#include <system_error>
#include <utility>
#include <vector>

namespace hexapod::logger {

namespace fs = std::filesystem;

namespace {

constexpr std::string_view kPrefix{"hexapod-"};
constexpr std::string_view kSuffix{".jsonl"};
/** @brief 20261230T140203123Z */
constexpr std::size_t kStampLength{19};

/** @brief What a file takes of the disk at least, so that many tiny ones count as well. */
constexpr std::uintmax_t kBlock{4096};

constexpr std::uintmax_t kMegabyte{1'000'000};

std::string NameAt(const WallTime t_time) {
  std::string stamp = FormatUtc(t_time);
  std::erase_if(stamp, [](const char t_char) { return t_char == '-' || t_char == ':' || t_char == '.'; });
  return std::format("{}{}{}", kPrefix, stamp, kSuffix);
}

bool IsOurs(const std::string& t_name) {
  if (t_name.size() != kPrefix.size() + kStampLength + kSuffix.size() || !t_name.starts_with(kPrefix) ||
      !t_name.ends_with(kSuffix)) {
    return false;
  }
  const auto stamp = std::string_view{t_name}.substr(kPrefix.size(), kStampLength);
  return std::ranges::all_of(
      stamp, [](const char t_char) { return (t_char >= '0' && t_char <= '9') || t_char == 'T' || t_char == 'Z'; });
}

struct OldFile {
  fs::path path;
  std::uintmax_t bytes{};
  fs::file_time_type written;
};

/** @brief The files of the log, the oldest first. */
std::vector<OldFile> FilesIn(const fs::path& t_directory, std::error_code& t_error) {
  std::vector<OldFile> files;
  fs::directory_iterator entry{t_directory, t_error};
  while (!t_error && entry != fs::directory_iterator{}) {
    std::error_code gone;
    if (IsOurs(entry->path().filename().string()) && entry->is_regular_file(gone)) {
      const auto bytes = entry->file_size(gone);
      const auto written = entry->last_write_time(gone);
      if (!gone) {
        files.push_back({.path = entry->path(), .bytes = std::max(bytes, kBlock), .written = written});
      }
    }
    entry.increment(t_error);
  }
  std::ranges::sort(files, {}, &OldFile::path);
  return files;
}

std::string LastError() { return std::error_code{errno, std::generic_category()}.message(); }

}  // namespace

void LogFiles::Closer::operator()(std::FILE* t_file) const noexcept {
  // Only for a file that already failed, or the end of the program: Close() looks at the answer.
  static_cast<void>(std::fclose(t_file));  // NOLINT(cppcoreguidelines-owning-memory)
}

LogFiles::LogFiles(fs::path t_directory, const LogLimits& t_limits, std::string t_run)
    : directory_{std::move(t_directory)}, limits_{t_limits}, run_{std::move(t_run)} {
  if (directory_.empty()) {
    throw std::invalid_argument("the log needs a directory");
  }
  if (limits_.file_bytes < kBlock || limits_.total_bytes / 2 < limits_.file_bytes) {
    throw std::invalid_argument("the files of the log need room for two of them, of 4096 bytes at least");
  }
  if (limits_.file_age <= std::chrono::hours::zero() || limits_.keep <= std::chrono::hours::zero()) {
    throw std::invalid_argument("the ages of the files of the log must be above zero");
  }
}

void LogFiles::Write(const std::string_view t_line, const Moment& t_now) {
  const auto bytes = t_line.size() + 1;
  if (file_ && (written_ + bytes > limits_.file_bytes || t_now.steady - begun_ >= limits_.file_age)) {
    Close(t_now);
  }
  if (!file_ && !Open(t_now)) {
    ++lost_;
    return;
  }
  ++unflushed_;
  if (std::fwrite(t_line.data(), 1, t_line.size(), file_.get()) != t_line.size() ||
      std::fputc('\n', file_.get()) == EOF) {
    Fail(std::format("{}: {}", path_.string(), LastError()), t_now);
    return;
  }
  written_ += bytes;
}

void LogFiles::Flush(const Moment& t_now) {
  if (!file_) {
    return;
  }
  if (std::fflush(file_.get()) != 0) {
    Fail(std::format("{}: {}", path_.string(), LastError()), t_now);
    return;
  }
  unflushed_ = 0;
  if (!HasSpace()) {
    Fail(std::move(problem_), t_now);
  }
}

void LogFiles::Close(const Moment& t_now) {
  if (std::fclose(file_.release()) != 0) {  // NOLINT(cppcoreguidelines-owning-memory)
    Fail(std::format("{}: {}", path_.string(), LastError()), t_now);
  }
  unflushed_ = 0;
}

void LogFiles::Fail(std::string t_problem, const Moment& t_now) {
  problem_ = std::move(t_problem);
  failed_ = t_now.steady;
  lost_ += std::exchange(unflushed_, 0);
  file_.reset();
}

bool LogFiles::HasSpace() {
  std::error_code error;
  const auto space = fs::space(directory_, error);
  if (error) {
    problem_ = std::format("{}: {}", directory_.string(), error.message());
    return false;
  }
  if (space.available < limits_.min_free_bytes) {
    problem_ = std::format("{}: only {} MB left on the disk, and {} are to stay free", directory_.string(),
                           space.available / kMegabyte, limits_.min_free_bytes / kMegabyte);
    return false;
  }
  return true;
}

bool LogFiles::MakeRoom(const WallTime t_now) {
  std::error_code error;
  const std::vector<OldFile> files = FilesIn(directory_, error);
  if (error) {
    problem_ = std::format("{}: {}", directory_.string(), error.message());
    return false;
  }
  const auto too_old = std::chrono::file_clock::from_sys(t_now) - limits_.keep;
  std::uintmax_t total = limits_.file_bytes;
  for (const OldFile& file : files) {
    total += file.bytes;
  }
  for (const OldFile& file : files) {
    if (total <= limits_.total_bytes && file.written >= too_old) {
      continue;
    }
    if (!fs::remove(file.path, error) && error) {
      problem_ = std::format("{} cannot be deleted, and the log would outgrow its limit: {}", file.path.string(),
                             error.message());
      return false;
    }
    total -= file.bytes;
  }
  return true;
}

bool LogFiles::Open(const Moment& t_now) {
  if (failed_ && t_now.steady - *failed_ < kRetry) {
    return false;
  }
  failed_ = t_now.steady;
  std::error_code error;
  fs::create_directories(directory_, error);
  if (error) {
    problem_ = std::format("{}: {}", directory_.string(), error.message());
    return false;
  }
  if (!MakeRoom(t_now.wall) || !HasSpace()) {
    return false;
  }
  // Two files may be begun within a millisecond, by two runs or by a clock that was set back.
  path_ = directory_ / NameAt(t_now.wall);
  for (int next = 1; fs::exists(path_, error); ++next) {
    path_ = directory_ / NameAt(t_now.wall + std::chrono::milliseconds{next});
  }
  file_.reset(std::fopen(path_.c_str(), "wx"));  // NOLINT(cppcoreguidelines-owning-memory)
  if (!file_) {
    problem_ = std::format("{}: {}", path_.string(), LastError());
    return false;
  }
  const std::string header = EncodeFileHeader(run_, lost_ - lost_told_, t_now.wall) + "\n";
  if (std::fwrite(header.data(), 1, header.size(), file_.get()) != header.size() || std::fflush(file_.get()) != 0) {
    Fail(std::format("{}: {}", path_.string(), LastError()), t_now);
    // Tried again every few seconds: a disk that stays full must not fill with empty files.
    fs::remove(path_, error);
    return false;
  }
  lost_told_ = lost_;
  written_ = header.size();
  begun_ = t_now.steady;
  failed_.reset();
  problem_.clear();
  return true;
}

}  // namespace hexapod::logger

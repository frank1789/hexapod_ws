/**
 * @file points_file.h
 * @brief The point cloud of the room: one file, read again whenever it is another one.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GATEWAY_POINTS_FILE_H_
#define HEXAPOD_GATEWAY_POINTS_FILE_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

#include "hexapod_gateway/static_site.h"

namespace hexapod::gateway {

/** @brief The checksum of gzip, which `zlib.crc32` of Python gives as well. */
[[nodiscard]] std::uint32_t Crc32(std::string_view t_bytes);

/**
 * @brief Why these bytes are no file of points, format PTS1 of doc/points-from-camera.md; nothing when they are.
 */
[[nodiscard]] std::optional<std::string> WhyNoPoints(std::string_view t_bytes);

/**
 * @brief A `.pts` of tools/splat with its `.json`, and its `.pts.gz`, at two fixed addresses.
 *
 * What a client asks for is compared with the two addresses and never becomes a path. A file
 * that is no point cloud, disagrees with its own header or is above the limit is not served at all.
 *
 * The sheet and the compressed copy are made with one `.pts`. One that carries the checksum of
 * another is left out: it would give these points the age of others.
 *
 * Refresh() belongs to one thread, the rest may be called from any.
 */
class PointsFile {
 public:
  static constexpr std::string_view kAddress = "/points.pts";
  static constexpr std::string_view kSheetAddress = "/points.json";
  static constexpr std::uint32_t kMostPoints = 1'000'000;

  /** @brief What became of the file, in words for the log. */
  struct Report {
    bool is_served{};
    std::string words;
  };

  /** @brief Names the `.pts`. It is not looked at before Refresh(). */
  explicit PointsFile(std::filesystem::path t_file);

  /** @brief Look at the files, and read them if one is not what it was. Returns whether it read. */
  bool Refresh();

  /** @brief What is behind an address now; null when there is nothing. It stays whole while it is held. */
  [[nodiscard]] std::shared_ptr<const Asset> Find(std::string_view t_address) const;

  [[nodiscard]] Report report() const;

 private:
  static constexpr std::size_t kTraceNumbers = 6;
  /** @brief What changes with a file: its number, size and times. All zero when it is not there. */
  using Trace = std::array<std::int64_t, kTraceNumbers>;
  using Traces = std::array<Trace, 3>;

  [[nodiscard]] static Trace TraceOf(const std::filesystem::path& t_file);
  void Read();

  std::filesystem::path file_;
  std::filesystem::path compressed_;
  std::filesystem::path sheet_;
  std::optional<Traces> seen_;

  mutable std::mutex mutex_;  // for what follows
  std::shared_ptr<const Asset> points_asset_;
  std::shared_ptr<const Asset> sheet_asset_;
  Report report_;
};

}  // namespace hexapod::gateway

#endif  // HEXAPOD_GATEWAY_POINTS_FILE_H_

/**
 * @file points_file.cc
 * @brief The point cloud of the room: one file, read again whenever it is another one.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gateway/points_file.h"

#include <sys/stat.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <fstream>
#include <nlohmann/json.hpp>
#include <utility>

namespace hexapod::gateway {

namespace {

constexpr std::string_view kMagic = "PTS1";
constexpr std::size_t kHeaderBytes = 64;
constexpr std::size_t kHeaderSizeAt = 4;
constexpr std::size_t kCountAt = 8;
constexpr std::size_t kIsMadeUpAt = 12;
constexpr std::size_t kBoxAt = 16;  // three numbers of its corner, then three of its size
constexpr std::size_t kSizeAt = 28;
constexpr std::size_t kGapAt = 40;
constexpr std::size_t kWord = 4;
constexpr std::size_t kBytesOfAPoint = 9;
constexpr std::size_t kLongestFile = kHeaderBytes + kBytesOfAPoint * PointsFile::kMostPoints;
constexpr std::size_t kLongestSheet = 65536;
// The room shows in it: a browser shall keep no copy.
constexpr std::string_view kCacheControl = "no-store";

constexpr std::string_view kGzipMagic = "\x1f\x8b";
constexpr std::size_t kGzipShortest = 18;
constexpr std::size_t kGzipTrailer = 8;  // the checksum and the length of what is packed

constexpr unsigned kByteBits = 8;
constexpr std::uint32_t kByteMask = 0xFF;

constexpr std::size_t kByteValues = 256;

constexpr std::array<std::uint32_t, kByteValues> CrcTable() {
  constexpr std::uint32_t kPolynomial = 0xEDB88320;
  std::array<std::uint32_t, kByteValues> table{};
  for (std::uint32_t byte = 0; byte < table.size(); ++byte) {
    std::uint32_t value = byte;
    for (unsigned bit = 0; bit < kByteBits; ++bit) {
      value = (value & 1U) != 0U ? (value >> 1U) ^ kPolynomial : value >> 1U;
    }
    table.at(byte) = value;
  }
  return table;
}

// Little-endian, whatever this machine is.
std::uint32_t WordAt(const std::string_view t_bytes, const std::size_t t_at) {
  std::uint32_t word = 0;
  for (std::size_t byte = kWord; byte-- > 0;) {
    word = word << kByteBits | static_cast<std::uint8_t>(t_bytes.at(t_at + byte));
  }
  return word;
}

float NumberAt(const std::string_view t_bytes, const std::size_t t_at) {
  return std::bit_cast<float>(WordAt(t_bytes, t_at));
}

// The whole of a plain file of at most so many bytes; nothing when it is none. The size is asked first, and a
// file that grows meanwhile is cut off: it is looked at again, because its trace is another one.
std::optional<std::string> ReadUpTo(const std::filesystem::path& t_file, const std::size_t t_most) {
  std::error_code error;
  if (!std::filesystem::is_regular_file(t_file, error)) {
    return std::nullopt;
  }
  const std::uintmax_t size = std::filesystem::file_size(t_file, error);
  if (error || size > t_most) {
    return std::nullopt;
  }
  std::string bytes(size, '\0');
  std::ifstream stream(t_file, std::ios::binary);
  if (!stream.read(bytes.data(), static_cast<std::streamsize>(size))) {
    return std::nullopt;
  }
  return bytes;
}

bool IsPacked(const std::string_view t_gzip, const std::string_view t_body, const std::uint32_t t_crc) {
  return t_gzip.size() >= kGzipShortest && t_gzip.starts_with(kGzipMagic) &&
         WordAt(t_gzip, t_gzip.size() - kGzipTrailer) == t_crc &&
         WordAt(t_gzip, t_gzip.size() - kWord) == t_body.size();
}

bool IsSheetOf(const std::string_view t_sheet, const std::string_view t_crc) {
  const auto sheet = nlohmann::json::parse(t_sheet, nullptr, false);
  if (!sheet.is_object()) {
    return false;
  }
  const auto crc = sheet.find("crc32");
  return crc != sheet.end() && crc->is_string() && crc->get_ref<const std::string&>() == t_crc;
}

}  // namespace

std::uint32_t Crc32(const std::string_view t_bytes) {
  static constexpr std::array<std::uint32_t, 256> kTable = CrcTable();
  std::uint32_t value = ~0U;
  for (const char byte : t_bytes) {
    value = kTable.at((value ^ static_cast<std::uint8_t>(byte)) & kByteMask) ^ (value >> kByteBits);
  }
  return ~value;
}

std::optional<std::string> WhyNoPoints(const std::string_view t_bytes) {
  if (t_bytes.size() < kHeaderBytes || !t_bytes.starts_with(kMagic) || WordAt(t_bytes, kHeaderSizeAt) != kHeaderBytes ||
      WordAt(t_bytes, kIsMadeUpAt) > 1) {
    return "it is no PTS1 file";
  }
  const std::uint32_t count = WordAt(t_bytes, kCountAt);
  if (count == 0) {
    return "there is no point in it";
  }
  if (count > PointsFile::kMostPoints) {
    return std::format("its header says {} points, more than {}", count, PointsFile::kMostPoints);
  }
  if (const std::size_t size = kHeaderBytes + kBytesOfAPoint * count; size != t_bytes.size()) {
    return std::format("it has {} bytes, and {} points take {}", t_bytes.size(), count, size);
  }
  for (std::size_t at = kBoxAt; at <= kGapAt; at += kWord) {
    const float number = NumberAt(t_bytes, at);
    if (!std::isfinite(number) || (at >= kSizeAt && number < 0.0F)) {
      return "its box or its gap is no size";
    }
  }
  return std::nullopt;
}

PointsFile::PointsFile(std::filesystem::path t_file) : file_(std::move(t_file)), compressed_(file_), sheet_(file_) {
  compressed_ += ".gz";
  sheet_.replace_extension(".json");
}

PointsFile::Trace PointsFile::TraceOf(const std::filesystem::path& t_file) {
  struct stat found{};
  if (::stat(t_file.c_str(), &found) != 0) {
    return {};
  }
  // cspell:ignore ctim
  // The time of the change as well: a file put in its place with its old time still counts as another.
  return {static_cast<std::int64_t>(found.st_ino),
          found.st_size,
          found.st_mtim.tv_sec,
          found.st_mtim.tv_nsec,
          found.st_ctim.tv_sec,
          found.st_ctim.tv_nsec};
}

bool PointsFile::Refresh() {
  // Before it is read, so that what is written meanwhile is another trace the next time.
  const Traces traces{TraceOf(file_), TraceOf(compressed_), TraceOf(sheet_)};
  if (seen_ == traces) {
    return false;
  }
  seen_ = traces;
  Read();
  return true;
}

void PointsFile::Read() {
  std::shared_ptr<Asset> points;
  std::shared_ptr<Asset> sheet;
  Report report;
  auto body = ReadUpTo(file_, kLongestFile);
  if (const auto why = body ? WhyNoPoints(*body) : std::nullopt; !body || why) {
    report.words = std::format("{}: {}", file_.string(),
                               why.value_or(std::format("it is not there, cannot be read, or is longer than the {} "
                                                        "bytes of {} points",
                                                        kLongestFile, kMostPoints)));
  } else {
    const std::uint32_t crc = Crc32(*body);
    const std::string crc_text = std::format("{:08x}", crc);
    report = {.is_served = true, .words = std::format("{}, {} points", file_.string(), WordAt(*body, kCountAt))};
    points = std::make_shared<Asset>(Asset{.content_type = std::string(ContentTypeOf(file_)),
                                           .etag = std::format("\"{}\"", crc_text),
                                           .body = *std::move(body),
                                           .gzip = {},
                                           .cache_control = std::string(kCacheControl)});
    // Packed it is never longer, or nobody would pack it.
    auto packed = ReadUpTo(compressed_, points->body.size());
    if (packed && IsPacked(*packed, points->body, crc)) {
      points->gzip = *std::move(packed);
    } else {
      report.words += "; no .pts.gz of them, so they go out unpacked";
    }
    auto text = ReadUpTo(sheet_, kLongestSheet);
    if (text && IsSheetOf(*text, crc_text)) {
      sheet = std::make_shared<Asset>(Asset{.content_type = std::string(ContentTypeOf(sheet_)),
                                            .etag = points->etag,
                                            .body = *std::move(text),
                                            .gzip = {},
                                            .cache_control = std::string(kCacheControl)});
    } else {
      report.words += "; no .json of them, so nobody is told when they were recorded";
    }
  }
  const std::scoped_lock lock(mutex_);
  points_asset_ = std::move(points);
  sheet_asset_ = std::move(sheet);
  report_ = std::move(report);
}

std::shared_ptr<const Asset> PointsFile::Find(const std::string_view t_address) const {
  const std::scoped_lock lock(mutex_);
  if (t_address == kAddress) {
    return points_asset_;
  }
  return t_address == kSheetAddress ? sheet_asset_ : nullptr;
}

PointsFile::Report PointsFile::report() const {
  const std::scoped_lock lock(mutex_);
  return report_;
}

}  // namespace hexapod::gateway

/**
 * @file static_site.cc
 * @brief The files of the web viewer, read once, and which of them an address means.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gateway/static_site.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace hexapod::gateway {

namespace {

constexpr std::string_view kIndex = "/index.html";
constexpr std::string_view kCompressed = ".gz";

std::string ReadFile(const std::filesystem::path& t_file) {
  std::ifstream stream(t_file, std::ios::binary);
  std::string bytes{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
  if (!stream) {
    throw std::runtime_error(std::format("cannot read {}", t_file.string()));
  }
  return bytes;
}

bool SameLetter(const unsigned char t_left, const unsigned char t_right) {
  return std::tolower(t_left) == std::tolower(t_right);
}

}  // namespace

StaticSite::StaticSite(const std::filesystem::path& t_root) {
  if (t_root.empty() || !std::filesystem::is_regular_file(t_root / kIndex.substr(1))) {
    return;
  }
  for (const auto& entry : std::filesystem::recursive_directory_iterator(t_root)) {
    const std::filesystem::path& file = entry.path();
    if (!entry.is_regular_file() || file.extension() == kCompressed) {
      continue;
    }
    Asset asset{.content_type = std::string(ContentTypeOf(file)), .etag = {}, .body = ReadFile(file), .gzip = {}};
    asset.etag = std::format("\"{:016x}\"", std::hash<std::string>{}(asset.body));
    std::filesystem::path compressed = file;
    compressed += kCompressed;
    if (std::filesystem::is_regular_file(compressed)) {
      asset.gzip = ReadFile(compressed);
    }
    assets_.emplace("/" + file.lexically_relative(t_root).generic_string(), std::move(asset));
  }
}

const Asset* StaticSite::Find(const std::string_view t_path) const {
  const auto found = assets_.find(t_path == "/" ? kIndex : t_path);
  return found == assets_.end() ? nullptr : &found->second;
}

std::string_view ContentTypeOf(const std::filesystem::path& t_file) {
  using Entry = std::pair<std::string_view, std::string_view>;
  static constexpr std::array<Entry, 8> kTypes{{{".html", "text/html; charset=utf-8"},
                                                {".js", "text/javascript; charset=utf-8"},
                                                // Without this one a browser refuses to compile it while it loads.
                                                {".wasm", "application/wasm"},
                                                {".png", "image/png"},
                                                {".svg", "image/svg+xml"},
                                                {".ico", "image/x-icon"},
                                                {".json", "application/json"},
                                                {".txt", "text/plain; charset=utf-8"}}};
  const std::string extension = t_file.extension().string();
  const auto* const found = std::ranges::find(kTypes, std::string_view(extension), &Entry::first);
  return found == kTypes.end() ? "application/octet-stream" : found->second;
}

bool OriginAllowed(const std::string_view t_origin, const std::string_view t_host) {
  if (t_origin.empty()) {
    return true;
  }
  constexpr std::string_view kSeparator = "://";
  const auto scheme_end = t_origin.find(kSeparator);
  if (scheme_end == std::string_view::npos) {
    return false;
  }
  return std::ranges::equal(t_origin.substr(scheme_end + kSeparator.size()), t_host, SameLetter);
}

}  // namespace hexapod::gateway

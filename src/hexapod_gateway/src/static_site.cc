/**
 * @file static_site.cc
 * @brief The files of the web viewer, read once, and which of them an address means.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gateway/static_site.h"

#include <arpa/inet.h>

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

bool SameName(const std::string_view t_left, const std::string_view t_right) {
  return std::ranges::equal(t_left, t_right, SameLetter);
}

bool IsAddress(const int t_family, const std::string_view t_text) {
  in6_addr address{};  // large enough for either family
  return inet_pton(t_family, std::string(t_text).c_str(), &address) == 1;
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

bool HostAllowed(const std::string_view t_host, const std::vector<std::string>& t_allowed) {
  if (t_host.starts_with('[')) {
    const auto end = t_host.find(']');
    return end != std::string_view::npos && (end + 1 == t_host.size() || t_host[end + 1] == ':') &&
           IsAddress(AF_INET6, t_host.substr(1, end - 1));
  }
  const std::string_view name = t_host.substr(0, t_host.find(':'));
  return IsAddress(AF_INET, name) || SameName(name, "localhost") ||
         std::ranges::any_of(t_allowed, [name](const std::string& t_name) { return SameName(name, t_name); });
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
  return SameName(t_origin.substr(scheme_end + kSeparator.size()), t_host);
}

}  // namespace hexapod::gateway

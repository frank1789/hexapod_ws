/**
 * @file static_site.h
 * @brief The files of the web viewer, read once, and which of them an address means.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_GATEWAY_STATIC_SITE_H_
#define HEXAPOD_GATEWAY_STATIC_SITE_H_

#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace hexapod::gateway {

struct Asset {
  std::string content_type;
  std::string etag; /**< quoted, as the header carries it */
  std::string body;
  std::string gzip; /**< the same file compressed; empty when there is no `.gz` beside it */
  /** @brief What a browser may keep of it: by default a copy, which it asks about every time. */
  std::string cache_control = "no-cache";
};

/**
 * @brief Every file under a directory, by the path a browser asks for.
 *
 * The files are read when the object is made and an address is only looked up among them.
 * No path is ever put together from what a client sent, so `..`, an encoded `%2e%2e` or an
 * absolute path is simply a name that does not exist.
 */
class StaticSite {
 public:
  /** @brief A site with no file, for a machine where the web viewer was not built. */
  StaticSite() = default;

  /**
   * @brief Read the directory. One that is missing or has no index.html gives an empty site.
   *
   * @throws std::runtime_error when a file that is there cannot be read
   */
  explicit StaticSite(const std::filesystem::path& t_root);

  /** @brief The file of an address, `/` being index.html; null when there is none. */
  [[nodiscard]] const Asset* Find(std::string_view t_path) const;

  [[nodiscard]] bool empty() const { return assets_.empty(); }

 private:
  std::map<std::string, Asset, std::less<>> assets_;
};

/** @brief The type a browser needs to be told, from the ending of the name. */
[[nodiscard]] std::string_view ContentTypeOf(const std::filesystem::path& t_file);

/**
 * @brief Whether the Host of a request is this gateway by a name no stranger can own.
 *
 * That is an IP address, `localhost`, or a name in the list, each with or without a port. A
 * hostile site can point its own name at the address of the robot once its page is open
 * (DNS rebinding); the browser then takes that page for one of the gateway, and only the
 * name it still sends in Host gives it away.
 */
[[nodiscard]] bool HostAllowed(std::string_view t_host, const std::vector<std::string>& t_allowed);

/**
 * @brief Whether the page named in Origin came from the address in Host.
 *
 * A browser names the page that opens a WebSocket. This refuses the page of another site,
 * but proves nothing about the name in Host: a browser is let in only when HostAllowed()
 * holds as well. A program that is no browser sends no Origin and is let in: this is not
 * authentication.
 */
[[nodiscard]] bool OriginAllowed(std::string_view t_origin, std::string_view t_host);

}  // namespace hexapod::gateway

#endif  // HEXAPOD_GATEWAY_STATIC_SITE_H_

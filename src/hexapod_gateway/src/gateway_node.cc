/**
 * @file gateway_node.cc
 * @brief Hears the topics of the dashboard and hands them to the server.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gateway/gateway_node.h"

#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

#include "hexapod_gateway/message_json.h"
#include "hexapod_gateway/wire.h"

namespace hexapod::gateway {

namespace {

// The number of a feed inside the server; the channel is what a client sees.
constexpr std::size_t kColourFeed = 0;
constexpr std::size_t kHudFeed = 1;
constexpr std::size_t kStatusFeed = 2;
constexpr std::size_t kAliveFeed = 3;  // of the gateway itself, so the hello does not announce it
constexpr std::size_t kFeeds = 4;

constexpr std::uint8_t kColourChannel = 1;
constexpr std::string_view kColourName = "colour";
constexpr std::string_view kHudName = "hud";
constexpr std::string_view kStatusName = "status";

constexpr auto kTimerPeriod = std::chrono::milliseconds(500);
constexpr auto kLogPeriod = std::chrono::seconds(10);
constexpr int kWarningPeriodMs = 10000;

constexpr int kDefaultPort = 8090;
constexpr int kHighestPort = 65535;
constexpr int kDefaultClients = 8;
constexpr int kMostClients = 64;
// The viewer gives a link up after ten seconds without a frame: at least one may be late.
constexpr int kDefaultAlivePeriodMs = 2000;
constexpr int kShortestAlivePeriodMs = 100;
constexpr int kLongestAlivePeriodMs = 4000;

// Newest only, and from either kind of publisher.
rclcpp::QoS Newest() { return rclcpp::QoS(rclcpp::KeepLast(1)).best_effort(); }

rclcpp::NodeOptions WithoutPublishers(rclcpp::NodeOptions t_options) {
  t_options.append_parameter_override("start_type_description_service", false);
  return t_options.start_parameter_services(false).start_parameter_event_publisher(false).enable_rosout(false);
}

int InRange(const std::string_view t_name, const std::int64_t t_value, const int t_lowest, const int t_highest) {
  if (t_value < t_lowest || t_value > t_highest) {
    throw std::invalid_argument(std::format("{} is {}, not from {} to {}", t_name, t_value, t_lowest, t_highest));
  }
  return static_cast<int>(t_value);
}

// A name with a port or a scheme in it would never match, and nobody would know why.
std::vector<std::string> Names(std::vector<std::string> t_names) {
  for (const std::string& name : t_names) {
    if (name.empty() || name.find_first_of(":/ *") != std::string::npos) {
      throw std::invalid_argument(std::format("allowed_hosts has '{}', which is not a bare host name", name));
    }
  }
  return t_names;
}

}  // namespace

GatewayNode::GatewayNode(const rclcpp::NodeOptions& t_options)
    : Node("hexapod_gateway", WithoutPublishers(t_options)),
      color_topic_(declare_parameter<std::string>("color_topic", "/dashboard/color/compressed")) {
  const auto hud_topic = declare_parameter<std::string>("hud_topic", "/dashboard/hud");
  const auto status_topic = declare_parameter<std::string>("status_topic", "/dashboard/status");
  const auto web_root = declare_parameter<std::string>("web_root", "");

  const std::array feeds{Feed{.name = std::string(kColourName), .source = color_topic_, .channel = kColourChannel},
                         Feed{.name = std::string(kHudName), .source = hud_topic, .channel = std::nullopt},
                         Feed{.name = std::string(kStatusName), .source = status_topic, .channel = std::nullopt}};
  StaticSite site(web_root);
  if (site.empty()) {
    RCLCPP_WARN(get_logger(), "no web viewer in '%s': only the WebSocket is served", web_root.c_str());
  }
  server_ = std::make_unique<Server>(
      ServerOptions{.address = declare_parameter<std::string>("address", "0.0.0.0"),
                    .port = InRange("port", declare_parameter<int>("port", kDefaultPort), 0, kHighestPort),
                    .feeds = kFeeds,
                    .hello = EncodeHello(feeds),
                    .max_clients = static_cast<std::size_t>(InRange(
                        "max_clients", declare_parameter<int>("max_clients", kDefaultClients), 1, kMostClients)),
                    .allowed_hosts = Names(declare_parameter("allowed_hosts", std::vector<std::string>{}))},
      std::move(site));

  hud_subscriber_ =
      create_subscription<std_msgs::msg::String>(hud_topic, Newest(), [this](const std_msgs::msg::String& t_message) {
        server_->Publish(kHudFeed, EncodeMessage(kHudName, now().nanoseconds(), ToJson(t_message)), false);
      });
  status_subscriber_ = create_subscription<hexapod_msgs::msg::DashboardStatus>(
      status_topic, Newest(), [this](const hexapod_msgs::msg::DashboardStatus& t_message) {
        server_->Publish(kStatusFeed, EncodeMessage(kStatusName, now().nanoseconds(), ToJson(t_message)), false);
      });
  timer_ = create_wall_timer(kTimerPeriod, [this] { OnTimer(); });
  const std::chrono::milliseconds alive_period(InRange("alive_period_ms",
                                                       declare_parameter<int>("alive_period_ms", kDefaultAlivePeriodMs),
                                                       kShortestAlivePeriodMs, kLongestAlivePeriodMs));
  alive_timer_ = create_wall_timer(alive_period, [this] { server_->Publish(kAliveFeed, EncodeAlive(), false); });
  RCLCPP_INFO(get_logger(), "read-only gateway on %s port %d", get_parameter("address").as_string().c_str(), port());
}

void GatewayNode::OnTimer() {
  server_->Beat();
  const bool watched = server_->stats().clients > 0;
  if (watched && !color_subscriber_) {
    color_subscriber_ = create_subscription<sensor_msgs::msg::CompressedImage>(
        color_topic_, Newest(), [this](const sensor_msgs::msg::CompressedImage& t_message) { OnPicture(t_message); });
  } else if (!watched && color_subscriber_) {
    color_subscriber_.reset();
  }
  LogTraffic();
}

void GatewayNode::OnPicture(const sensor_msgs::msg::CompressedImage& t_message) {
  if (!LooksLikeJpeg(t_message.data)) {
    RCLCPP_WARN_THROTTLE(get_logger(), *get_clock(), kWarningPeriodMs, "a picture on %s is no JPEG (%s), not sent",
                         color_topic_.c_str(), t_message.format.c_str());
    return;
  }
  server_->Publish(kColourFeed,
                   EncodePicture(kColourChannel, rclcpp::Time(t_message.header.stamp).nanoseconds(), t_message.data),
                   true);
}

void GatewayNode::LogTraffic() {
  const auto now = std::chrono::steady_clock::now();
  if (now < log_due_) {
    return;
  }
  log_due_ = now + kLogPeriod;
  const ServerStats stats = server_->stats();
  if (stats.clients != logged_.clients) {
    RCLCPP_INFO(get_logger(), "%" PRIu64 " clients", stats.clients);
  }
  if (stats.frames_overtaken != logged_.frames_overtaken) {
    RCLCPP_INFO(get_logger(), "%" PRIu64 " frames overtaken inside the gateway so far: this machine is busy",
                stats.frames_overtaken);
  }
  if (stats.frames_dropped != logged_.frames_dropped) {
    RCLCPP_INFO(get_logger(), "%" PRIu64 " frames dropped for slow clients so far", stats.frames_dropped);
  }
  if (stats.frames_discarded != logged_.frames_discarded) {
    RCLCPP_WARN(get_logger(), "%" PRIu64 " frames sent by clients so far, discarded unread", stats.frames_discarded);
  }
  logged_ = stats;
}

}  // namespace hexapod::gateway

/**
 * @file gateway_node.cc
 * @brief Hears the topics of the dashboard and hands them to the server.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_gateway/gateway_node.h"

#include <cinttypes>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "hexapod_gateway/command.h"
#include "hexapod_gateway/message_json.h"
#include "hexapod_gateway/rate_limit.h"

namespace hexapod::gateway {

namespace {

// The number of a feed inside the server, in the order of Announced(). What a client sees is
// the name, and the channel of a picture.
constexpr std::size_t kColourFeed = 0;
constexpr std::size_t kHudFeed = 1;
constexpr std::size_t kStatusFeed = 2;
constexpr std::size_t kMotionFeed = 3;
constexpr std::size_t kJointsFeed = 4;
constexpr std::size_t kGaitFeed = 5;
constexpr std::size_t kTrackFeed = 6;
constexpr std::size_t kObstaclesFeed = 7;
constexpr std::size_t kGyroFeed = 8;
constexpr std::size_t kAccelFeed = 9;
constexpr std::size_t kArmTicketFeed = 10;
constexpr std::size_t kJoypadFeed = 11;
constexpr std::size_t kPoseSourceFeed = 12;
constexpr std::size_t kGaitDefaultsFeed = 13;
constexpr std::size_t kLogFeed = 14;
constexpr std::size_t kDepthFeed = 15;
constexpr std::size_t kInfraredFeed = 16;
constexpr std::size_t kAliveFeed = 17;  // of the gateway itself, so the hello does not announce it
constexpr std::size_t kFeeds = 18;

constexpr std::uint8_t kColourChannel = 1;
constexpr std::uint8_t kDepthChannel = 2;
constexpr std::uint8_t kInfraredChannel = 3;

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
constexpr double kDefaultFeedRateHz = 15.0;
constexpr double kDefaultTrackRateHz = 2.0;
constexpr double kLowestRateHz = 0.1;
constexpr double kHighestRateHz = 100.0;
// Those of the preview, which draws the colours: see camera_preview.launch.py.
constexpr double kDefaultDepthNearM = 0.3;
constexpr double kDefaultDepthFarM = 4.0;
constexpr double kDefaultCommandRateHz = 10.0;
constexpr double kDefaultCommandTotalRateHz = 30.0;
constexpr int kDefaultAnswerTimeoutMs = 1000;
constexpr int kShortestAnswerTimeoutMs = 100;
constexpr int kLongestAnswerTimeoutMs = 10000;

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

double Rate(rclcpp::Node& t_node, const std::string& t_name, const double t_default) {
  const auto rate_hz = t_node.declare_parameter<double>(t_name, t_default);
  if (const bool usable = rate_hz >= kLowestRateHz && rate_hz <= kHighestRateHz; !usable) {
    throw std::invalid_argument(
        std::format("{} is {}, not from {} to {}", t_name, rate_hz, kLowestRateHz, kHighestRateHz));
  }
  return rate_hz;
}

DepthRange ReadDepthRange(rclcpp::Node& t_node) {
  const DepthRange range{.near_m = t_node.declare_parameter<double>("depth_near_m", kDefaultDepthNearM),
                         .far_m = t_node.declare_parameter<double>("depth_far_m", kDefaultDepthFarM)};
  if (const bool usable = range.near_m >= 0.0 && range.far_m > range.near_m && std::isfinite(range.far_m); !usable) {
    throw std::invalid_argument(
        std::format("depth_near_m is {} and depth_far_m {}: the far one must be beyond the near one, and neither "
                    "below zero",
                    range.near_m, range.far_m));
  }
  return range;
}

std::map<std::string, std::size_t, std::less<>> OptionalOf(const std::vector<Feed>& t_feeds) {
  std::map<std::string, std::size_t, std::less<>> optional;
  for (std::size_t feed = 0; feed < t_feeds.size(); ++feed) {
    if (t_feeds[feed].optional) {
      optional.emplace(t_feeds[feed].name, feed);
    }
  }
  return optional;
}

std::vector<Feed> Announced(rclcpp::Node& t_node) {
  const auto topic = [&t_node](const std::string& t_name, const std::string& t_default) {
    return t_node.declare_parameter<std::string>(t_name, t_default);
  };
  const auto text = [&topic](const std::string& t_feed, const std::string& t_default) {
    return Feed{.name = t_feed, .source = topic(t_feed + "_topic", t_default), .channel = std::nullopt};
  };
  // The preview node lays both over the colour picture, or neither.
  const std::string aligned_to = t_node.declare_parameter<bool>("depth_alignment", true) ? "colour" : "";
  // The ticket has no parameter: the bridge it comes from is the one CommandRelay arms.
  return {
      Feed{.name = "colour", .source = topic("color_topic", "/dashboard/color/compressed"), .channel = kColourChannel},
      text("hud", "/dashboard/hud"),
      text("status", "/dashboard/status"),
      text("motion", "/motion_enabled"),
      text("joints", "/dashboard/joint_degrees"),
      text("gait", "/gait/state"),
      text("track", "/dashboard/track"),
      text("obstacles", "/dashboard/obstacles"),
      text("gyro", "/d455/gyro/sample"),
      text("accel", "/d455/accel/sample"),
      Feed{.name = "arm_ticket", .source = CommandRelay::kTicketTopic, .channel = std::nullopt},
      text("joypad", "/joypad/state"),
      text("pose_source", "/pose_source"),
      text("gait_defaults", "/gait/defaults"),
      text("log", "/dashboard/log"),
      Feed{.name = "depth",
           .source = topic("depth_topic", "/dashboard/depth/compressed"),
           .channel = kDepthChannel,
           .optional = true,
           .range = ReadDepthRange(t_node),
           .aligned_to = aligned_to},
      Feed{.name = "infrared",
           .source = topic("infrared_topic", "/dashboard/infrared/compressed"),
           .channel = kInfraredChannel,
           .optional = true,
           .aligned_to = aligned_to}};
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
      feeds_(Announced(*this)),
      feed_rate_hz_(Rate(*this, "feed_rate_hz", kDefaultFeedRateHz)),
      track_rate_hz_(Rate(*this, "track_rate_hz", kDefaultTrackRateHz)) {
  const auto web_root = declare_parameter<std::string>("web_root", "");
  StaticSite site(web_root);
  if (site.empty()) {
    RCLCPP_WARN(get_logger(), "no web viewer in '%s': only the WebSocket is served", web_root.c_str());
  }
  if (const auto points = declare_parameter<std::string>("points_file", ""); !points.empty()) {
    points_ = std::make_shared<PointsFile>(points);
    LookAtPoints();
  }
  auto commands = Commands();
  const bool commanded = commands.has_value();
  server_ = std::make_unique<Server>(
      ServerOptions{
          .address = declare_parameter<std::string>("address", "0.0.0.0"),
          .port = InRange("port", declare_parameter<int>("port", kDefaultPort), 0, kHighestPort),
          .feeds = kFeeds,
          .optional_feeds = OptionalOf(feeds_),
          .hello = EncodeHello(feeds_, commanded ? CommandsOffered() : CommandsRefused(Refusal::kCommandsOff)),
          .hello_to_strangers = EncodeHello(feeds_, CommandsRefused(Refusal::kAddressNotAllowed)),
          .max_clients = static_cast<std::size_t>(
              InRange("max_clients", declare_parameter<int>("max_clients", kDefaultClients), 1, kMostClients)),
          .allowed_hosts = Names(declare_parameter("allowed_hosts", std::vector<std::string>{})),
          .commands = std::move(commands),
          .points = points_},
      std::move(site));

  timer_ = create_wall_timer(kTimerPeriod, [this] { OnTimer(); });
  const std::chrono::milliseconds alive_period(InRange("alive_period_ms",
                                                       declare_parameter<int>("alive_period_ms", kDefaultAlivePeriodMs),
                                                       kShortestAlivePeriodMs, kLongestAlivePeriodMs));
  alive_timer_ = create_wall_timer(alive_period,
                                   [this] { server_->Publish(kAliveFeed, EncodeAlive(now().nanoseconds()), false); });
  RCLCPP_INFO(get_logger(), "gateway on %s port %d, %s", get_parameter("address").as_string().c_str(), port(),
              commanded ? "and any client on a private network or Tailscale may command the robot" : "read-only");
}

std::optional<CommandRules> GatewayNode::Commands() {
  // Declared in any case, so that a mistake in one is found also while they are not used.
  const double client_rate_hz = Rate(*this, "command_rate_hz", kDefaultCommandRateHz);
  const double total_rate_hz = Rate(*this, "command_rate_total_hz", kDefaultCommandTotalRateHz);
  const std::chrono::milliseconds answer_timeout(
      InRange("answer_timeout_ms", declare_parameter<int>("answer_timeout_ms", kDefaultAnswerTimeoutMs),
              kShortestAnswerTimeoutMs, kLongestAnswerTimeoutMs));
  if (!declare_parameter<bool>("allow_commands", true)) {
    return std::nullopt;
  }
  relay_ = std::make_unique<CommandRelay>(this, answer_timeout);
  return CommandRules{.client_rate_hz = client_rate_hz,
                      .total_rate_hz = total_rate_hz,
                      .act = [relay = relay_.get()](const Order& t_order, const std::string& t_peer, Reply t_reply) {
                        relay->Act(t_order, t_peer, std::move(t_reply));
                      }};
}

template <typename Message>
void GatewayNode::Carry(const std::size_t t_feed, nlohmann::ordered_json (*t_to_json)(const Message&),
                        const std::optional<double> t_rate_hz, std::function<void(const Message&)> t_heard) {
  const auto limit = t_rate_hz ? std::make_shared<RateLimit>(*t_rate_hz) : nullptr;
  const Feed& feed = feeds_.at(t_feed);
  subscriptions_.push_back(create_subscription<Message>(
      feed.source, Newest(),
      [this, t_feed, name = feed.name, t_to_json, limit, heard = std::move(t_heard)](const Message& t_message) {
        if (heard) {
          heard(t_message);
        }
        if (!limit || limit->Pass(RateLimit::Clock::now())) {
          server_->Publish(t_feed, EncodeMessage(name, now().nanoseconds(), t_to_json(t_message)), false);
        }
      }));
}

void GatewayNode::Watch() {
  subscriptions_.push_back(SubscribeToPicture(kColourFeed));
  Carry<std_msgs::msg::String>(kHudFeed, ToJson);
  Carry<hexapod_msgs::msg::DashboardStatus>(kStatusFeed, ToJson);
  Carry<std_msgs::msg::Bool>(kMotionFeed, ToJson);
  Carry<sensor_msgs::msg::JointState>(kJointsFeed, ToJson, feed_rate_hz_);
  Carry<hexapod_msgs::msg::GaitState>(kGaitFeed, ToJson, feed_rate_hz_,
                                      [this](const hexapod_msgs::msg::GaitState& t_message) {
                                        if (relay_) {
                                          relay_->OnGait(t_message);
                                        }
                                      });
  Carry<nav_msgs::msg::Path>(kTrackFeed, ToJson, track_rate_hz_);
  Carry<hexapod_msgs::msg::DashboardObstacles>(kObstaclesFeed, ToJson);
  Carry<sensor_msgs::msg::Imu>(kGyroFeed, GyroToJson, feed_rate_hz_);
  Carry<sensor_msgs::msg::Imu>(kAccelFeed, AccelToJson, feed_rate_hz_);
  Carry<hexapod_msgs::msg::ArmTicket>(kArmTicketFeed, ToJson);
  Carry<hexapod_msgs::msg::JoypadState>(kJoypadFeed, ToJson, feed_rate_hz_);
  Carry<std_msgs::msg::String>(kPoseSourceFeed, ToJson);
  Carry<hexapod_msgs::msg::GaitSettings>(kGaitDefaultsFeed, ToJson);
  Carry<hexapod_msgs::msg::DashboardLog>(kLogFeed, ToJson);
}

void GatewayNode::Unwatch() {
  subscriptions_.clear();
  if (relay_) {
    relay_->ForgetGait();
  }
}

void GatewayNode::OnTimer() {
  server_->Beat();
  const bool watched = server_->stats().clients > 0;
  if (watched && subscriptions_.empty()) {
    Watch();
  } else if (!watched) {
    Unwatch();
  }
  for (const std::size_t feed : {kDepthFeed, kInfraredFeed}) {
    if (server_->Watchers(feed) == 0) {
      optional_subscriptions_.erase(feed);
    } else if (!optional_subscriptions_.contains(feed)) {
      optional_subscriptions_.emplace(feed, SubscribeToPicture(feed));
    }
  }
  LookAtPoints();
  LogTraffic();
}

// Here and not where a client asks: reading megabytes would hold up the thread a stop goes through.
void GatewayNode::LookAtPoints() {
  if (!points_ || !points_->Refresh()) {
    return;
  }
  const PointsFile::Report report = points_->report();
  if (report.is_served) {
    RCLCPP_INFO(get_logger(), "points of the room: %s", report.words.c_str());
  } else {
    RCLCPP_WARN(get_logger(), "no points of the room: %s", report.words.c_str());
  }
}

rclcpp::SubscriptionBase::SharedPtr GatewayNode::SubscribeToPicture(const std::size_t t_feed) {
  return create_subscription<sensor_msgs::msg::CompressedImage>(
      feeds_.at(t_feed).source, Newest(),
      [this, t_feed](const sensor_msgs::msg::CompressedImage& t_message) { OnPicture(t_feed, t_message); });
}

void GatewayNode::OnPicture(const std::size_t t_feed, const sensor_msgs::msg::CompressedImage& t_message) {
  const Feed& feed = feeds_.at(t_feed);
  if (!LooksLikeJpeg(t_message.data)) {
    RCLCPP_WARN_THROTTLE(get_logger(), *get_clock(), kWarningPeriodMs, "a picture on %s is no JPEG (%s), not sent",
                         feed.source.c_str(), t_message.format.c_str());
    return;
  }
  server_->Publish(
      t_feed, EncodePicture(feed.channel.value(), rclcpp::Time(t_message.header.stamp).nanoseconds(), t_message.data),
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
    RCLCPP_WARN(get_logger(), "%" PRIu64 " frames of clients refused so far", stats.frames_discarded);
  }
  logged_ = stats;
}

}  // namespace hexapod::gateway

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <hexapod_msgs/msg/gait_state.hpp>
#include <memory>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/compressed_image.hpp>
#include <std_msgs/msg/string.hpp>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "hexapod_gateway/gateway_node.h"
#include "hexapod_gateway/wire.h"
#include "loopback_client.h"

namespace hexapod::gateway {
namespace {

using namespace std::chrono_literals;
using test::LoopbackClient;

constexpr int kText = 1;
constexpr int kShortestAlivePeriodMs = 100;
constexpr int kLongestAlivePeriodMs = 4000;
constexpr std::array kTopics{
    "/dashboard/color/compressed", "/dashboard/hud",    "/dashboard/status", "/motion_enabled",
    "/dashboard/joint_degrees",    "/gait/state",       "/dashboard/track",  "/dashboard/obstacles",
    "/d455/gyro/sample",           "/d455/accel/sample"};

class GatewayNodeTest : public testing::Test {
 protected:
  static void SetUpTestSuite() { rclcpp::init(0, nullptr); }
  static void TearDownTestSuite() { rclcpp::shutdown(); }

  static rclcpp::NodeOptions Options() {
    return rclcpp::NodeOptions().append_parameter_override("address", "127.0.0.1").append_parameter_override("port", 0);
  }

  // Spins both nodes until the condition holds.
  bool Eventually(const std::function<bool()>& t_condition) {
    const auto deadline = std::chrono::steady_clock::now() + 10s;
    while (!t_condition()) {
      if (std::chrono::steady_clock::now() > deadline) {
        return false;
      }
      rclcpp::spin_some(gateway_);
      rclcpp::spin_some(robot_);
      std::this_thread::sleep_for(5ms);
    }
    return true;
  }

  // Long enough for a message inside one process to be delivered.
  void SpinAWhile() {
    Eventually([count = 0]() mutable { return ++count > 40; });
  }

  // How many of the topics the gateway is subscribed to.
  [[nodiscard]] std::size_t Heard() const {
    return static_cast<std::size_t>(std::ranges::count_if(
        kTopics, [this](const char* t_topic) { return robot_->count_subscribers(t_topic) == 1; }));
  }

  // The next frame about a topic: the sign of life may come between any two.
  static std::optional<test::Received> ReadTopic(LoopbackClient& t_viewer) {
    auto frame = t_viewer.ReadFrame();
    while (frame && frame->bytes.starts_with(R"({"type":"alive")")) {
      frame = t_viewer.ReadFrame();
    }
    return frame;
  }

  std::shared_ptr<GatewayNode> gateway_ = std::make_shared<GatewayNode>(Options());
  rclcpp::Node::SharedPtr robot_ = std::make_shared<rclcpp::Node>("robot");
};

// The rule of this package. If it fails, somebody gave viewers a way to the robot.
TEST_F(GatewayNodeTest, OffersNothingToTheGraph) {
  const auto graph = robot_->get_node_graph_interface();
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  // Until the subscriptions that wait for a viewer are there: the graph is then complete.
  ASSERT_TRUE(Eventually([this] { return Heard() == kTopics.size(); }));
  // The graph knows the node by its name, so an empty answer below means nothing is offered.
  const auto heard = graph->get_subscriber_names_and_types_by_node("hexapod_gateway", "/");
  EXPECT_TRUE(std::ranges::all_of(kTopics, [&heard](const char* t_topic) { return heard.contains(t_topic); }));

  // After a client has asked for something, too: nothing it sends may open a way out.
  viewer.SendFrame(kText, R"({"topic":"/joint_command","data":{"position":[0.0]}})");
  SpinAWhile();
  EXPECT_NE(LoopbackClient(gateway_->port()).Get("/healthz").find(R"("frames_discarded":1)"), std::string::npos);

  EXPECT_TRUE(graph->get_publisher_names_and_types_by_node("hexapod_gateway", "/").empty());
  EXPECT_TRUE(graph->get_service_names_and_types_by_node("hexapod_gateway", "/").empty());
  EXPECT_TRUE(graph->get_client_names_and_types_by_node("hexapod_gateway", "/").empty());

  // The same question about a node that does publish, so that an empty answer means something.
  const auto publisher = robot_->create_publisher<std_msgs::msg::String>("/joint_command", 1);
  EXPECT_TRUE(Eventually(
      [&graph] { return graph->get_publisher_names_and_types_by_node("robot", "/").contains("/joint_command"); }));
}

TEST_F(GatewayNodeTest, ReadsTheRobotOnlyWhileSomebodyWatches) {
  // Seen on the graph, so that no subscription means none and not a node still unknown.
  ASSERT_TRUE(Eventually([this] {
    return std::ranges::count(robot_->get_node_graph_interface()->get_node_names(), "/hexapod_gateway") == 1;
  }));
  EXPECT_EQ(Heard(), 0U);
  {
    LoopbackClient viewer(gateway_->port());
    viewer.Upgrade();
    EXPECT_TRUE(Eventually([this] { return Heard() == kTopics.size(); }));
  }
  EXPECT_TRUE(Eventually([this] { return Heard() == 0; }));
}

TEST_F(GatewayNodeTest, SendsAFastTopicAtTheRateAsked) {
  constexpr double kRateHz = 20.0;
  constexpr int kMessages = 400;
  constexpr auto kPeriod = 5ms;  // 200 a second, so two seconds in all
  constexpr int kExpected = 40;
  gateway_ = std::make_shared<GatewayNode>(Options().append_parameter_override("feed_rate_hz", kRateHz));
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  viewer.ReadFrame();
  const auto walk = robot_->create_publisher<hexapod_msgs::msg::GaitState>("/gait/state", 1);
  ASSERT_TRUE(Eventually([&walk] { return walk->get_subscription_count() == 1; }));
  const auto started = std::chrono::steady_clock::now();
  for (int number = 0; number < kMessages; ++number) {
    walk->publish(hexapod_msgs::msg::GaitState());
    std::this_thread::sleep_until(started + number * kPeriod);
    rclcpp::spin_some(gateway_);
  }
  const auto last = robot_->create_publisher<std_msgs::msg::String>("/dashboard/hud", 1);
  ASSERT_TRUE(Eventually([&last] { return last->get_subscription_count() == 1; }));
  last->publish(std_msgs::msg::String());
  SpinAWhile();
  int arrived = 0;
  for (auto frame = ReadTopic(viewer); frame && frame->bytes.find(R"("topic":"gait")") != std::string::npos;
       frame = ReadTopic(viewer)) {
    ++arrived;
  }
  EXPECT_LE(arrived, kExpected + 2);
  EXPECT_GE(arrived, kExpected / 2) << "a busy machine may lose some, not most";
}

TEST_F(GatewayNodeTest, PassesOnTheTextAndOnlyPicturesThatAreJpeg) {
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  viewer.ReadFrame();
  const auto pictures = robot_->create_publisher<sensor_msgs::msg::CompressedImage>("/dashboard/color/compressed", 1);
  const auto texts = robot_->create_publisher<std_msgs::msg::String>("/dashboard/hud", 1);
  ASSERT_TRUE(Eventually(
      [&pictures, &texts] { return pictures->get_subscription_count() == 1 && texts->get_subscription_count() == 1; }));

  sensor_msgs::msg::CompressedImage picture;
  picture.data = {0x89, 0x50, 0x4E, 0x47, 0x0D};
  pictures->publish(picture);
  SpinAWhile();
  std_msgs::msg::String text;
  text.data = "ARMED";
  texts->publish(text);
  SpinAWhile();
  picture.data = {0xFF, 0xD8, 0xFF, 0xE0};
  picture.header.stamp.nanosec = 5;
  pictures->publish(picture);
  SpinAWhile();

  auto frame = ReadTopic(viewer);
  ASSERT_TRUE(frame);
  EXPECT_NE(frame->bytes.find(R"("text":"ARMED")"), std::string::npos) << "the PNG was passed on";
  frame = ReadTopic(viewer);
  ASSERT_TRUE(frame);
  EXPECT_EQ(frame->bytes, std::string("\x01\x01\x00\x00\x05\x00\x00\x00\x00\x00\x00\x00\xFF\xD8\xFF\xE0", 16));
}

TEST_F(GatewayNodeTest, SaysThatItIsAliveWhileEveryTopicIsQuiet) {
  gateway_ =
      std::make_shared<GatewayNode>(Options().append_parameter_override("alive_period_ms", kShortestAlivePeriodMs));
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  const auto hello = viewer.ReadFrame();
  ASSERT_TRUE(hello);
  EXPECT_EQ(hello->bytes.find("alive"), std::string::npos) << "it is no topic";
  const auto until = std::chrono::steady_clock::now() + 1s;
  Eventually([&until] { return std::chrono::steady_clock::now() > until; });
  for (int beat = 0; beat < 3; ++beat) {
    const auto frame = viewer.ReadFrame();
    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->opcode, kText);
    EXPECT_TRUE(frame->bytes.starts_with(R"({"type":"alive","stamp_ns":)")) << frame->bytes;
  }
}

TEST_F(GatewayNodeTest, TakesTheNamesItMayBeCalledBy) {
  gateway_ = std::make_shared<GatewayNode>(
      Options().append_parameter_override("allowed_hosts", std::vector<std::string>{"raspberrypi4"}));
  EXPECT_TRUE(LoopbackClient(gateway_->port()).Get("/", "", "raspberrypi4:8090").starts_with("HTTP/1.1 200"));
  EXPECT_TRUE(LoopbackClient(gateway_->port()).Get("/", "", "station:8090").starts_with("HTTP/1.1 403"));
  for (const std::string name : {"", "station:8090", "http://station", "*"}) {
    EXPECT_THROW(GatewayNode(Options().append_parameter_override("allowed_hosts", std::vector<std::string>{name})),
                 std::invalid_argument)
        << name;
  }
}

TEST_F(GatewayNodeTest, RefusesParametersOutOfRange) {
  EXPECT_THROW(GatewayNode(Options().append_parameter_override("alive_period_ms", kLongestAlivePeriodMs + 1)),
               std::invalid_argument);
  EXPECT_THROW(GatewayNode(Options().append_parameter_override("alive_period_ms", kShortestAlivePeriodMs - 1)),
               std::invalid_argument);
  EXPECT_NO_THROW(GatewayNode(Options().append_parameter_override("alive_period_ms", kShortestAlivePeriodMs)));
  for (const std::string name : {"feed_rate_hz", "track_rate_hz"}) {
    for (const double rate : {0.0, -1.0, 101.0}) {
      EXPECT_THROW(GatewayNode(Options().append_parameter_override(name, rate)), std::invalid_argument) << name << rate;
    }
  }
  EXPECT_THROW(GatewayNode(rclcpp::NodeOptions().append_parameter_override("port", 65536)), std::invalid_argument);
  EXPECT_THROW(GatewayNode(rclcpp::NodeOptions().append_parameter_override("port", 0).append_parameter_override(
                   "max_clients", 0)),
               std::invalid_argument);
}

}  // namespace
}  // namespace hexapod::gateway

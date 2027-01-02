#include <gtest/gtest.h>
#include <rcutils/logging.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <format>
#include <functional>
#include <hexapod_msgs/msg/arm_ticket.hpp>
#include <hexapod_msgs/msg/gait_settings.hpp>
#include <hexapod_msgs/msg/gait_state.hpp>
#include <hexapod_msgs/msg/joypad_state.hpp>
#include <hexapod_msgs/srv/arm_with_ticket.hpp>
#include <limits>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/compressed_image.hpp>
#include <sensor_msgs/msg/joint_state.hpp>
#include <std_msgs/msg/bool.hpp>
#include <std_msgs/msg/string.hpp>
#include <std_msgs/msg/u_int32.hpp>
#include <std_srvs/srv/trigger.hpp>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "fixture.h"
#include "hexapod_gateway/command_relay.h"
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
constexpr std::array kTopics{"/dashboard/color/compressed",
                             "/dashboard/hud",
                             "/dashboard/status",
                             "/motion_enabled",
                             "/dashboard/joint_degrees",
                             "/gait/state",
                             "/dashboard/track",
                             "/dashboard/obstacles",
                             "/d455/gyro/sample",
                             "/d455/accel/sample",
                             "/joypad/state",
                             "/pose_source",
                             "/gait/defaults",
                             "/dashboard/log"};
constexpr const char* kDepthTopic = "/dashboard/depth/compressed";
constexpr const char* kInfraredTopic = "/dashboard/infrared/compressed";

using Json = nlohmann::json;
using Names = std::vector<std::string>;
using ArmWithTicket = hexapod_msgs::srv::ArmWithTicket;
using Trigger = std_srvs::srv::Trigger;

const std::string kStopFrame = R"({"type":"stop","id":1})";
// What a client sends that holds this ticket.
std::string ArmFrame(const std::string& t_ticket) { return R"({"type":"arm","id":2,"ticket":")" + t_ticket + R"("})"; }

// The names of an answer of the graph, without the types.
Names NamesOf(const std::map<std::string, Names>& t_answer) {
  Names names;
  for (const auto& [name, types] : t_answer) {
    names.push_back(name);
  }
  return names;
}

// The nodes that decide about the robot, as far as the gateway can tell. Like the bridge, it
// hands out tickets, and every stop makes the ones before it worthless. Each service can be
// told to be slow: a stop then acts at once and is confirmed by ConfirmStops() only, an arm
// reaches the robot no sooner than DeliverArm().
class FakeRobot {
 public:
  static constexpr auto kTicketLife = 300ms;

  explicit FakeRobot(rclcpp::Node& t_node)
      : stop_(t_node.create_service<Trigger>(
            "/hexapod_bridge/stop",
            [this](const std::shared_ptr<rclcpp::Service<Trigger>>& /*service*/,
                   const std::shared_ptr<rmw_request_id_t>& t_header, const Trigger::Request::SharedPtr& /*request*/) {
              ++stops;
              Stop();
              unconfirmed_.push_back(*t_header);
              if (!confirms_late) {
                ConfirmStops();
              }
            })),
        arm_(t_node.create_service<ArmWithTicket>(
            "/hexapod_bridge/arm_with_ticket",
            [this](const std::shared_ptr<rclcpp::Service<ArmWithTicket>>& /*service*/,
                   const std::shared_ptr<rmw_request_id_t>& t_header,
                   const ArmWithTicket::Request::SharedPtr& t_request) {
              ++arms;
              held_up_ = {*t_header, t_request->ticket};
              if (!arms_late) {
                DeliverArm();
              }
            })),
        tickets_(t_node.create_publisher<hexapod_msgs::msg::ArmTicket>("/hexapod_bridge/arm_ticket", 1)),
        ticket_timer_(t_node.create_wall_timer(20ms,
                                               [this] {
                                                 if (hands_out_tickets) {
                                                   hexapod_msgs::msg::ArmTicket message;
                                                   message.ticket = ticket_;
                                                   message.valid_ms = kTicketLife.count();
                                                   tickets_->publish(message);
                                                 }
                                               })),
        settings_(t_node.create_subscription<hexapod_msgs::msg::GaitSettings>(
            "/gait/settings", 10,
            [this](const hexapod_msgs::msg::GaitSettings& t_message) { settings.push_back(t_message); })),
        interval_(t_node.create_subscription<std_msgs::msg::UInt32>(
            "/write_interval", rclcpp::QoS(1).transient_local(),
            [this](const std_msgs::msg::UInt32& t_message) { intervals.push_back(t_message.data); })) {}

  // As playstation of the joypad does it, too.
  void Stop() {
    armed = false;
    ++ticket_;
  }

  void ConfirmStops() {
    Trigger::Response response;
    response.success = true;
    response.message = "stopped";
    for (rmw_request_id_t& header : unconfirmed_) {
      stop_->send_response(header, response);
    }
    unconfirmed_.clear();
  }

  [[nodiscard]] std::string ticket() const { return std::to_string(ticket_); }

  void DeliverArm() {
    ArmWithTicket::Response response;
    response.message = refusal;
    if (refusal.empty()) {
      response.success = held_up_.second == ticket_;
      response.message = response.success ? "armed" : "out of date";
    }
    armed = armed || response.success;
    arm_->send_response(held_up_.first, response);
  }

  int stops = 0;
  int arms = 0;
  bool armed = false;
  bool confirms_late = false;
  bool arms_late = false;
  bool hands_out_tickets = true;
  std::string refusal;
  std::vector<hexapod_msgs::msg::GaitSettings> settings;
  std::vector<unsigned> intervals;

 private:
  std::uint64_t ticket_ = 1;
  std::vector<rmw_request_id_t> unconfirmed_;
  std::pair<rmw_request_id_t, std::uint64_t> held_up_;
  rclcpp::Service<Trigger>::SharedPtr stop_;
  rclcpp::Service<ArmWithTicket>::SharedPtr arm_;
  rclcpp::Publisher<hexapod_msgs::msg::ArmTicket>::SharedPtr tickets_;
  rclcpp::TimerBase::SharedPtr ticket_timer_;
  rclcpp::Subscription<hexapod_msgs::msg::GaitSettings>::SharedPtr settings_;
  rclcpp::Subscription<std_msgs::msg::UInt32>::SharedPtr interval_;
};

// What hexapod_gait says of itself fifty times a second.
class FakeWalk {
 public:
  explicit FakeWalk(rclcpp::Node& t_node)
      : publisher_(t_node.create_publisher<hexapod_msgs::msg::GaitState>("/gait/state", 1)),
        timer_(t_node.create_wall_timer(20ms, [this] { publisher_->publish(state); })) {
    state.step_length_min = 0.02;
    state.step_length_max = 0.1;
    state.step_height_min = 0.02;
    state.step_height_max = 0.05;
  }

  hexapod_msgs::msg::GaitState state;

 private:
  rclcpp::Publisher<hexapod_msgs::msg::GaitState>::SharedPtr publisher_;
  rclcpp::TimerBase::SharedPtr timer_;
};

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

  // The next answer, while both nodes go on working.
  Json NextAnswer(const LoopbackClient& t_viewer) {
    Json answer;
    Eventually([&answer, &t_viewer] {
      while (t_viewer.Readable()) {
        const auto frame = t_viewer.ReadFrame();
        if (!frame) {
          return true;
        }
        if (frame->opcode == kText && frame->bytes.starts_with(R"({"type":"answer")")) {
          answer = Json::parse(frame->bytes);
          return true;
        }
      }
      return false;
    });
    return answer;
  }

  // The next ticket the feed brings to a client, as it is in the frame.
  std::string NextTicket(const LoopbackClient& t_viewer) {
    std::string ticket;
    Eventually([&ticket, &t_viewer] {
      while (ticket.empty() && t_viewer.Readable()) {
        const auto frame = t_viewer.ReadFrame();
        if (!frame) {
          return true;
        }
        if (frame->opcode == kText && frame->bytes.starts_with(R"({"topic":"arm_ticket")")) {
          ticket = Json::parse(frame->bytes)["data"].value("ticket", "");
        }
      }
      return !ticket.empty();
    });
    return ticket;
  }

  // What a viewer does when somebody presses the button.
  Json AskToArm(const LoopbackClient& t_viewer) { return Ask(t_viewer, ArmFrame(NextTicket(t_viewer))); }

  Json Ask(const LoopbackClient& t_viewer, const std::string& t_frame) {
    t_viewer.SendFrame(kText, t_frame);
    return NextAnswer(t_viewer);
  }

  // Until each side of the graph knows the other.
  bool Met() {
    const bool known = Eventually([this] {
      return robot_->count_clients("/hexapod_bridge/stop") == 1 &&
             robot_->count_clients("/hexapod_bridge/arm_with_ticket") == 1 &&
             robot_->count_subscribers("/hexapod_bridge/arm_ticket") >= 1 &&
             robot_->count_publishers("/gait/settings") == 1 && robot_->count_publishers("/write_interval") == 1 &&
             gateway_->count_services("/hexapod_bridge/stop") == 1 &&
             gateway_->count_services("/hexapod_bridge/arm_with_ticket") == 1 &&
             gateway_->count_publishers("/hexapod_bridge/arm_ticket") == 1;
    });
    SpinAWhile();
    return known;
  }

  std::shared_ptr<GatewayNode> gateway_ = std::make_shared<GatewayNode>(Options());
  rclcpp::Node::SharedPtr robot_ = std::make_shared<rclcpp::Node>("robot");
};

// The rule of this package, first half: the exact list. If it fails, somebody gave viewers
// another way to the robot. Think of joint_command before the list is made longer.
TEST_F(GatewayNodeTest, OffersTheGraphItsNamedCommandsAndNothingElse) {
  const auto graph = robot_->get_node_graph_interface();
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  // Until the subscriptions that wait for a viewer are there: the graph is then complete.
  ASSERT_TRUE(Eventually([this] { return Heard() == kTopics.size(); }));
  // After a client has asked for something, too: nothing it sends may open another way out.
  EXPECT_EQ(Ask(viewer, R"({"topic":"/joint_command","data":{"position":[0.0]}})")["reason"], "malformed");
  EXPECT_NE(LoopbackClient(gateway_->port()).Get("/healthz").find(R"("frames_discarded":1)"), std::string::npos);
  EXPECT_EQ(Ask(viewer, R"({"type":"watch","id":7,"topic":"depth"})")["result"], "accepted");
  ASSERT_TRUE(Eventually([this] { return robot_->count_subscribers(kDepthTopic) == 1; }));
  SpinAWhile();

  EXPECT_EQ(NamesOf(graph->get_publisher_names_and_types_by_node("hexapod_gateway", "/")),
            (Names{"/gait/settings", "/write_interval"}));
  EXPECT_EQ(NamesOf(graph->get_client_names_and_types_by_node("hexapod_gateway", "/")),
            (Names{"/hexapod_bridge/arm_with_ticket", "/hexapod_bridge/stop"}));
  EXPECT_EQ(NamesOf(graph->get_service_names_and_types_by_node("hexapod_gateway", "/")), Names{});
}

// What it listens to, to the letter. Two topics must never be among them: the bridge takes whoever
// reads write_interval or offers servo_ready for a servo node, and then refuses worked-out poses.
TEST_F(GatewayNodeTest, HearsTheTopicsOfTheHelloAndNoOther) {
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  ASSERT_TRUE(Eventually([this] { return Heard() == kTopics.size(); }));
  Names expected(kTopics.begin(), kTopics.end());
  expected.emplace_back("/hexapod_bridge/arm_ticket");
  expected.emplace_back("/parameter_events");  // of rclcpp itself, in every node
  std::ranges::sort(expected);
  EXPECT_EQ(NamesOf(robot_->get_node_graph_interface()->get_subscriber_names_and_types_by_node("hexapod_gateway", "/")),
            expected);
}

// The joypad is there to be looked at. Its state moves the robot, so a gateway that published it
// would be a second joypad in the hands of every client.
TEST_F(GatewayNodeTest, TheJoypadIsPassedOnAndNeverPublished) {
  const auto joypad = robot_->create_publisher<hexapod_msgs::msg::JoypadState>("/joypad/state", 10);
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  ASSERT_TRUE(Eventually([this] { return Heard() == kTopics.size(); }));
  hexapod_msgs::msg::JoypadState pressed;
  pressed.r2 = 0.5;
  pressed.l1 = true;
  Json data;
  ASSERT_TRUE(Eventually([&] {
    joypad->publish(pressed);
    while (viewer.Readable()) {
      const auto frame = viewer.ReadFrame();
      if (frame && frame->bytes.starts_with(R"({"topic":"joypad")")) {
        data = Json::parse(frame->bytes)["data"];
      }
    }
    return !data.empty();
  }));
  EXPECT_EQ(data["l1"], true);
  EXPECT_EQ(data["r1"], false);
  EXPECT_EQ(data["r2"], 0.5);

  EXPECT_EQ(Ask(viewer, R"({"type":"joypad","id":3,"start":true})")["reason"], "unknown_command");
  EXPECT_EQ(Ask(viewer, R"({"topic":"joypad","data":{"start":true}})")["reason"], "malformed");
  EXPECT_EQ(robot_->count_publishers("/joypad/state"), 1U) << "that of the robot";
}

// The rule as it was before viewers could command, for whoever switches that off.
TEST_F(GatewayNodeTest, WithCommandsOffItOffersNothingToTheGraph) {
  gateway_ = std::make_shared<GatewayNode>(Options().append_parameter_override("allow_commands", false));
  FakeRobot robot(*robot_);
  const auto graph = robot_->get_node_graph_interface();
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  ASSERT_TRUE(Eventually([this] { return Heard() == kTopics.size(); }));
  // The graph knows the node by its name, so an empty answer below means nothing is offered.
  const auto heard = graph->get_subscriber_names_and_types_by_node("hexapod_gateway", "/");
  EXPECT_TRUE(std::ranges::all_of(kTopics, [&heard](const char* t_topic) { return heard.contains(t_topic); }));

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

  EXPECT_EQ(NextAnswer(viewer)["reason"], "commands_off");
  for (const std::string& frame : test::FixtureLines("commands.jsonl")) {
    EXPECT_EQ(Ask(viewer, frame)["reason"], "commands_off") << frame;
  }
  EXPECT_EQ(robot.stops + robot.arms, 0);
}

// The second half: whatever a client sends, no pose comes of it, and nothing says "move" but
// the bridge.
TEST_F(GatewayNodeTest, NothingAClientSendsReachesJointCommand) {
  int poses = 0;
  const auto joints = robot_->create_subscription<sensor_msgs::msg::JointState>(
      "/joint_command", 10, [&poses](const sensor_msgs::msg::JointState& /*message*/) { ++poses; });
  const auto gate = robot_->create_subscription<std_msgs::msg::Bool>(
      "/motion_enabled", 10, [&poses](const std_msgs::msg::Bool& /*message*/) { ++poses; });
  FakeRobot robot(*robot_);
  const FakeWalk walk(*robot_);
  ASSERT_TRUE(Met());
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  ASSERT_TRUE(Eventually([this] { return robot_->count_subscribers("/gait/state") == 1; }));
  SpinAWhile();
  Names frames = test::FixtureLines("commands.jsonl");
  for (const std::string hostile :
       {R"({"type":"joint_command","id":1,"name":["L_coxaA"],"position":[1.0]})", R"({"type":"/joint_command","id":1})",
        R"({"type":"motion_enabled","id":1,"data":true})",
        R"({"type":"arm","id":1,"topic":"/joint_command","position":[1.0]})",
        R"({"type":"gait_settings","id":1,"gait":"wave","position":[1.0]})",
        R"({"type":"gait_settings","id":1,"step_length":0.05,"topic":"/joint_command"})",
        R"({"type":"goal","id":1,"topic":"/joint_command","position":[1.0]})",
        R"({"topic":"/joint_command","data":{}})", "[]", "garbage"}) {
    frames.push_back(hostile);
  }
  for (const std::string& frame : frames) {
    const Json answer = Ask(viewer, frame);
    EXPECT_EQ(answer["type"], "answer") << frame;
  }
  SpinAWhile();
  EXPECT_EQ(robot_->count_publishers("/joint_command"), 0U);
  EXPECT_EQ(robot_->count_publishers("/motion_enabled"), 0U);
  EXPECT_EQ(poses, 0);
  // The orders among them did arrive, so the way was open.
  EXPECT_EQ(robot.stops, 1);
  EXPECT_EQ(robot.arms, 1);
  EXPECT_FALSE(robot.armed) << "with a ticket nobody was given";
  EXPECT_EQ(robot.settings.size(), 4U);

  // And a pose would have been noticed.
  const auto publisher = robot_->create_publisher<sensor_msgs::msg::JointState>("/joint_command", 1);
  ASSERT_TRUE(Eventually([&publisher] { return publisher->get_subscription_count() == 1; }));
  publisher->publish(sensor_msgs::msg::JointState());
  EXPECT_TRUE(Eventually([&poses] { return poses == 1; }));
}

TEST_F(GatewayNodeTest, PassesOrdersOnAndSaysWhatTheRobotSaid) {
  FakeRobot robot(*robot_);
  ASSERT_TRUE(Met());
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  EXPECT_EQ(AskToArm(viewer),
            Json::parse(R"({"type":"answer","id":2,"command":"arm","result":"accepted","detail":"armed"})"));
  EXPECT_EQ(Ask(viewer, kStopFrame)["result"], "accepted");
  EXPECT_FALSE(robot.armed);
  robot.refusal = "no valid pose is arriving";
  const Json refused = AskToArm(viewer);
  EXPECT_EQ(refused["reason"], "robot_refused");
  EXPECT_EQ(refused["detail"], "no valid pose is arriving");

  EXPECT_EQ(Ask(viewer, R"({"type":"gait_settings","id":3,"gait":"wave","speed":0.5})")["result"], "accepted");
  EXPECT_EQ(Ask(viewer, R"({"type":"servo_speed","id":4,"interval_ms":200})")["result"], "accepted");
  EXPECT_TRUE(Eventually([&robot] { return robot.settings.size() == 1 && robot.intervals.size() == 1; }));
  EXPECT_EQ(robot.settings.at(0).gait, "wave");
  EXPECT_EQ(robot.settings.at(0).speed, 0.5);
  EXPECT_EQ(robot.intervals.at(0), 200U);
}

TEST_F(GatewayNodeTest, PassesAStepOnWithinTheRangeTheRobotGives) {
  FakeRobot robot(*robot_);
  FakeWalk walk(*robot_);
  ASSERT_TRUE(Met());
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  ASSERT_TRUE(Eventually([this] { return Heard() == kTopics.size(); }));
  SpinAWhile();
  EXPECT_EQ(Ask(viewer, R"({"type":"gait_settings","id":1,"step_length":0.1,"step_height":0.02})")["result"],
            "accepted");
  ASSERT_TRUE(Eventually([&robot] { return robot.settings.size() == 1; }));
  EXPECT_EQ(robot.settings.at(0).step_length, 0.1);
  EXPECT_EQ(robot.settings.at(0).step_height, 0.02);
  EXPECT_EQ(robot.settings.at(0).speed, 0.0);
  EXPECT_EQ(robot.settings.at(0).gait, "");
  EXPECT_EQ(robot.arms, 0) << "a step is no arm";
  EXPECT_EQ(robot.stops, 0) << "nor a stop";

  const Json long_one = Ask(viewer, R"({"type":"gait_settings","id":2,"gait":"wave","step_length":0.101})");
  EXPECT_EQ(long_one["reason"], "out_of_range");
  EXPECT_EQ(long_one["detail"], "the robot takes a step_length from 0.02 to 0.1 m");
  const Json low_one = Ask(viewer, R"({"type":"gait_settings","id":3,"step_height":0.019})");
  EXPECT_EQ(low_one["reason"], "out_of_range");
  EXPECT_EQ(low_one["detail"], "the robot takes a step_height from 0.02 to 0.05 m");
  SpinAWhile();
  EXPECT_EQ(robot.settings.size(), 1U) << "all of a frame or nothing";

  // Another configuration of the robot counts as soon as it says so.
  walk.state.step_length_max = 0.12;
  SpinAWhile();
  EXPECT_EQ(Ask(viewer, R"({"type":"gait_settings","id":4,"step_length":0.12})")["result"], "accepted");
}

// The gait node would refuse a wrong one in its own log only, where the client does not see it.
TEST_F(GatewayNodeTest, SendsNoStepBeforeTheRobotHasSaidItsRange) {
  FakeRobot robot(*robot_);
  ASSERT_TRUE(Met());
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  const std::string step = R"({"type":"gait_settings","id":1,"step_length":0.05})";
  const Json answer = Ask(viewer, step);
  EXPECT_EQ(answer["reason"], "robot_unreachable");
  EXPECT_EQ(answer["detail"], "hexapod_gait has not said which steps it takes");
  EXPECT_EQ(Ask(viewer, R"({"type":"gait_settings","id":2,"speed":0.5})")["result"], "accepted") << "needs no range";
  // One that says nothing of a range, too.
  FakeWalk walk(*robot_);
  walk.state = hexapod_msgs::msg::GaitState();
  ASSERT_TRUE(Eventually([this] { return Heard() == kTopics.size(); }));
  SpinAWhile();
  EXPECT_EQ(Ask(viewer, step)["reason"], "robot_unreachable");
}

// While nobody looks the gateway reads nothing, and the robot may be started anew with another range.
TEST_F(GatewayNodeTest, ForgetsTheRangeWithTheLastClient) {
  FakeRobot robot(*robot_);
  auto walk = std::make_unique<FakeWalk>(*robot_);
  ASSERT_TRUE(Met());
  const std::string step = R"({"type":"gait_settings","id":1,"step_length":0.05})";
  {
    LoopbackClient viewer(gateway_->port());
    viewer.Upgrade();
    ASSERT_TRUE(Eventually([this] { return Heard() == kTopics.size(); }));
    SpinAWhile();
    EXPECT_EQ(Ask(viewer, step)["result"], "accepted");
  }
  ASSERT_TRUE(Eventually([this] { return Heard() == 0; }));
  walk.reset();
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  EXPECT_EQ(Ask(viewer, step)["reason"], "robot_unreachable");
}

TEST_F(GatewayNodeTest, SaysWhenThereIsNobodyToObey) {
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  for (const std::string& frame :
       {kStopFrame, ArmFrame("7"), std::string(R"({"type":"gait_settings","id":3,"gait":"wave"})"),
        std::string(R"({"type":"gait_settings","id":3,"step_length":0.05})"),
        std::string(R"({"type":"servo_speed","id":4,"interval_ms":200})")}) {
    EXPECT_EQ(Ask(viewer, frame)["reason"], "robot_unreachable") << frame;
  }
}

// The stop and the arm are services of their own, and the middleware promises nothing about
// their order: here the arm is held up until after the stop.
TEST_F(GatewayNodeTest, AnArmThatArrivesAfterAStopIsRefusedByTheRobot) {
  FakeRobot robot(*robot_);
  robot.arms_late = true;
  ASSERT_TRUE(Met());
  LoopbackClient one(gateway_->port());
  LoopbackClient other(gateway_->port());
  one.Upgrade();
  other.Upgrade();
  one.SendFrame(kText, ArmFrame(NextTicket(one)));
  ASSERT_TRUE(Eventually([&robot] { return robot.arms == 1; }));
  EXPECT_EQ(Ask(other, kStopFrame)["result"], "accepted");
  EXPECT_EQ(NextAnswer(one)["reason"], "stopped");
  robot.DeliverArm();
  EXPECT_FALSE(robot.armed) << "the arm came after the stop";
  SpinAWhile();
  EXPECT_EQ(robot.stops, 1) << "there is nothing to undo";
  // And a new one counts.
  robot.arms_late = false;
  SpinAWhile();
  EXPECT_EQ(Ask(one, ArmFrame(robot.ticket()))["result"], "accepted");
  EXPECT_TRUE(robot.armed);
}

TEST_F(GatewayNodeTest, AStopOfTheJoypadEndsAnArmOnItsWayToo) {
  FakeRobot robot(*robot_);
  robot.arms_late = true;
  ASSERT_TRUE(Met());
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  viewer.SendFrame(kText, ArmFrame(NextTicket(viewer)));
  ASSERT_TRUE(Eventually([&robot] { return robot.arms == 1; }));
  robot.Stop();
  SpinAWhile();  // the gateway knows the next ticket by now, and must not swap it in
  robot.DeliverArm();
  const Json answer = NextAnswer(viewer);
  EXPECT_EQ(answer.value("reason", ""), "robot_refused");
  EXPECT_EQ(answer.value("detail", ""), "out of date");
  EXPECT_FALSE(robot.armed);
}

// A radio link that comes back delivers what was sent before it was lost, on a connection that
// is still open here, while its viewer has long come back on another one and stopped the robot.
TEST_F(GatewayNodeTest, AStopOnOneConnectionBeatsAnEarlierArmThatArrivesLateOnAnother) {
  FakeRobot robot(*robot_);
  ASSERT_TRUE(Met());
  LoopbackClient lost(gateway_->port());
  LoopbackClient back(gateway_->port());
  lost.Upgrade();
  back.Upgrade();
  // Pressed before the stop: half of it is already here.
  const std::string arm = LoopbackClient::Frame(kText, ArmFrame(NextTicket(lost)));
  const std::size_t half = arm.size() / 2;
  lost.Send(arm.substr(0, half));
  SpinAWhile();
  EXPECT_EQ(Ask(back, kStopFrame)["result"], "accepted");
  // The gateway has handed on the next ticket by now, and must not swap it in.
  ASSERT_FALSE(NextTicket(back).empty());
  SpinAWhile();
  lost.Send(arm.substr(half));
  const Json answer = NextAnswer(lost);
  EXPECT_EQ(answer.value("reason", ""), "robot_refused");
  EXPECT_EQ(answer.value("detail", ""), "out of date");
  EXPECT_EQ(robot.arms, 1) << "it did reach the robot";
  EXPECT_FALSE(robot.armed);
  // Whoever has seen the stop, and arms after it, does arm.
  EXPECT_EQ(Ask(back, ArmFrame(robot.ticket()))["result"], "accepted");
  EXPECT_TRUE(robot.armed);
}

TEST_F(GatewayNodeTest, AnArmWithATicketFromBeforeAStopOfTheJoypadIsRefused) {
  FakeRobot robot(*robot_);
  ASSERT_TRUE(Met());
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  const std::string held = NextTicket(viewer);
  robot.Stop();
  SpinAWhile();
  EXPECT_EQ(Ask(viewer, ArmFrame(held)).value("detail", ""), "out of date");
  EXPECT_FALSE(robot.armed);
}

// Nor is a second press answered with what becomes of the first, whose ticket is another.
TEST_F(GatewayNodeTest, EveryArmCarriesItsOwnTicket) {
  FakeRobot robot(*robot_);
  robot.arms_late = true;
  ASSERT_TRUE(Met());
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  const std::string held = NextTicket(viewer);
  viewer.SendFrame(kText, ArmFrame(held));
  ASSERT_TRUE(Eventually([&robot] { return robot.arms == 1; }));
  robot.Stop();
  robot.arms_late = false;
  EXPECT_EQ(Ask(viewer, ArmFrame(robot.ticket()))["result"], "accepted");
  EXPECT_EQ(robot.arms, 2);
}

TEST_F(GatewayNodeTest, AnArmWithoutAProperTicketReachesNobody) {
  FakeRobot robot(*robot_);
  ASSERT_TRUE(Met());
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  const Names frames{R"({"type":"arm","id":2})", ArmFrame(""), ArmFrame("newest"),
                     R"({"type":"arm","id":2,"ticket":)" + robot.ticket() + "}"};
  for (const std::string& frame : frames) {
    EXPECT_EQ(Ask(viewer, frame)["reason"], "malformed") << frame;
  }
  SpinAWhile();
  EXPECT_EQ(robot.arms, 0);
  EXPECT_NE(LoopbackClient(gateway_->port()).Get("/healthz").find(R"("frames_discarded":4)"), std::string::npos);
}

TEST_F(GatewayNodeTest, AnArmWithoutAnAnswerIsGivenUpAfterItsTicketAndNotRepeated) {
  constexpr int kShortTimeoutMs = 100;
  gateway_ = std::make_shared<GatewayNode>(Options().append_parameter_override("answer_timeout_ms", kShortTimeoutMs));
  FakeRobot robot(*robot_);
  robot.arms_late = true;
  ASSERT_TRUE(Met());
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  const std::string ticket = NextTicket(viewer);
  const auto asked = std::chrono::steady_clock::now();
  EXPECT_EQ(Ask(viewer, ArmFrame(ticket))["reason"], "no_answer");
  // Before that it might still have come true.
  EXPECT_GE(std::chrono::steady_clock::now() - asked, FakeRobot::kTicketLife);
  SpinAWhile();
  EXPECT_EQ(robot.arms, 1);
  EXPECT_EQ(robot.stops, 0) << "somebody else may have armed it since";
  EXPECT_EQ(Ask(viewer, kStopFrame)["result"], "accepted");
}

// Otherwise a viewer would go on offering an arm nobody can take.
TEST_F(GatewayNodeTest, TheTicketsEndWhenTheBridgeFallsSilent) {
  FakeRobot robot(*robot_);
  ASSERT_TRUE(Met());
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  EXPECT_EQ(NextTicket(viewer), robot.ticket());
  robot.hands_out_tickets = false;
  SpinAWhile();
  while (viewer.Readable()) {
    ASSERT_TRUE(viewer.ReadFrame());
  }
  SpinAWhile();
  while (viewer.Readable()) {
    const auto frame = viewer.ReadFrame();
    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->bytes.find("arm_ticket"), std::string::npos) << "a ticket of its own making";
  }
}

// Pressing STOP again is what a person does when the first one seems not to work.
TEST_F(GatewayNodeTest, EveryStopIsSentWhileEarlierOnesAreUnconfirmed) {
  FakeRobot robot(*robot_);
  robot.confirms_late = true;
  ASSERT_TRUE(Met());
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  viewer.SendFrame(kText, kStopFrame);
  ASSERT_TRUE(Eventually([&robot] { return robot.stops == 1; }));
  robot.armed = true;  // with the joypad
  const auto asked = std::chrono::steady_clock::now();
  viewer.SendFrame(kText, R"({"type":"stop","id":5})");
  ASSERT_TRUE(Eventually([&robot] { return robot.stops == 2; }));
  EXPECT_LT(std::chrono::steady_clock::now() - asked, 500ms) << "it waited for the first";
  EXPECT_FALSE(robot.armed);
  // Nor does an arm pass while it is not known what became of them.
  EXPECT_EQ(Ask(viewer, ArmFrame(robot.ticket()))["reason"], "stopped");
  robot.ConfirmStops();
  EXPECT_EQ(NextAnswer(viewer)["result"], "accepted");
  EXPECT_EQ(NextAnswer(viewer)["result"], "accepted");
}

// What the log says about stops while this exists; for one thread.
class StopLog {
 public:
  StopLog() : before_(rcutils_logging_get_output_handler()) {
    lines().clear();
    rcutils_logging_set_output_handler([](const rcutils_log_location_t* /*location*/, int /*severity*/,
                                          const char* /*name*/, rcutils_time_point_value_t /*time*/,
                                          const char* t_format, va_list* t_arguments) {
      std::array<char, 256> text{};
      vsnprintf(text.data(), text.size(), t_format, *t_arguments);
      if (const std::string line(text.data()); line.ends_with("asks for: stop")) {
        lines().push_back(line);
      }
    });
  }
  ~StopLog() { rcutils_logging_set_output_handler(before_); }
  StopLog(const StopLog&) = delete;
  StopLog& operator=(const StopLog&) = delete;
  StopLog(StopLog&&) = delete;
  StopLog& operator=(StopLog&&) = delete;

  static Names& lines() {
    static Names lines;
    return lines;
  }

 private:
  rcutils_logging_output_handler_t before_;
};

TEST_F(GatewayNodeTest, TheLogNamesEveryAddressThatStopsTheRobot) {
  FakeRobot robot(*robot_);
  robot.confirms_late = true;
  ASSERT_TRUE(Met());
  CommandRelay relay(gateway_.get(), 10s);
  SpinAWhile();
  const StopLog log;
  const Reply nobody_waits = [](std::optional<Refusal> /*refusal*/, std::string_view /*detail*/) {};
  for (const std::string peer : {"192.168.1.2", "192.168.1.2", "100.64.0.3", "192.168.1.2"}) {
    relay.Act(Stop{}, peer, nobody_waits);
  }
  EXPECT_TRUE(Eventually([&robot] { return robot.stops == 4; }));
  EXPECT_EQ(StopLog::lines(), (Names{"192.168.1.2 asks for: stop", "100.64.0.3 asks for: stop"}));
}

TEST_F(GatewayNodeTest, AStopThatIsNeverConfirmedIsSaidToBe) {
  constexpr int kShortTimeoutMs = 200;
  gateway_ = std::make_shared<GatewayNode>(Options().append_parameter_override("answer_timeout_ms", kShortTimeoutMs));
  FakeRobot robot(*robot_);
  robot.confirms_late = true;
  ASSERT_TRUE(Met());
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  EXPECT_EQ(Ask(viewer, kStopFrame)["reason"], "no_answer");
  EXPECT_EQ(Ask(viewer, kStopFrame)["reason"], "no_answer");
  EXPECT_EQ(robot.stops, 2);
  // A late word about them is no news, and the way is free again.
  robot.ConfirmStops();
  robot.confirms_late = false;
  SpinAWhile();
  EXPECT_EQ(Ask(viewer, ArmFrame(robot.ticket()))["result"], "accepted");
}

// The executor may hang; /healthz says so, but STOP must not wait for the restart.
TEST_F(GatewayNodeTest, StopsAreSentWhileTheNodeDoesNotSpin) {
  FakeRobot robot(*robot_);
  ASSERT_TRUE(Met());
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  for (int stops = 1; stops <= 3; ++stops) {
    viewer.SendFrame(kText, kStopFrame);
    const auto deadline = std::chrono::steady_clock::now() + 2s;
    while (robot.stops < stops && std::chrono::steady_clock::now() < deadline) {
      rclcpp::spin_some(robot_);
      std::this_thread::sleep_for(5ms);
    }
    ASSERT_EQ(robot.stops, stops);
  }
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

// Of the type a client's change goes out as, the other way: under its own name, digit for digit.
TEST_F(GatewayNodeTest, TellsWhatTheWalkBeganWith) {
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  viewer.ReadFrame();
  const auto defaults = robot_->create_publisher<hexapod_msgs::msg::GaitSettings>("/gait/defaults", 1);
  ASSERT_TRUE(Eventually([&defaults] { return defaults->get_subscription_count() == 1; }));
  hexapod_msgs::msg::GaitSettings message;
  message.gait = "wave";
  message.speed = 1.0;
  message.step_length = 0.0875;
  message.step_height = 0.0325;
  defaults->publish(message);
  SpinAWhile();
  const auto frame = ReadTopic(viewer);
  ASSERT_TRUE(frame);
  const Json heard = Json::parse(frame->bytes);
  EXPECT_EQ(heard["topic"], "gait_defaults");
  EXPECT_EQ(heard["data"], Json::parse(R"({"gait":"wave","speed":1.0,"step_length":0.0875,"step_height":0.0325})"));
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

// With commands off, as the station runs: a layer is no command.
TEST_F(GatewayNodeTest, ReadsALayerOnlyWhileAClientAsksForIt) {
  gateway_ = std::make_shared<GatewayNode>(Options().append_parameter_override("allow_commands", false));
  const auto pictures = robot_->create_publisher<sensor_msgs::msg::CompressedImage>(kDepthTopic, 1);
  LoopbackClient plain(gateway_->port());
  plain.Upgrade();
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  ASSERT_TRUE(Eventually([this] { return Heard() == kTopics.size(); }));
  SpinAWhile();
  EXPECT_EQ(robot_->count_subscribers(kDepthTopic), 0U) << "two clients, and neither asked";

  EXPECT_EQ(Ask(viewer, R"({"type":"watch","id":7,"topic":"depth"})")["result"], "accepted");
  ASSERT_TRUE(Eventually([&pictures] { return pictures->get_subscription_count() == 1; }));
  EXPECT_EQ(robot_->count_subscribers(kInfraredTopic), 0U) << "nobody asked for that one";
  sensor_msgs::msg::CompressedImage picture;
  picture.data = {0xFF, 0xD8, 0xFF, 0xE0};
  picture.header.stamp.nanosec = 5;
  pictures->publish(picture);
  SpinAWhile();
  auto frame = ReadTopic(viewer);
  ASSERT_TRUE(frame);
  EXPECT_EQ(frame->bytes, std::string("\x01\x02\x00\x00\x05\x00\x00\x00\x00\x00\x00\x00\xFF\xD8\xFF\xE0", 16));

  EXPECT_EQ(Ask(viewer, R"({"type":"unwatch","id":8,"topic":"depth"})")["result"], "accepted");
  EXPECT_TRUE(Eventually([this] { return robot_->count_subscribers(kDepthTopic) == 0; }));
  EXPECT_EQ(Heard(), kTopics.size()) << "everything else goes on";
}

TEST_F(GatewayNodeTest, TellsTheEndsOfTheColoursOfTheDepth) {
  gateway_ = std::make_shared<GatewayNode>(
      Options().append_parameter_override("depth_near_m", 0.5).append_parameter_override("depth_far_m", 2.5));
  LoopbackClient viewer(gateway_->port());
  viewer.Upgrade();
  const auto hello = viewer.ReadFrame();
  ASSERT_TRUE(hello);
  EXPECT_NE(hello->bytes.find(R"("optional":true,"near_m":0.5,"far_m":2.5)"), std::string::npos) << hello->bytes;
}

// Without the field a viewer says that the two do not lie on each other, which is what it said before there was one.
TEST_F(GatewayNodeTest, TellsWhetherDepthAndInfraredLieOverTheColourPicture) {
  for (const bool is_aligned : {true, false}) {
    gateway_ = std::make_shared<GatewayNode>(Options().append_parameter_override("depth_alignment", is_aligned));
    LoopbackClient viewer(gateway_->port());
    viewer.Upgrade();
    const auto hello = viewer.ReadFrame();
    ASSERT_TRUE(hello);
    EXPECT_EQ(hello->bytes.find(R"("far_m":4.0,"aligned_to":"colour"})") != std::string::npos, is_aligned)
        << hello->bytes;
    EXPECT_EQ(hello->bytes.find(R"("channel":3,"optional":true,"aligned_to":"colour"})") != std::string::npos,
              is_aligned)
        << hello->bytes;
    EXPECT_EQ(hello->bytes.find("aligned_to") != std::string::npos, is_aligned) << hello->bytes;
  }
}

// A file on the disk of the gateway, and not a word of it to the graph.
TEST_F(GatewayNodeTest, ServesThePointsOfAFileAndOffersTheGraphNoMoreThanWithoutThem) {
  const auto graph = robot_->get_node_graph_interface();
  const auto offered = [&graph] {
    std::array<Names, 4> names{NamesOf(graph->get_publisher_names_and_types_by_node("hexapod_gateway", "/")),
                               NamesOf(graph->get_service_names_and_types_by_node("hexapod_gateway", "/")),
                               NamesOf(graph->get_client_names_and_types_by_node("hexapod_gateway", "/")),
                               NamesOf(graph->get_subscriber_names_and_types_by_node("hexapod_gateway", "/"))};
    return names;
  };
  FakeRobot robot(*robot_);
  ASSERT_TRUE(Met());
  const auto without = offered();
  ASSERT_FALSE(without.at(0).empty());
  EXPECT_TRUE(LoopbackClient(gateway_->port()).Get("/points.pts").starts_with("HTTP/1.1 404")) << "off by default";

  const std::filesystem::path file =
      std::filesystem::temp_directory_path() / std::format("test_gateway_node_{}.pts", getpid());
  gateway_.reset();
  gateway_ = std::make_shared<GatewayNode>(Options().append_parameter_override("points_file", file.string()));
  ASSERT_TRUE(Met());
  EXPECT_EQ(offered(), without);

  const auto answer = [this] { return LoopbackClient(gateway_->port()).Get("/points.pts"); };
  EXPECT_TRUE(answer().starts_with("HTTP/1.1 404")) << "the file is not there yet";
  std::filesystem::copy_file(std::filesystem::path(FIXTURES) / "points.pts", file);
  EXPECT_TRUE(Eventually([&answer] { return answer().ends_with("\r\n\r\n" + test::Fixture("points.pts")); }));
  std::filesystem::remove(file);
  EXPECT_TRUE(Eventually([&answer] { return answer().starts_with("HTTP/1.1 404"); }));
  EXPECT_EQ(offered(), without);
}

TEST_F(GatewayNodeTest, RefusesParametersOutOfRange) {
  // Behind the default far end, below zero, and no number.
  for (const double near_m : {4.0, -0.1, std::numeric_limits<double>::quiet_NaN()}) {
    EXPECT_THROW(GatewayNode(Options().append_parameter_override("depth_near_m", near_m)), std::invalid_argument);
  }
  EXPECT_THROW(GatewayNode(Options().append_parameter_override("depth_far_m", std::numeric_limits<double>::infinity())),
               std::invalid_argument);
  EXPECT_THROW(GatewayNode(Options().append_parameter_override("alive_period_ms", kLongestAlivePeriodMs + 1)),
               std::invalid_argument);
  EXPECT_THROW(GatewayNode(Options().append_parameter_override("alive_period_ms", kShortestAlivePeriodMs - 1)),
               std::invalid_argument);
  EXPECT_NO_THROW(GatewayNode(Options().append_parameter_override("alive_period_ms", kShortestAlivePeriodMs)));
  for (const std::string name : {"feed_rate_hz", "track_rate_hz", "command_rate_hz", "command_rate_total_hz"}) {
    for (const double rate : {0.0, -1.0, 101.0}) {
      EXPECT_THROW(GatewayNode(Options().append_parameter_override(name, rate)), std::invalid_argument) << name << rate;
    }
  }
  for (const int timeout_ms : {99, 10001}) {
    EXPECT_THROW(GatewayNode(Options().append_parameter_override("answer_timeout_ms", timeout_ms)),
                 std::invalid_argument);
  }
  EXPECT_THROW(GatewayNode(rclcpp::NodeOptions().append_parameter_override("port", 65536)), std::invalid_argument);
  EXPECT_THROW(GatewayNode(rclcpp::NodeOptions().append_parameter_override("port", 0).append_parameter_override(
                   "max_clients", 0)),
               std::invalid_argument);
}

}  // namespace
}  // namespace hexapod::gateway

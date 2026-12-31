#include <dlfcn.h>
#include <gtest/gtest.h>
#include <rcl/error_handling.h>
#include <rcl/subscription.h>
#include <stdlib.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <hexapod_msgs/msg/dashboard_log.hpp>
#include <hexapod_msgs/msg/dashboard_obstacles.hpp>
#include <hexapod_msgs/msg/gait_settings.hpp>
#include <hexapod_msgs/msg/gait_state.hpp>
#include <hexapod_msgs/msg/joypad_state.hpp>
#include <memory>
#include <rcl_interfaces/msg/log.hpp>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/camera_info.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <sensor_msgs/msg/imu.hpp>
#include <sensor_msgs/msg/joint_state.hpp>
#include <std_msgs/msg/bool.hpp>
#include <std_msgs/msg/string.hpp>
#include <std_msgs/msg/u_int32.hpp>
#include <string>
#include <thread>
#include <vector>

#include "hexapod_logger/logger_node.h"

/** @brief The topic whose messages cannot be taken, as when the middleware has an error. */
static std::string failing_topic;

// In place of the one of rcl: that of the program is found first. Nothing a publisher can send makes the real one fail.
extern "C" rcl_ret_t rcl_take(const rcl_subscription_t* t_subscription, void* t_message, rmw_message_info_t* t_info,
                              rmw_subscription_allocation_t* t_allocation) {
  if (!failing_topic.empty() && failing_topic == rcl_subscription_get_topic_name(t_subscription)) {
    RCL_SET_ERROR_MSG("made up by the test");
    return RCL_RET_ERROR;
  }
  static const auto real = reinterpret_cast<decltype(&rcl_take)>(dlsym(RTLD_NEXT, "rcl_take"));
  return real(t_subscription, t_message, t_info, t_allocation);
}

namespace hexapod::logger {
namespace {

namespace fs = std::filesystem;
using namespace std::chrono_literals;
using Names = std::vector<std::string>;

/** @brief The logger and a robot made of publishers, on a graph of their own. */
class LoggerNodeTest : public testing::Test {
 protected:
  static void SetUpTestSuite() { rclcpp::init(0, nullptr); }
  static void TearDownTestSuite() { rclcpp::shutdown(); }

  void SetUp() override {
    std::string name = (fs::temp_directory_path() / "hexapod_logger_XXXXXX").string();
    ASSERT_NE(mkdtemp(name.data()), nullptr);
    directory_ = name;
    robot_ = std::make_shared<rclcpp::Node>("robot");
    executor_.add_node(robot_);
  }
  void TearDown() override {
    failing_topic.clear();
    logger_.reset();
    fs::remove_all(directory_);
  }

  void Start(const std::vector<rclcpp::Parameter>& t_more = {}) {
    std::vector<rclcpp::Parameter> parameters{
        {"directory", (directory_ / "log").string()}, {"min_free_mb", 0}, {"silence_ms", 500}, {"rates_period_s", 1.0}};
    parameters.insert(parameters.end(), t_more.begin(), t_more.end());
    logger_ = std::make_shared<LoggerNode>(rclcpp::NodeOptions().parameter_overrides(parameters));
    executor_.add_node(logger_);
  }

  bool SpinUntil(const std::function<bool()>& t_done, const std::chrono::milliseconds t_limit = 10s) {
    const auto end = std::chrono::steady_clock::now() + t_limit;
    while (std::chrono::steady_clock::now() < end) {
      executor_.spin_some(20ms);
      if (t_done()) {
        return true;
      }
    }
    return false;
  }

  void SpinFor(const std::chrono::milliseconds t_time) {
    SpinUntil([] { return false; }, t_time);
  }

  [[nodiscard]] std::vector<Json> Lines() const {
    std::vector<Json> lines;
    std::error_code none;
    for (const auto& entry : fs::directory_iterator(directory_ / "log", none)) {
      std::ifstream file(entry.path());
      for (std::string line; std::getline(file, line);) {
        // The last one may be half written.
        if (auto json = Json::parse(line, nullptr, false); !json.is_discarded()) {
          lines.push_back(std::move(json));
        }
      }
    }
    return lines;
  }

  /** @brief The lines whose field has that value, of a kind. */
  [[nodiscard]] std::vector<Json> Lines(const std::string& t_kind, const std::string& t_field,
                                        const std::string& t_value) const {
    std::vector<Json> found;
    for (const Json& line : Lines()) {
      if (line["kind"] == t_kind && line.value(t_field, "") == t_value) {
        found.push_back(line);
      }
    }
    return found;
  }

  bool WaitForEvent(const std::string& t_what) {
    return SpinUntil([&] { return !Lines("event", "event", t_what).empty(); });
  }

  template <typename Message>
  std::shared_ptr<rclcpp::Publisher<Message>> Offer(const std::string& t_topic) {
    return robot_->create_publisher<Message>(t_topic, rclcpp::QoS(10));
  }

  [[nodiscard]] Names ReadByLogger() const {
    Names read;
    const auto graph = robot_->get_node_graph_interface();
    for (const auto& [topic, types] : graph->get_subscriber_names_and_types_by_node("hexapod_logger", "/")) {
      read.push_back(topic);
    }
    return read;
  }

  fs::path directory_;
  rclcpp::Node::SharedPtr robot_;
  std::shared_ptr<LoggerNode> logger_;
  rclcpp::executors::SingleThreadedExecutor executor_;
};

// The logger is the memory of the robot, not another hand on it.
TEST_F(LoggerNodeTest, OffersTheGraphNothingButItsFeed) {
  Start();
  SpinFor(2500ms);
  Names offered;
  const auto graph = robot_->get_node_graph_interface();
  for (const auto& [topic, types] : graph->get_publisher_names_and_types_by_node("hexapod_logger", "/")) {
    offered.push_back(topic);
  }
  EXPECT_EQ(offered, Names{"/dashboard/log"});
  EXPECT_TRUE(robot_->get_service_names_and_types_by_node("hexapod_logger", "/").empty());
  EXPECT_TRUE(robot_->get_node_graph_interface()->get_client_names_and_types_by_node("hexapod_logger", "/").empty());
}

// Whoever reads write_interval is a servo node to the bridge, whoever reads the settings of the
// walk is the gait node to the gateway, and whoever reads the obstacles makes the preview fetch
// the raw depth over the cable. Each of them asks its publisher as is done here.
TEST_F(LoggerNodeTest, FindsTopicsButNeverReadsTheForbiddenOnes) {
  const auto counted = Offer<std_msgs::msg::String>("dashboard/hud");
  const auto interval = Offer<std_msgs::msg::UInt32>("write_interval");
  const auto other_interval = Offer<std_msgs::msg::UInt32>("robot/write_interval");
  const auto settings = Offer<hexapod_msgs::msg::GaitSettings>("gait/settings");
  const auto other_settings = Offer<hexapod_msgs::msg::GaitSettings>("robot/gait/settings");
  const auto picture = Offer<sensor_msgs::msg::Image>("d455/color/image_raw");
  const auto obstacles = Offer<hexapod_msgs::msg::DashboardObstacles>("dashboard/obstacles");
  Start();
  // The topic that is counted shows that the discovery has run.
  ASSERT_TRUE(SpinUntil([&] { return counted->get_subscription_count() > 0; }));
  SpinFor(2500ms);
  EXPECT_EQ(interval->get_subscription_count(), 0U);
  EXPECT_EQ(other_interval->get_subscription_count(), 0U);
  EXPECT_EQ(settings->get_subscription_count(), 0U);
  EXPECT_EQ(other_settings->get_subscription_count(), 0U);
  EXPECT_EQ(picture->get_subscription_count(), 0U);
  EXPECT_EQ(obstacles->get_subscription_count(), 0U);
  const Names read = ReadByLogger();
  EXPECT_EQ(std::ranges::count_if(read, [](const auto& t_name) { return t_name.ends_with("write_interval"); }), 0);

  const auto found = Lines("event", "event", "topics_found");
  ASSERT_FALSE(found.empty());
  EXPECT_TRUE(found[0]["data"]["not_counted"].contains("/write_interval")) << "and says so: " << found[0].dump();
}

// Any program may publish any bytes as the name of a joint: that must not end the log.
TEST_F(LoggerNodeTest, ANameThatIsNoTextDoesNotEndIt) {
  const auto pose = Offer<sensor_msgs::msg::JointState>("joint_command");
  Start();
  ASSERT_TRUE(SpinUntil([&] { return pose->get_subscription_count() > 0; }));
  sensor_msgs::msg::JointState command;
  command.name = {"\xff"};
  command.position = {1.0};
  pose->publish(command);
  EXPECT_TRUE(SpinUntil([this] { return !Lines("data", "topic", "/joint_command").empty(); }));
}

// Said once, before the logger was there, as /robot_description is.
TEST_F(LoggerNodeTest, HearsAMessageThatIsKeptForWhoeverComesLater) {
  const auto kept =
      robot_->create_publisher<std_msgs::msg::String>("robot_description", rclcpp::QoS(1).transient_local());
  kept->publish(std_msgs::msg::String());
  Start();
  EXPECT_TRUE(SpinUntil([this] {
    const auto lines = Lines();
    return std::ranges::any_of(lines, [](const Json& t_line) {
      const auto topic = "/topics/~1robot_description/age_s"_json_pointer;
      return t_line["kind"] == "rates" && t_line.contains(topic) && !t_line.at(topic).is_null();
    });
  }));
}

TEST_F(LoggerNodeTest, WritesDownAnArmAndAStopWithItsReason) {
  const auto motion = Offer<std_msgs::msg::Bool>("motion_enabled");
  const auto said = robot_->create_publisher<rcl_interfaces::msg::Log>("/rosout", rclcpp::RosoutQoS());
  Start();
  ASSERT_TRUE(SpinUntil([&] { return motion->get_subscription_count() > 0 && said->get_subscription_count() > 0; }));
  std_msgs::msg::Bool armed;
  motion->publish(armed);
  ASSERT_TRUE(WaitForEvent("first_heard_stopped"));
  armed.data = true;
  motion->publish(armed);
  ASSERT_TRUE(WaitForEvent("armed"));
  armed.data = false;
  motion->publish(armed);
  rcl_interfaces::msg::Log reason;
  reason.level = rcl_interfaces::msg::Log::WARN;
  reason.name = "hexapod_bridge";
  reason.msg = "stopped: STOP (playstation) was pressed. Arm again to move";
  said->publish(reason);
  ASSERT_TRUE(WaitForEvent("stopped"));
  EXPECT_EQ(Lines("event", "event", "stopped")[0]["data"]["why"], "STOP (playstation) was pressed");
  EXPECT_EQ(Lines("log", "source", "hexapod_bridge").size(), 1U);
}

TEST_F(LoggerNodeTest, WritesTheDataAndTheSilence) {
  const auto pose = Offer<sensor_msgs::msg::JointState>("joint_command");
  const auto gait = Offer<hexapod_msgs::msg::GaitState>("gait/state");
  Start();
  ASSERT_TRUE(SpinUntil([&] { return pose->get_subscription_count() > 0 && gait->get_subscription_count() > 0; }));
  sensor_msgs::msg::JointState command;
  command.name = {"L_coxaA"};
  hexapod_msgs::msg::GaitState walk;
  walk.gait = "tripod";
  walk.tilt_from_joypad = true;
  walk.body_x = 0.012;
  walk.body_y = -0.03;
  walk.body_z = 0.02;
  const auto begun = std::chrono::steady_clock::now();
  for (int i = 0; i < 50; ++i) {
    // One pose of the fifty is far off, between two samples or not.
    command.position = {i == 25 ? 1.0 : 1.5};
    pose->publish(command);
    walk.base_x = 0.001 * i;
    gait->publish(walk);
    SpinFor(20ms);
  }
  const std::chrono::duration<double> took = std::chrono::steady_clock::now() - begun;
  ASSERT_TRUE(SpinUntil([&] { return Lines("event", "event", "topic_silent").size() >= 2; }));
  // Only a window that lies wholly in the silence has nothing in it.
  EXPECT_TRUE(SpinUntil([this] {
    const auto lines = Lines();
    const auto newest = std::ranges::find_if(lines.rbegin(), lines.rend(),
                                             [](const Json& t_line) { return t_line["kind"] == "rates"; });
    return newest != lines.rend() && (*newest)["state"]["walk"].is_null() &&
           (*newest)["topics"]["/gait/state"]["hz"] == 0.0;
  })) << "it fell silent";

  double jump = 0.0;
  for (const Json& line : Lines("data", "topic", "/joint_command")) {
    jump = std::max(jump, line["data"].value("/jump/deg"_json_pointer, 0.0));
  }
  EXPECT_NEAR(jump, 28.65, 0.01);
  const auto steps = Lines("data", "topic", "/gait/state");
  EXPECT_GE(steps.size(), 5U);
  EXPECT_LE(static_cast<double>(steps.size()), (10.0 * took.count()) + 3.0) << "ten a second of the fifty";
  EXPECT_EQ(steps.back()["data"]["base"][0], 0.049) << "the last one is there";
  EXPECT_EQ(steps.back()["data"]["tilt_from_joypad"], true);
  EXPECT_EQ(steps.back()["data"]["body_shift"], Json::array({0.012, -0.03})) << "ahead, then to the left";
  EXPECT_EQ(steps.back()["data"]["body"], Json::array({0.02, 0.0, 0.0, 0.0})) << "as in the files from before";
  EXPECT_EQ(Lines("event", "event", "tilt_on").size(), 1U);
}

TEST_F(LoggerNodeTest, ABodyPushedByTheArrowsIsNotAtItsRest) {
  const auto gait = Offer<hexapod_msgs::msg::GaitState>("gait/state");
  Start();
  ASSERT_TRUE(SpinUntil([&] { return gait->get_subscription_count() > 0; }));
  int recentred = 0;
  for (double hexapod_msgs::msg::GaitState::* const shift :
       {&hexapod_msgs::msg::GaitState::body_x, &hexapod_msgs::msg::GaitState::body_y}) {
    hexapod_msgs::msg::GaitState walk;
    walk.*shift = -0.01;
    gait->publish(walk);
    // Longer than the time between two fetches, so that a wrong line would be here.
    SpinFor(300ms);
    EXPECT_EQ(Lines("event", "event", "body_recentred").size(), recentred);
    gait->publish(hexapod_msgs::msg::GaitState{});
    ++recentred;
    EXPECT_TRUE(SpinUntil([&] { return Lines("event", "event", "body_recentred").size() == recentred; }));
  }
}

// The camera sends these for whoever reads them, so the logger would be what makes it work.
TEST_F(LoggerNodeTest, DoesNotWakeTheCamera) {
  const auto gyro = Offer<sensor_msgs::msg::Imu>("d455/gyro/sample");
  const auto infrared = Offer<sensor_msgs::msg::CameraInfo>("d455/infra1/camera_info");
  const auto colour = Offer<sensor_msgs::msg::CameraInfo>("d455/color/camera_info");
  Start({{"camera_info_topics", Names{"/d455/color/camera_info"}}});
  ASSERT_TRUE(WaitForEvent("topics_found"));
  EXPECT_EQ(gyro->get_subscription_count(), 0U);
  EXPECT_EQ(infrared->get_subscription_count(), 0U);
  EXPECT_EQ(colour->get_subscription_count(), 1U);
}

// The samples are kept as bytes, and only the one that is written is taken apart.
TEST_F(LoggerNodeTest, WritesTheNewestImuSampleAFewTimesASecond) {
  const auto imu = Offer<sensor_msgs::msg::Imu>("d455/gyro/sample");
  Start({{"imu_rate_hz", 2.0}});
  ASSERT_TRUE(SpinUntil([&] { return imu->get_subscription_count() > 0; }));
  const auto begun = std::chrono::steady_clock::now();
  sensor_msgs::msg::Imu sample;
  for (int i = 1; i <= 200; ++i) {
    sample.angular_velocity.x = i;
    sample.header.stamp.sec = i;
    imu->publish(sample);
    SpinFor(10ms);
  }
  EXPECT_TRUE(SpinUntil([this] {
    const auto written = Lines("data", "topic", "/d455/gyro/sample");
    return !written.empty() && written.back()["data"]["gyro"][0] == 200;
  }));
  const auto lines = Lines("data", "topic", "/d455/gyro/sample");
  // A busy machine takes longer over it, and then there are more.
  const std::chrono::duration<double> took = std::chrono::steady_clock::now() - begun;
  EXPECT_GE(lines.size(), 3U);
  EXPECT_LE(static_cast<double>(lines.size()), (2.3 * took.count()) + 1.0);
  EXPECT_FALSE(lines.back()["data"].contains("accel")) << "that sensor is not in this message";
  // Each line has the sample that was the last one then: as many came until there as its number says.
  int came = 0;
  for (const Json& line : lines) {
    came += line["data"]["messages"].get<int>();
    EXPECT_EQ(line["data"]["gyro"][0], came);
    EXPECT_EQ(line["stamp"], FormatUtc(WallTime{std::chrono::seconds{came}}));
  }
  EXPECT_EQ(came, 200) << "none is lost between two fetches";
}

// Nobody waits for a message: they are counted when the queue is emptied, many at a time.
TEST_F(LoggerNodeTest, CountsEveryMessageOfAQueue) {
  const auto counted = Offer<std_msgs::msg::String>("dashboard/hud");
  Start();
  ASSERT_TRUE(SpinUntil([&] { return counted->get_subscription_count() > 0; }));
  const std::string topic = "/dashboard/hud";
  const auto rates = [&] {
    std::vector<Json> found;
    for (const Json& line : Lines()) {
      if (line["kind"] == "rates" && line["topics"].contains(topic)) {
        found.push_back(line);
      }
    }
    return found;
  };
  ASSERT_TRUE(SpinUntil([&] { return !rates().empty(); }));
  const std::size_t before = rates().size();
  std_msgs::msg::String text;
  text.data = std::string(100, 'x');
  for (int i = 0; i < 90; ++i) {
    counted->publish(text);
    std::this_thread::sleep_for(1ms);
  }
  ASSERT_TRUE(SpinUntil([&] { return rates().size() >= before + 2; }));
  double messages = 0.0;
  double bytes = 0.0;
  const auto lines = rates();
  for (std::size_t i = before; i < lines.size(); ++i) {
    const Json& rate = lines[i]["topics"][topic];
    messages += rate["hz"].get<double>() * lines[i]["period_s"].get<double>();
    bytes += rate["kb_s"].get<double>() * lines[i]["period_s"].get<double>() * 1000.0;
  }
  EXPECT_NEAR(messages, 90.0, 1.0);
  EXPECT_NEAR(bytes, 90.0 * 109.0, 400.0) << "a hundred letters and what a text has around it";
}

// They come on two topics and are fetched together, the later one first by the names of the topics.
TEST_F(LoggerNodeTest, WhatCameBetweenTwoFetchesIsHandledInItsOrder) {
  const auto motion = Offer<std_msgs::msg::Bool>("motion_enabled");
  const auto source = Offer<std_msgs::msg::String>("pose_source");
  Start();
  ASSERT_TRUE(SpinUntil([&] { return motion->get_subscription_count() > 0 && source->get_subscription_count() > 0; }));
  std_msgs::msg::String whose;
  whose.data = "walk";
  source->publish(whose);
  motion->publish(std_msgs::msg::Bool());
  ASSERT_TRUE(WaitForEvent("first_heard_stopped"));
  // The change of source came first, while the robot was stopped, so it is no warning.
  whose.data = "maya";
  source->publish(whose);
  std::this_thread::sleep_for(30ms);
  std_msgs::msg::Bool armed;
  armed.data = true;
  motion->publish(armed);
  std::this_thread::sleep_for(150ms);
  ASSERT_TRUE(WaitForEvent("armed"));
  const auto changes = Lines("event", "event", "pose_source");
  ASSERT_FALSE(changes.empty());
  EXPECT_EQ(changes.back()["data"]["now"], "maya");
  EXPECT_EQ(changes.back()["level"], "info");
  EXPECT_LT(changes.back()["t"], Lines("event", "event", "armed")[0]["t"]) << "the times they came at";
}

// `docker compose stop` ends the context first. What came since the last fetch is in the queues only:
// this logger never fetches, nobody spins it.
TEST_F(LoggerNodeTest, WhatWaitsInTheQueuesWhenItEndsIsWritten) {
  const auto motion = Offer<std_msgs::msg::Bool>("motion_enabled");
  const auto said = robot_->create_publisher<rcl_interfaces::msg::Log>("/rosout", rclcpp::RosoutQoS());
  auto logger = std::make_shared<LoggerNode>(
      rclcpp::NodeOptions().parameter_overrides({{"directory", (directory_ / "log").string()}, {"min_free_mb", 0}}));
  ASSERT_TRUE(SpinUntil([&] { return motion->get_subscription_count() > 0 && said->get_subscription_count() > 0; }));
  std_msgs::msg::Bool armed;
  armed.data = true;
  motion->publish(armed);
  std::this_thread::sleep_for(5ms);
  armed.data = false;
  motion->publish(armed);
  rcl_interfaces::msg::Log reason;
  reason.level = rcl_interfaces::msg::Log::WARN;
  reason.name = "hexapod_bridge";
  reason.msg = "stopped: the stream fell silent. Arm again to move";
  said->publish(reason);
  std::this_thread::sleep_for(200ms);
  EXPECT_TRUE(Lines("event", "event", "stopped").empty());
  rclcpp::shutdown();
  logger.reset();
  rclcpp::init(0, nullptr);
  const auto stopped = Lines("event", "event", "stopped");
  ASSERT_EQ(stopped.size(), 1U);
  EXPECT_EQ(stopped[0]["data"]["why"], "the stream fell silent");
  EXPECT_EQ(Lines("log", "source", "hexapod_bridge").size(), 1U);
  EXPECT_EQ(Lines().back()["event"], "logger_ended") << "after all of it";
}

// rclcpp tells it to who waits in an executor, and nobody does.
TEST_F(LoggerNodeTest, SaysOnceThatAPublisherOffersLessThanIsAskedFor) {
  const auto gait = robot_->create_publisher<hexapod_msgs::msg::GaitState>("gait/state", rclcpp::QoS(10).best_effort());
  Start();
  ASSERT_TRUE(SpinUntil([this] { return !Lines("event", "event", "topic_mismatch").empty(); }));
  SpinFor(4500ms);
  const auto told = Lines("event", "event", "topic_mismatch");
  ASSERT_EQ(told.size(), 1U) << "once";
  EXPECT_EQ(told[0]["level"], "warn");
  EXPECT_EQ(told[0]["text"],
            "/gait/state: a publisher offers best effort and the logger asks reliable: nothing will be heard from "
            "robot");
  EXPECT_TRUE(Lines("event", "event", "topic_never_heard").empty()) << "why is told already";
}

TEST_F(LoggerNodeTest, SaysThatATopicItNeedsIsOfferedAndNeverHeard) {
  const auto gait = Offer<hexapod_msgs::msg::GaitState>("gait/state");
  // A bridge that is stopped offers it and sends nothing: that is as it should be.
  const auto pose = Offer<sensor_msgs::msg::JointState>("joint_command");
  Start();
  ASSERT_TRUE(WaitForEvent("topic_never_heard"));
  SpinFor(2500ms);
  const auto told = Lines("event", "event", "topic_never_heard");
  ASSERT_EQ(told.size(), 1U);
  EXPECT_EQ(told[0]["data"]["topic"], "/gait/state");
}

// More than the queue holds, while the logger does not get to look.
TEST_F(LoggerNodeTest, SaysHowManyMessagesAFullQueueLost) {
  const auto motion = Offer<std_msgs::msg::Bool>("motion_enabled");
  Start();
  ASSERT_TRUE(SpinUntil([&] { return motion->get_subscription_count() > 0; }));
  motion->publish(std_msgs::msg::Bool());
  ASSERT_TRUE(WaitForEvent("first_heard_stopped"));
  for (int i = 0; i < 80; ++i) {
    motion->publish(std_msgs::msg::Bool());
    std::this_thread::sleep_for(1ms);
  }
  ASSERT_TRUE(WaitForEvent("messages_missed"));
  const Json missed = Lines("event", "event", "messages_missed")[0];
  EXPECT_EQ(missed["data"]["topic"], "/motion_enabled");
  EXPECT_EQ(missed["data"]["messages"], 30) << "the queue holds fifty";
}

// The reason of a stop is such a line. A node that says nothing is no event, one line that was lost is.
TEST_F(LoggerNodeTest, SaysThatLinesOfRosoutWereLost) {
  const auto said = robot_->create_publisher<rcl_interfaces::msg::Log>("/rosout", rclcpp::RosoutQoS());
  Start();
  ASSERT_TRUE(SpinUntil([&] { return said->get_subscription_count() > 0; }));
  rcl_interfaces::msg::Log line;
  line.level = rcl_interfaces::msg::Log::WARN;
  line.name = "hexapod_bridge";
  SpinFor(2500ms);
  EXPECT_TRUE(Lines("event", "event", "topic_never_heard").empty());
  said->publish(line);
  ASSERT_TRUE(SpinUntil([this] { return !Lines("log", "source", "hexapod_bridge").empty(); }));
  const std::size_t queue = rclcpp::RosoutQoS().depth();
  for (std::size_t i = 0; i < queue + 30; ++i) {
    said->publish(line);
  }
  ASSERT_TRUE(WaitForEvent("messages_missed"));
  const Json missed = Lines("event", "event", "messages_missed")[0];
  EXPECT_EQ(missed["data"]["topic"], "/rosout");
  EXPECT_EQ(missed["data"]["messages"], 30);
}

// One that does not fit must not hide that the one that does is silent.
TEST_F(LoggerNodeTest, SaysBothThatOneDoesNotFitAndThatTheOtherIsSilent) {
  const auto other =
      robot_->create_publisher<hexapod_msgs::msg::GaitState>("gait/state", rclcpp::QoS(10).best_effort());
  const auto gait = Offer<hexapod_msgs::msg::GaitState>("gait/state");
  const auto joypad = Offer<hexapod_msgs::msg::JoypadState>("joypad/state");
  Start();
  ASSERT_TRUE(SpinUntil([this] { return Lines("event", "event", "topic_never_heard").size() >= 2; }));
  EXPECT_EQ(Lines("event", "event", "topic_mismatch").size(), 1U);
  const auto told = Lines("event", "event", "topic_never_heard");
  EXPECT_EQ(told[0]["data"]["topic"], "/gait/state");
  EXPECT_EQ(told[0]["level"], "warn");
  EXPECT_EQ(told[1]["data"]["topic"], "/joypad/state");
  EXPECT_EQ(told[1]["level"], "info");
  EXPECT_TRUE(told[1]["text"].get<std::string>().ends_with(": the joypad is off or not paired"));
}

// Bytes that are no message of their type, on a topic that is taken apart after it was fetched.
TEST_F(LoggerNodeTest, ASampleThatCannotBeReadIsSaidOnceAndTheRestGoesOn) {
  const auto imu = robot_->create_generic_publisher("d455/gyro/sample", "sensor_msgs/msg/Imu", rclcpp::QoS(10));
  const auto motion = Offer<std_msgs::msg::Bool>("motion_enabled");
  Start({{"imu_rate_hz", 10.0}});
  ASSERT_TRUE(SpinUntil([&] { return imu->get_subscription_count() > 0 && motion->get_subscription_count() > 0; }));
  rclcpp::SerializedMessage broken(8);
  auto& bytes = broken.get_rcl_serialized_message();
  std::fill_n(bytes.buffer, 8, std::uint8_t{0xff});
  bytes.buffer[0] = 0;
  bytes.buffer[1] = 1;
  bytes.buffer_length = 8;
  for (int i = 0; i < 10; ++i) {
    imu->publish(broken);
    ASSERT_NO_THROW(SpinFor(120ms));
  }
  motion->publish(std_msgs::msg::Bool());
  EXPECT_TRUE(WaitForEvent("first_heard_stopped"));
  const auto told = Lines("event", "event", "topic_unreadable");
  ASSERT_EQ(told.size(), 1U);
  EXPECT_EQ(told[0]["data"]["topic"], "/d455/gyro/sample");
}

// The executor caught what a take throws; now nobody but the logger does.
TEST_F(LoggerNodeTest, ATakeThatFailsIsSaidOnceAndTheOtherTopicsGoOn) {
  const auto motion = Offer<std_msgs::msg::Bool>("motion_enabled");
  const auto pose = Offer<std_msgs::msg::String>("pose_source");
  Start({{"data_repeat_s", 1.0}});
  ASSERT_TRUE(SpinUntil([&] { return motion->get_subscription_count() > 0 && pose->get_subscription_count() > 0; }));
  failing_topic = "/motion_enabled";
  motion->publish(std_msgs::msg::Bool());
  std_msgs::msg::String walk;
  walk.data = "walk";
  pose->publish(walk);
  EXPECT_NO_THROW(EXPECT_TRUE(WaitForEvent("pose_source"))) << "it comes after the one that fails";
  EXPECT_NO_THROW(SpinFor(1500ms));
  const auto told = Lines("event", "event", "topic_unreadable");
  ASSERT_EQ(told.size(), 1U);
  EXPECT_EQ(told[0]["data"]["topic"], "/motion_enabled");
  failing_topic.clear();
  EXPECT_TRUE(WaitForEvent("first_heard_stopped")) << "and is read again once it can be";
  failing_topic = "/motion_enabled";
  EXPECT_NO_THROW(EXPECT_TRUE(SpinUntil([this] { return Lines("event", "event", "topic_unreadable").size() == 2; })))
      << "the same failure after it worked is a new one";
}

TEST_F(LoggerNodeTest, SaysThatAnOldSettingDoesNothing) {
  Start({{"camera_info_topic", "/d455/color/camera_info"}});
  const auto told = [this] { return Lines("event", "event", "setting_unknown"); };
  ASSERT_TRUE(SpinUntil([&] { return !told().empty(); }));
  ASSERT_EQ(told().size(), 1U) << "those that are known are not named";
  EXPECT_EQ(told()[0]["data"]["setting"], "camera_info_topic");
}

TEST_F(LoggerNodeTest, TheFeedCarriesTheLastLines) {
  hexapod_msgs::msg::DashboardLog last;
  const auto reader = robot_->create_subscription<hexapod_msgs::msg::DashboardLog>(
      "dashboard/log", 1, [&last](const hexapod_msgs::msg::DashboardLog& t_message) { last = t_message; });
  Start({{"feed_lines", 2}});
  ASSERT_TRUE(SpinUntil([&] { return last.first > 0; }));
  EXPECT_EQ(last.text.size(), 2U);
  EXPECT_EQ(last.stamp.size(), 2U);
  EXPECT_EQ(last.level.size(), 2U);
  EXPECT_EQ(last.source.size(), 2U);
  EXPECT_FALSE(last.file.empty());
  EXPECT_EQ(last.problem, "");
}

// A folder that cannot be written must not end the node, and the panel has to say it.
TEST_F(LoggerNodeTest, ADiskThatRefusesIsSaidAndTheRestGoesOn) {
  std::ofstream(directory_ / "file") << "x";
  hexapod_msgs::msg::DashboardLog last;
  const auto reader = robot_->create_subscription<hexapod_msgs::msg::DashboardLog>(
      "dashboard/log", 1, [&last](const hexapod_msgs::msg::DashboardLog& t_message) { last = t_message; });
  Start({{"directory", (directory_ / "file" / "log").string()}});
  ASSERT_TRUE(SpinUntil([&] { return !last.problem.empty(); }));
  EXPECT_EQ(last.file, "");
  EXPECT_FALSE(last.text.empty()) << "what happens is still told";
}

TEST_F(LoggerNodeTest, RefusesSettingsThatMakeNoSense) {
  EXPECT_THROW(Start({{"directory", ""}}), std::invalid_argument);
  EXPECT_THROW(Start({{"total_mb", 20}, {"file_mb", 20}}), std::invalid_argument);
  EXPECT_THROW(Start({{"data_rate_hz", 0.0}}), std::invalid_argument);
}

}  // namespace
}  // namespace hexapod::logger

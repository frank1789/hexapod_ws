#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <regex>
#include <set>
#include <sstream>
#include <string>

#include "hexapod_logger/topic_rules.h"

namespace hexapod::logger {
namespace {

// Whoever reads it is a servo node to the bridge, which then refuses the worked-out poses of Maya.
TEST(TopicRules, WriteIntervalIsNeverReadUnderAnyNamespace) {
  for (const char* topic : {"/write_interval", "write_interval", "/robot/write_interval", "/a/b/write_interval"}) {
    EXPECT_TRUE(WhyNotCounted(topic, "std_msgs/msg/UInt32")) << topic;
  }
  EXPECT_FALSE(WhyNotCounted("/write_interval_report", "std_msgs/msg/UInt32"));
  EXPECT_FALSE(WhyNotCounted("/write_interval/age", "std_msgs/msg/UInt32"));
}

// The gateway refuses a change of the walk while nobody reads it: the logger must not be that somebody.
TEST(TopicRules, GaitSettingsAreNeverReadUnderAnyNamespace) {
  for (const char* topic : {"/gait/settings", "gait/settings", "/robot/gait/settings"}) {
    EXPECT_TRUE(WhyNotCounted(topic, "hexapod_msgs/msg/GaitSettings")) << topic;
  }
  EXPECT_FALSE(WhyNotCounted("/other_gait/settings", "hexapod_msgs/msg/GaitSettings"));
  EXPECT_FALSE(WhyNotCounted("/gait/state", "hexapod_msgs/msg/GaitState"));
}

/**
 * Every place of the workspace that asks how many read a topic. The rules above keep the logger
 * from being counted at each of them; a new one fails here until somebody has looked whether the
 * logger reads that topic, added it to the rules if so, and then to this list.
 */
TEST(TopicRules, KnowsEveryNodeThatCountsItsReaders) {
  const std::set<std::string> known{
      "hexapod_bridge/src/bridge_node.cc: count_subscribers(kTopicWriteInterval)",
      "hexapod_gateway/src/command_relay.cc: gait_publisher_->get_subscription_count",
      "hexapod_gateway/src/command_relay.cc: interval_publisher_->get_subscription_count",
      "hexapod_perception/src/preview_node.cc: colour_publisher_->get_subscription_count",
      "hexapod_perception/src/preview_node.cc: infrared_publisher_->get_subscription_count",
      "hexapod_perception/src/preview_node.cc: obstacle_publisher_->get_subscription_count",
      "hexapod_perception/src/preview_node.cc: publisher_->get_subscription_count",
  };
  const std::regex asks(
      R"(\w+(->|\.)(get_subscription_count|get_intra_process_subscription_count)|count_subscribers\(\w+\)|get_subscriptions_info_by_topic|get_subscriber_names_and_types\w*|matched_callback)");
  std::set<std::string> found;
  namespace fs = std::filesystem;
  for (const auto& entry : fs::recursive_directory_iterator(WORKSPACE_SOURCES)) {
    const std::string path = fs::relative(entry.path(), WORKSPACE_SOURCES).generic_string();
    const auto kind = entry.path().extension();
    if ((kind != ".cc" && kind != ".h") || path.starts_with("hexapod_logger/")) {
      continue;
    }
    std::ifstream file(entry.path());
    std::ostringstream text;
    text << file.rdbuf();
    const std::string code = text.str();
    for (std::sregex_iterator match(code.begin(), code.end(), asks), end; match != end; ++match) {
      found.insert(path + ": " + match->str());
    }
  }
  EXPECT_EQ(found, known);
}

TEST(TopicRules, NoPictureAndNoPointCloudIsRead) {
  for (const char* type :
       {"sensor_msgs/msg/Image", "sensor_msgs/msg/CompressedImage", "sensor_msgs/msg/PointCloud2",
        "sensor_msgs/msg/PointCloud", "stereo_msgs/msg/DisparityImage", "theora_image_transport/msg/Packet",
        "realsense2_camera_msgs/msg/RGBD", "realsense2_camera_msgs/msg/Metadata"}) {
    EXPECT_TRUE(WhyNotCounted("/anything", type)) << type;
  }
}

// realsense2_camera asks before each message whether anybody reads it.
TEST(TopicRules, WhatTheCameraSendsForItsReadersAloneIsLeftAlone) {
  EXPECT_TRUE(WhyNotCounted("/d455/infra1/camera_info", "sensor_msgs/msg/CameraInfo"));
  EXPECT_TRUE(WhyNotCounted("/d455/gyro/sample", "sensor_msgs/msg/Imu"));
  EXPECT_TRUE(WhyNotCounted("/d455/accel/sample", "sensor_msgs/msg/Imu"));
  EXPECT_FALSE(WhyNotCounted("/d455/accel/imu_info", "realsense2_camera_msgs/msg/IMUInfo")) << "sent once";
}

// FollowViewers() of the preview fetches the raw depth over the cable while anybody reads them.
TEST(TopicRules, TheObstaclesWouldStartThePreview) {
  EXPECT_TRUE(WhyNotCounted("/dashboard/obstacles", "hexapod_msgs/msg/DashboardObstacles"));
}

TEST(TopicRules, TheRestIsCounted) {
  EXPECT_FALSE(WhyNotCounted("/dashboard/hud", "std_msgs/msg/String"));
  EXPECT_FALSE(WhyNotCounted("/gait/joint_angles", "sensor_msgs/msg/JointState"));
  EXPECT_TRUE(WhyNotCounted(kFeedTopic, "hexapod_msgs/msg/DashboardLog")) << "its own";
}

}  // namespace
}  // namespace hexapod::logger

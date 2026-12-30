#include <gtest/gtest.h>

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

TEST(TopicRules, NoPictureAndNoPointCloudIsRead) {
  for (const char* type :
       {"sensor_msgs/msg/Image", "sensor_msgs/msg/CompressedImage", "sensor_msgs/msg/PointCloud2",
        "sensor_msgs/msg/PointCloud", "stereo_msgs/msg/DisparityImage", "theora_image_transport/msg/Packet",
        "realsense2_camera_msgs/msg/RGBD", "realsense2_camera_msgs/msg/Metadata"}) {
    EXPECT_TRUE(WhyNotCounted("/anything", type)) << type;
  }
  EXPECT_FALSE(WhyNotCounted("/d455/color/camera_info", "sensor_msgs/msg/CameraInfo"));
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

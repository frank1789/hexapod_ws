/**
 * @file test_watchdog_node.cpp
 * @brief Which streams that stop end the watchdog, and which do not.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "hexapod_perception/watchdog_node.h"
#include "sensor_msgs/msg/camera_info.hpp"
#include "sensor_msgs/msg/imu.hpp"

namespace {

using hexapod::perception::WatchdogNode;
using sensor_msgs::msg::CameraInfo;
using sensor_msgs::msg::Imu;
using std::chrono_literals::operator""ms;
using std::chrono_literals::operator""s;

constexpr const char* kDepth{"/d455/depth/camera_info"};
constexpr const char* kColour{"/d455/color/camera_info"};
constexpr const char* kGyro{"/d455/gyro/sample"};
constexpr double kTimeoutS{1.0};
// The timeout, the second between two looks, and room to see that nothing happens.
constexpr std::chrono::seconds kLongEnough{4};

class WatchdogNodeTest : public testing::Test {
 protected:
  static void SetUpTestSuite() { rclcpp::init(0, nullptr); }
  static void TearDownTestSuite() { rclcpp::shutdown(); }

  /** @brief Which streams the camera sends at the moment. */
  struct Sending {
    bool depth{true};
    bool colour{true};
    bool gyro{true};
  };

  static rclcpp::NodeOptions Options(const std::vector<std::string>& t_imu_topics) {
    return rclcpp::NodeOptions{}
        .append_parameter_override("timeout_s", kTimeoutS)
        .append_parameter_override("imu_topics", t_imu_topics);
  }

  /** @brief Send and spin for a while. @return why the watchdog ended, empty if it did not */
  std::string Run(const std::shared_ptr<WatchdogNode>& t_watchdog, const Sending& t_sending,
                  const std::chrono::seconds t_time) {
    const auto end = std::chrono::steady_clock::now() + t_time;
    try {
      while (std::chrono::steady_clock::now() < end) {
        if (t_sending.depth) {
          depth_->publish(CameraInfo{});
        }
        if (t_sending.colour) {
          colour_->publish(CameraInfo{});
        }
        if (t_sending.gyro) {
          gyro_->publish(Imu{});
        }
        rclcpp::spin_some(t_watchdog);
        std::this_thread::sleep_for(10ms);
      }
    } catch (const std::runtime_error& error) {
      return error.what();
    }
    return "";
  }

  [[nodiscard]] std::size_t ReadersOfTheGyroscope() const { return gyro_->get_subscription_count(); }

 private:
  rclcpp::Node::SharedPtr camera_ = std::make_shared<rclcpp::Node>("d455");
  rclcpp::Publisher<CameraInfo>::SharedPtr depth_ =
      camera_->create_publisher<CameraInfo>(kDepth, rclcpp::SensorDataQoS{});
  rclcpp::Publisher<CameraInfo>::SharedPtr colour_ =
      camera_->create_publisher<CameraInfo>(kColour, rclcpp::SensorDataQoS{});
  rclcpp::Publisher<Imu>::SharedPtr gyro_ = camera_->create_publisher<Imu>(kGyro, rclcpp::SensorDataQoS{});
};

// 30 December 2026: the gyroscope stopped, the pictures went on, and nobody restarted the camera.
TEST_F(WatchdogNodeTest, AGyroscopeThatStopsEndsItWhileThePicturesGoOn) {
  const auto watchdog = std::make_shared<WatchdogNode>(Options({kGyro}));
  ASSERT_EQ(Run(watchdog, {}, kLongEnough), "") << "everything arrives";
  EXPECT_EQ(Run(watchdog, {.gyro = false}, kLongEnough),
            "no sample on /d455/gyro/sample any more: the IMU has stalled");
}

TEST_F(WatchdogNodeTest, AGyroscopeThatNeverDeliveredDoesNot) {
  const auto watchdog = std::make_shared<WatchdogNode>(Options({kGyro}));
  ASSERT_EQ(ReadersOfTheGyroscope(), 1U) << "it is watched";
  EXPECT_EQ(Run(watchdog, {.gyro = false}, kLongEnough), "");
}

TEST_F(WatchdogNodeTest, WithoutTheImuTheGyroscopeIsNotRead) {
  const auto watchdog =
      std::make_shared<WatchdogNode>(rclcpp::NodeOptions{}.append_parameter_override("timeout_s", kTimeoutS));
  EXPECT_EQ(ReadersOfTheGyroscope(), 0U);
  EXPECT_EQ(Run(watchdog, {}, 2s), "");
  EXPECT_EQ(Run(watchdog, {.gyro = false}, kLongEnough), "");
}

TEST_F(WatchdogNodeTest, APictureThatStopsEndsItWhileTheRestGoesOn) {
  auto watchdog = std::make_shared<WatchdogNode>(Options({kGyro}));
  ASSERT_EQ(Run(watchdog, {}, 2s), "");
  EXPECT_EQ(Run(watchdog, {.colour = false}, kLongEnough),
            "no picture on /d455/color/camera_info any more: the camera has stalled");
  watchdog = std::make_shared<WatchdogNode>(Options({kGyro}));
  ASSERT_EQ(Run(watchdog, {}, 2s), "");
  EXPECT_EQ(Run(watchdog, {.depth = false}, kLongEnough),
            "no picture on /d455/depth/camera_info any more: the camera has stalled");
}

TEST_F(WatchdogNodeTest, RefusesWhatItCannotWatch) {
  EXPECT_THROW(WatchdogNode{Options({""})}, std::invalid_argument);
  EXPECT_THROW(WatchdogNode{Options({}).append_parameter_override("topics", std::vector<std::string>{})},
               std::invalid_argument);
  EXPECT_THROW(WatchdogNode{Options({}).append_parameter_override("timeout_s", 0.0)}, std::invalid_argument);
}

}  // namespace

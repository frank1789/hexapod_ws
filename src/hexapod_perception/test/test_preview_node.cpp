/**
 * @file test_preview_node.cpp
 * @brief What the preview node reads and publishes, and that it does neither for nobody.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "hexapod_msgs/msg/dashboard_obstacles.hpp"
#include "hexapod_perception/preview_node.h"
#include "sensor_msgs/msg/image.hpp"

namespace {

using hexapod::perception::PreviewNode;
using sensor_msgs::msg::Image;
using std::chrono_literals::operator""ms;
using std::chrono_literals::operator""s;

constexpr const char* kDepthIn{"/d455/depth/image_rect_raw"};
constexpr const char* kInfraredIn{"/d455/infra1/image_rect_raw"};
constexpr const char* kColourOut{"/dashboard/depth"};
constexpr const char* kInfraredOut{"/dashboard/infrared"};

constexpr std::uint32_t kWidth{40};
constexpr std::uint32_t kHeight{20};
constexpr std::uint8_t kGrey{77};
constexpr std::int32_t kStampS{42};
// 300 mm, the near end of the ramp, as two bytes.
constexpr std::uint8_t kNearLow{0x2C};
constexpr std::uint8_t kNearHigh{0x01};

Image Picture(const std::string& t_encoding, const std::uint32_t t_bytes_in_pixel) {
  Image image;
  image.header.stamp.sec = kStampS;
  image.width = kWidth;
  image.height = kHeight;
  image.encoding = t_encoding;
  image.step = kWidth * t_bytes_in_pixel;
  image.data.resize(std::size_t{image.step} * kHeight);
  return image;
}

/** @brief No data anywhere but in the first pixel, which is at the near end. */
Image Depth() {
  Image image = Picture("16UC1", 2);
  image.data[0] = kNearLow;
  image.data[1] = kNearHigh;
  return image;
}

Image Infrared() {
  Image image = Picture("mono8", 1);
  image.data.assign(image.data.size(), kGrey);
  return image;
}

class PreviewNodeTest : public testing::Test {
 protected:
  static void SetUpTestSuite() { rclcpp::init(0, nullptr); }
  static void TearDownTestSuite() { rclcpp::shutdown(); }

  /** @brief Send both pictures again and again until the condition holds. */
  bool Eventually(const std::function<bool()>& t_condition) {
    const auto deadline = std::chrono::steady_clock::now() + 10s;
    while (!t_condition()) {
      if (std::chrono::steady_clock::now() > deadline) {
        return false;
      }
      depth_->publish(Depth());
      infrared_->publish(infrared_picture_);
      rclcpp::spin_some(preview_);
      rclcpp::spin_some(other_);
      std::this_thread::sleep_for(10ms);
    }
    return true;
  }

  /** @brief What goes out as the infrared picture from now on, in place of a good one. */
  void SendAsInfrared(Image t_image) { infrared_picture_ = std::move(t_image); }

  /** @brief Longer than the node takes to notice who watches. */
  void SpinAWhile() {
    Eventually([end = std::chrono::steady_clock::now() + 1200ms] { return std::chrono::steady_clock::now() > end; });
  }

  rclcpp::Subscription<Image>::SharedPtr Watch(const char* t_topic, std::optional<Image>& t_last) {
    return other_->create_subscription<Image>(t_topic, 1, [&t_last](const Image& t_image) { t_last = t_image; });
  }

  rclcpp::SubscriptionBase::SharedPtr CountObstacles(int& t_count) {
    return other_->create_subscription<hexapod_msgs::msg::DashboardObstacles>(
        "/dashboard/obstacles", 1, [&t_count](const hexapod_msgs::msg::DashboardObstacles&) { ++t_count; });
  }

  [[nodiscard]] bool Reads(const char* t_topic) const { return other_->count_subscribers(t_topic) > 0; }

 private:
  Image infrared_picture_ = Infrared();
  std::shared_ptr<PreviewNode> preview_ = std::make_shared<PreviewNode>();
  rclcpp::Node::SharedPtr other_ = std::make_shared<rclcpp::Node>("other");
  rclcpp::Publisher<Image>::SharedPtr depth_ = other_->create_publisher<Image>(kDepthIn, 1);
  rclcpp::Publisher<Image>::SharedPtr infrared_ = other_->create_publisher<Image>(kInfraredIn, 1);
};

TEST_F(PreviewNodeTest, ReadsNothingFromTheCameraForNobody) {
  SpinAWhile();
  EXPECT_FALSE(Reads(kDepthIn));
  EXPECT_FALSE(Reads(kInfraredIn));
}

TEST_F(PreviewNodeTest, DrawsTheDepthInColourWhileSomebodyWatches) {
  std::optional<Image> last;
  auto viewer = Watch(kColourOut, last);
  ASSERT_TRUE(Eventually([&last] { return last.has_value(); }));
  EXPECT_EQ(last->encoding, "bgr8");
  EXPECT_EQ(last->width, kWidth / 2);
  EXPECT_EQ(last->height, kHeight / 2);
  EXPECT_EQ(last->step, last->width * 3);
  EXPECT_EQ(last->header.stamp.sec, kStampS);
  ASSERT_EQ(last->data.size(), std::size_t{last->step} * last->height);
  EXPECT_EQ((std::vector<std::uint8_t>(last->data.begin(), last->data.begin() + 6)),
            (std::vector<std::uint8_t>{128, 0, 0, 0, 0, 0}))
      << "near is dark blue, and no data is black";
  EXPECT_FALSE(Reads(kInfraredIn)) << "nobody asked for it";

  viewer.reset();
  EXPECT_TRUE(Eventually([this] { return !Reads(kDepthIn); }));
}

TEST_F(PreviewNodeTest, PassesTheInfraredOnWhileSomebodyWatches) {
  std::optional<Image> last;
  auto viewer = Watch(kInfraredOut, last);
  ASSERT_TRUE(Eventually([&last] { return last.has_value(); }));
  EXPECT_EQ(last->encoding, "mono8");
  EXPECT_EQ(last->width, kWidth / 2);
  EXPECT_EQ(last->step, kWidth / 2);
  EXPECT_EQ(last->header.stamp.sec, kStampS);
  EXPECT_EQ(last->data, std::vector<std::uint8_t>(std::size_t{kWidth} * kHeight / 4, kGrey));
  EXPECT_FALSE(Reads(kDepthIn)) << "nobody asked for it";

  viewer.reset();
  EXPECT_TRUE(Eventually([this] { return !Reads(kInfraredIn); }));
}

// One process makes both: an exception here would take the depth and the obstacles with it.
TEST_F(PreviewNodeTest, LeavesOutAnInfraredPictureItCannotReadAndGoesOn) {
  Image cut_short = Infrared();
  cut_short.data.pop_back();
  std::optional<Image> last;
  int obstacles = 0;
  const auto viewer = Watch(kInfraredOut, last);
  const auto other_viewer = CountObstacles(obstacles);
  // As many as take longer than the picture that was already on its way.
  const auto more_obstacles = [this, &obstacles] {
    return Eventually([&obstacles, enough = obstacles + 3] { return obstacles >= enough; });
  };

  // 16UC1 is a depth picture: small it would be, but no infrared.
  for (const Image& unreadable : {Picture("rgb8", 3), Picture("16UC1", 2), cut_short}) {
    SCOPED_TRACE(unreadable.encoding);
    SendAsInfrared(Infrared());
    last.reset();
    ASSERT_TRUE(Eventually([&last] { return last.has_value(); }));
    SendAsInfrared(unreadable);
    ASSERT_TRUE(more_obstacles());
    last.reset();
    ASSERT_TRUE(more_obstacles());
    EXPECT_FALSE(last.has_value());
  }
}

// The boxes are what every viewer reads, so this is the state without a layer switched on.
TEST_F(PreviewNodeTest, LeavesTheInfraredAloneForSomebodyWhoReadsTheObstacles) {
  int obstacles = 0;
  const auto viewer = CountObstacles(obstacles);
  EXPECT_TRUE(Eventually([&obstacles] { return obstacles > 1; }));
  EXPECT_FALSE(Reads(kInfraredIn));
}

TEST_F(PreviewNodeTest, RefusesAWindowOrARateThatIsNotOne) {
  const auto with = [](const std::string& t_name, const double t_value) {
    return PreviewNode{rclcpp::NodeOptions().append_parameter_override(t_name, t_value)};
  };
  constexpr double kNearerThanNear{0.1};
  EXPECT_THROW(with("far_m", kNearerThanNear), std::invalid_argument);
  EXPECT_THROW(with("near_m", -1.0), std::invalid_argument);
  EXPECT_THROW(with("infrared_rate_hz", 0.0), std::invalid_argument);
}

}  // namespace

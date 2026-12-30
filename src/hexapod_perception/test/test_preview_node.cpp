/**
 * @file test_preview_node.cpp
 * @brief What the preview node reads and publishes, and that it does neither for nobody.
 *
 * PreviewNodeTest runs it without the alignment, AlignedPreviewTest with it, as it is started.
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
#include "hexapod_perception/depth_alignment.h"
#include "hexapod_perception/depth_heatmap.h"
#include "hexapod_perception/preview_node.h"
#include "realsense2_camera_msgs/msg/extrinsics.hpp"
#include "sensor_msgs/msg/camera_info.hpp"
#include "sensor_msgs/msg/image.hpp"

namespace {

using hexapod::perception::Bgr;
using hexapod::perception::kNoPlaceColour;
using hexapod::perception::PreviewNode;
using realsense2_camera_msgs::msg::Extrinsics;
using sensor_msgs::msg::CameraInfo;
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

template <bool kIsAligned>
class PreviewNodeFixture : public testing::Test {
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
      if (depth_picture_) {
        depth_->publish(*depth_picture_);
      }
      if (infrared_picture_) {
        infrared_->publish(*infrared_picture_);
      }
      rclcpp::spin_some(preview_);
      rclcpp::spin_some(other_);
      std::this_thread::sleep_for(10ms);
    }
    return true;
  }

  /** @brief What goes out as the infrared picture from now on, in place of a good one; none stops it. */
  void SendAsInfrared(std::optional<Image> t_image) { infrared_picture_ = std::move(t_image); }

  /** @brief The same for the depth. */
  void SendAsDepth(std::optional<Image> t_image) { depth_picture_ = std::move(t_image); }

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

  [[nodiscard]] rclcpp::Node& Other() { return *other_; }

 private:
  std::optional<Image> depth_picture_ = Depth();
  std::optional<Image> infrared_picture_ = Infrared();
  std::shared_ptr<PreviewNode> preview_ =
      std::make_shared<PreviewNode>(rclcpp::NodeOptions().append_parameter_override("depth_alignment", kIsAligned));
  rclcpp::Node::SharedPtr other_ = std::make_shared<rclcpp::Node>("other");
  rclcpp::Publisher<Image>::SharedPtr depth_ = other_->create_publisher<Image>(kDepthIn, 1);
  rclcpp::Publisher<Image>::SharedPtr infrared_ = other_->create_publisher<Image>(kInfraredIn, 1);
};

using PreviewNodeTest = PreviewNodeFixture<false>;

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

constexpr const char* kDepthInfo{"/d455/depth/camera_info"};
constexpr const char* kColourInfo{"/d455/color/camera_info"};
constexpr const char* kBetween{"/d455/extrinsics/depth_to_color"};
constexpr const char* kObstaclesOut{"/dashboard/obstacles"};
constexpr const char* kDepthFrame{"depth_lens"};
constexpr const char* kColourFrame{"colour_lens"};
/** @brief From the depth lens to the colour lens, metres, as on the D455 of this robot. */
constexpr double kBaseline{-0.0591};
constexpr std::uint32_t kColourWidth{60};
constexpr std::uint32_t kColourHeight{40};

/** @brief A lens that looks straight ahead at the middle of its picture. */
CameraInfo Lens(const std::string& t_frame, const std::uint32_t t_width, const std::uint32_t t_height) {
  constexpr double kFocalLength{40.0};
  constexpr double kHalf{0.5};
  constexpr std::size_t kCoefficients{5};
  CameraInfo info;
  info.header.frame_id = t_frame;
  info.width = t_width;
  info.height = t_height;
  info.distortion_model = "plumb_bob";
  info.d.assign(kCoefficients, 0.0);
  info.k = {kFocalLength, 0, t_width * kHalf, 0, kFocalLength, t_height * kHalf, 0, 0, 1};
  return info;
}

/** @brief The camera as well: its calibration goes out by hand, one part at a time. */
class AlignedPreviewTest : public PreviewNodeFixture<true> {
 protected:
  AlignedPreviewTest() {
    // A wall at 300 mm, all of it near.
    Image wall = Depth();
    wall.header.frame_id = kDepthFrame;
    for (std::size_t byte = 0; byte < wall.data.size(); byte += 2) {
      wall.data[byte] = kNearLow;
      wall.data[byte + 1] = kNearHigh;
    }
    SendAsDepth(wall);
    wall_ = wall;
    between_message_.rotation = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    between_message_.translation = {kBaseline, 0, 0};
  }

  void SendDepthLens() {
    // Again and again, as the camera does.
    timers_.push_back(Other().create_wall_timer(20ms, [this] { depth_info_->publish(depth_lens_); }));
  }
  void SendColourLens() {
    timers_.push_back(Other().create_wall_timer(20ms, [this] { colour_info_->publish(colour_lens_); }));
  }
  /** @brief Once, as the camera does: whoever comes later gets it all the same. */
  void SendBetween() { between_->publish(between_message_); }

  [[nodiscard]] const Image& Wall() const { return wall_; }
  /** @brief What goes out from now on; a test may change it. */
  [[nodiscard]] CameraInfo& DepthLens() { return depth_lens_; }
  [[nodiscard]] CameraInfo& ColourLens() { return colour_lens_; }
  [[nodiscard]] Extrinsics& Between() { return between_message_; }

 private:
  Image wall_;
  CameraInfo depth_lens_ = Lens(kDepthFrame, kWidth, kHeight);
  CameraInfo colour_lens_ = Lens(kColourFrame, kColourWidth, kColourHeight);
  Extrinsics between_message_;
  rclcpp::Publisher<CameraInfo>::SharedPtr depth_info_ = Other().create_publisher<CameraInfo>(kDepthInfo, 1);
  rclcpp::Publisher<CameraInfo>::SharedPtr colour_info_ = Other().create_publisher<CameraInfo>(kColourInfo, 1);
  rclcpp::Publisher<Extrinsics>::SharedPtr between_ =
      Other().create_publisher<Extrinsics>(kBetween, rclcpp::QoS{1}.transient_local());
  std::vector<rclcpp::TimerBase::SharedPtr> timers_;
};

TEST_F(AlignedPreviewTest, PublishesTheDepthInThePixelsOfTheColourPicture) {
  std::optional<Image> last;
  std::optional<hexapod_msgs::msg::DashboardObstacles> boxes;
  const auto viewer = Watch(kColourOut, last);
  const auto of_boxes = Other().create_subscription<hexapod_msgs::msg::DashboardObstacles>(
      kObstaclesOut, 1, [&boxes](const hexapod_msgs::msg::DashboardObstacles& t_boxes) { boxes = t_boxes; });
  SendBetween();
  SendDepthLens();
  SendColourLens();
  ASSERT_TRUE(Eventually([&last, &boxes] { return last.has_value() && boxes.has_value(); }));
  // Half of the colour picture each way, and it says whose pixels they are.
  EXPECT_EQ(last->width, kColourWidth / 2);
  EXPECT_EQ(last->height, kColourHeight / 2);
  EXPECT_EQ(last->step, last->width * 3);
  EXPECT_EQ(last->header.frame_id, kColourFrame);
  EXPECT_EQ(last->header.stamp.sec, kStampS);
  ASSERT_EQ(last->data.size(), std::size_t{last->step} * last->height);
  // One focal length, so 40 by 20 would lie in the middle of 60 by 40, columns 5 to 24 of the result. The 59 mm
  // between the lenses move it 40 * 0.0591 / 0.3 = 7.9 pixels to the left, 3.9 of the result: 0 to 20.
  const auto pixel = [&last](const std::size_t t_column, const std::size_t t_row) {
    const std::size_t first = t_row * last->step + t_column * 3;
    return std::vector<std::uint8_t>{last->data[first], last->data[first + 1], last->data[first + 2]};
  };
  EXPECT_EQ(pixel(15, 0), (std::vector<std::uint8_t>{0, 0, 0}));
  EXPECT_EQ(pixel(2, 10), (std::vector<std::uint8_t>{128, 0, 0}));
  EXPECT_EQ(pixel(22, 10), (std::vector<std::uint8_t>{0, 0, 0}));
  EXPECT_EQ(pixel(15, 10), (std::vector<std::uint8_t>{128, 0, 0}));

  // The boxes are of that picture: none at its top and its right edge, where the depth picture has the wall.
  EXPECT_EQ(boxes->image_width, kColourWidth / 2);
  EXPECT_EQ(boxes->image_height, kColourHeight / 2);
  ASSERT_FALSE(boxes->x.empty());
  EXPECT_LT(boxes->x.back() + boxes->width.back(), boxes->image_width);
  EXPECT_GT(boxes->y.front(), 0U);
}

// Whichever part is missing. The depth without it would lie somewhere else than it seems to.
TEST_F(AlignedPreviewTest, PublishesNothingUntilTheWholeCalibrationIsThere) {
  std::optional<Image> last;
  std::optional<Image> millimetres;
  int obstacles = 0;
  const auto viewer = Watch(kColourOut, last);
  const auto program = Watch("/dashboard/depth_preview", millimetres);
  const auto other_viewer = CountObstacles(obstacles);
  const auto nothing_came = [&last, &millimetres, &obstacles] { return !last && !millimetres && obstacles == 0; };
  SpinAWhile();
  ASSERT_TRUE(Reads(kDepthIn));
  EXPECT_TRUE(nothing_came());
  SendDepthLens();
  SpinAWhile();
  EXPECT_TRUE(nothing_came());
  SendColourLens();
  SpinAWhile();
  EXPECT_TRUE(nothing_came());
  SendBetween();
  EXPECT_TRUE(Eventually([&last, &millimetres, &obstacles] { return last && millimetres && obstacles > 0; }));
}

// The node goes on after each, because it also makes the infrared picture.
TEST_F(AlignedPreviewTest, RefusesACalibrationItCannotUseAndTakesTheNextOne) {
  std::optional<Image> last;
  const auto viewer = Watch(kColourOut, last);
  ColourLens().distortion_model = "equidistant";
  SendBetween();
  SendDepthLens();
  SendColourLens();
  SpinAWhile();
  EXPECT_FALSE(last.has_value());
  ColourLens().distortion_model = "plumb_bob";
  ASSERT_TRUE(Eventually([&last] { return last.has_value(); }));

  // A good one does not stay in the place of a bad one that came after it.
  constexpr double kSomeDistortion{0.1};
  DepthLens().d[0] = kSomeDistortion;
  SpinAWhile();
  last.reset();
  SpinAWhile();
  EXPECT_FALSE(last.has_value()) << "the depth lens distorts";
  DepthLens().d[0] = 0.0;
  EXPECT_TRUE(Eventually([&last] { return last.has_value(); }));
}

// The camera node has no calibration between the lenses and says so in its log alone: on the topic it sends the
// identity, "using unity as default". Taken for one, the depth would lie 6 cm off and be called aligned.
TEST_F(AlignedPreviewTest, DoesNotTakeThePlaceholderOfTheCameraForACalibration) {
  std::optional<Image> last;
  std::optional<Image> millimetres;
  int obstacles = 0;
  const auto viewer = Watch(kColourOut, last);
  const auto program = Watch("/dashboard/depth_preview", millimetres);
  const auto other_viewer = CountObstacles(obstacles);
  Between().translation = {0, 0, 0};
  SendBetween();
  SendDepthLens();
  SendColourLens();
  SpinAWhile();
  ASSERT_TRUE(Reads(kDepthIn));
  EXPECT_FALSE(last.has_value());
  EXPECT_FALSE(millimetres.has_value());
  EXPECT_EQ(obstacles, 0);
  Between().translation = {kBaseline, 0, 0};
  SendBetween();
  EXPECT_TRUE(Eventually([&last, &millimetres, &obstacles] { return last && millimetres && obstacles > 0; }));
}

// What the camera node publishes as aligned depth is in the frame of the colour lens already.
TEST_F(AlignedPreviewTest, DoesNotAlignAPictureOfAnotherLens) {
  std::optional<Image> last;
  const auto viewer = Watch(kColourOut, last);
  SendBetween();
  SendDepthLens();
  SendColourLens();
  Image aligned = Wall();
  aligned.header.frame_id = kColourFrame;
  SendAsDepth(aligned);
  SpinAWhile();
  EXPECT_FALSE(last.has_value());
  // Nor one of another size than its lens draws.
  Image larger = Picture("16UC1", 2);
  larger.header.frame_id = kDepthFrame;
  larger.height = kHeight / 2;
  SendAsDepth(larger);
  SpinAWhile();
  EXPECT_FALSE(last.has_value());
  SendAsDepth(Wall());
  EXPECT_TRUE(Eventually([&last] { return last.has_value(); }));
}

TEST_F(AlignedPreviewTest, FollowsAChangeOfTheColourPicture) {
  std::optional<Image> last;
  const auto viewer = Watch(kColourOut, last);
  SendBetween();
  SendDepthLens();
  SendColourLens();
  ASSERT_TRUE(Eventually([&last] { return last.has_value(); }));
  ColourLens() = Lens(kColourFrame, 2 * kColourWidth, kColourHeight);
  EXPECT_TRUE(Eventually([&last] { return last->width == kColourWidth; }));
}

TEST_F(AlignedPreviewTest, ReadsTheCalibrationOnlyWhileSomebodyWatches) {
  std::optional<Image> last;
  SpinAWhile();
  EXPECT_FALSE(Reads(kDepthInfo) || Reads(kColourInfo) || Reads(kBetween));
  // The infrared picture has no place without the depth, so it asks for as much as the depth does.
  for (const char* topic : {kColourOut, kInfraredOut}) {
    SCOPED_TRACE(topic);
    auto viewer = Watch(topic, last);
    EXPECT_TRUE(
        Eventually([this] { return Reads(kDepthIn) && Reads(kDepthInfo) && Reads(kColourInfo) && Reads(kBetween); }));
    viewer.reset();
    EXPECT_TRUE(Eventually(
        [this] { return !Reads(kDepthIn) && !Reads(kDepthInfo) && !Reads(kColourInfo) && !Reads(kBetween); }));
  }
}

/** @brief A picture of another moment. */
Image At(Image t_image, const std::int32_t t_second) {
  t_image.header.stamp.sec = t_second;
  return t_image;
}

TEST_F(AlignedPreviewTest, PublishesTheInfraredInThePixelsOfTheColourPicture) {
  std::optional<Image> last;
  const auto viewer = Watch(kInfraredOut, last);
  SpinAWhile();
  EXPECT_FALSE(last.has_value()) << "no calibration";
  SendBetween();
  SendDepthLens();
  SendColourLens();
  ASSERT_TRUE(Eventually([&last] { return last.has_value(); }));
  EXPECT_EQ(last->encoding, "bgr8");
  EXPECT_EQ(last->width, kColourWidth / 2);
  EXPECT_EQ(last->height, kColourHeight / 2);
  EXPECT_EQ(last->step, last->width * 3);
  EXPECT_EQ(last->header.frame_id, kColourFrame);
  EXPECT_EQ(last->header.stamp.sec, kStampS);
  ASSERT_EQ(last->data.size(), std::size_t{last->step} * last->height);
  // Where the wall of the depth lies, columns 0 to 20, and nowhere else.
  const auto pixel = [&last](const std::size_t t_column, const std::size_t t_row) {
    const std::size_t first = t_row * last->step + t_column * 3;
    return Bgr{last->data[first], last->data[first + 1], last->data[first + 2]};
  };
  EXPECT_EQ(pixel(2, 10), (Bgr{kGrey, kGrey, kGrey}));
  EXPECT_EQ(pixel(22, 10), kNoPlaceColour);
  EXPECT_EQ(pixel(15, 0), kNoPlaceColour);
}

// Whichever comes first: the other waits for it. A picture of another moment has other places.
TEST_F(AlignedPreviewTest, PairsTheInfraredWithTheDepthOfItsMoment) {
  constexpr std::int32_t kInfraredFirst{50};
  constexpr std::int32_t kDepthFirst{51};
  std::optional<Image> last;
  const auto viewer = Watch(kInfraredOut, last);
  Image infrared = Infrared();
  SendBetween();
  SendDepthLens();
  SendColourLens();
  SendAsInfrared(At(infrared, kStampS + 1));
  SpinAWhile();
  EXPECT_FALSE(last.has_value()) << "a second apart";

  SendAsDepth(std::nullopt);
  SendAsInfrared(At(infrared, kInfraredFirst));
  SpinAWhile();
  EXPECT_FALSE(last.has_value());
  SendAsInfrared(std::nullopt);
  SendAsDepth(At(Wall(), kInfraredFirst));
  ASSERT_TRUE(Eventually([&last] { return last.has_value(); }));
  EXPECT_EQ(last->header.stamp.sec, kInfraredFirst);

  SendAsDepth(At(Wall(), kDepthFirst));
  SpinAWhile();
  last.reset();
  SendAsDepth(std::nullopt);
  SpinAWhile();
  EXPECT_FALSE(last.has_value());
  SendAsInfrared(At(infrared, kDepthFirst));
  ASSERT_TRUE(Eventually([&last] { return last.has_value(); }));
  EXPECT_EQ(last->header.stamp.sec, kDepthFirst);
}

// The depth and the obstacles do not wait for it, nor end with it.
TEST_F(AlignedPreviewTest, LeavesOutAnInfraredPictureThatDoesNotFitTheDepth) {
  std::optional<Image> last;
  int obstacles = 0;
  const auto viewer = Watch(kInfraredOut, last);
  const auto other_viewer = CountObstacles(obstacles);
  SendBetween();
  SendDepthLens();
  SendColourLens();
  Image low = Infrared();
  low.height = kHeight / 2;
  for (const auto& unfit : {std::optional<Image>{}, std::optional{Picture("rgb8", 3)}, std::optional{low}}) {
    SCOPED_TRACE(unfit ? unfit->encoding : "none at all");
    SendAsInfrared(unfit);
    SpinAWhile();
    last.reset();
    obstacles = 0;
    SpinAWhile();
    EXPECT_FALSE(last.has_value());
    EXPECT_GT(obstacles, 1);
  }
  SendAsInfrared(Infrared());
  EXPECT_TRUE(Eventually([&last] { return last.has_value(); }));
}

TEST_F(PreviewNodeTest, WithoutTheAlignmentTheCalibrationIsNotRead) {
  std::optional<Image> last;
  const auto viewer = Watch(kColourOut, last);
  ASSERT_TRUE(Eventually([&last] { return last.has_value(); }));
  for (const char* topic : {kDepthInfo, kColourInfo, kBetween}) {
    EXPECT_FALSE(Reads(topic)) << topic;
  }
}

}  // namespace

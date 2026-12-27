/**
 * @file dashboard_node.cc
 * @brief Gives a viewer what the robot does not publish by itself.
 *
 * SPDX-License-Identifier: MIT
 */

#include "hexapod_dashboard/dashboard_node.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "foxglove_msgs/msg/circle_annotation.hpp"
#include "foxglove_msgs/msg/color.hpp"
#include "foxglove_msgs/msg/point2.hpp"
#include "foxglove_msgs/msg/points_annotation.hpp"
#include "foxglove_msgs/msg/text_annotation.hpp"
#include "geometry_msgs/msg/pose_stamped.hpp"
#include "geometry_msgs/msg/quaternion.hpp"
#include "geometry_msgs/msg/transform_stamped.hpp"
#include "std_msgs/msg/color_rgba.hpp"
#include "visualization_msgs/msg/marker.hpp"

namespace hexapod::dashboard {

namespace {

const std::string kTopicJointCommand{"joint_command"};
const std::string kTopicJointStates{"joint_states"};
const std::string kTopicMotionEnabled{"motion_enabled"};
const std::string kTopicServoReady{"servo_ready"};
const std::string kTopicGaitState{"gait/state"};
const std::string kTopicJoypadState{"joypad/state"};
const std::string kTopicHud{"dashboard/hud"};
const std::string kTopicJointDegrees{"dashboard/joint_degrees"};
const std::string kTopicStatus{"dashboard/status"};
const std::string kTopicTrack{"dashboard/track"};
const std::string kTopicFootholds{"dashboard/footholds"};

/**
 * @brief Where the walk started, and its base. Joined to no frame of the URDF:
 * how the axes of the walk sit on the model is not settled.
 */
const std::string kFrameWalkStart{"gait_odom"};
const std::string kFrameWalkBase{"gait_base"};

/** @brief The balls at the feet, and the names above them: a marker is replaced by the next of its name and number. */
const std::string kMarkersFeet{"footholds"};
const std::string kMarkersNames{"foothold_names"};

/** @brief Only the newest of anything is drawn. */
constexpr int kDepth{1};

/** @brief A wrong pose is repeated by its sender: the refusal is logged once in this many milliseconds. */
constexpr int kLogThrottleMs{5000};

constexpr std::int64_t kDefaultSilenceMs{1000};
constexpr double kDefaultJointRateHz{20.0};
constexpr double kDefaultHudRateHz{10.0};
constexpr double kFastestRateHz{100.0};
constexpr std::int64_t kDefaultRateWindowMs{1000};
constexpr double kDefaultTrackStepM{0.01};
constexpr double kDefaultTrackTurnRad{0.05};
constexpr double kDefaultTrackJumpM{0.1};
constexpr std::int64_t kDefaultTrackLength{500};
constexpr double kDefaultFootGroundToleranceM{0.002};

/** @brief What `dashboard/status` says of a topic that was never heard. */
constexpr float kNeverHeard{-1.0F};

foxglove_msgs::msg::Color ToMessage(const Colour& t_colour) {
  foxglove_msgs::msg::Color colour;
  colour.r = t_colour.r;
  colour.g = t_colour.g;
  colour.b = t_colour.b;
  colour.a = t_colour.a;
  return colour;
}

foxglove_msgs::msg::Point2 ToMessage(const Point& t_point) {
  foxglove_msgs::msg::Point2 point;
  point.x = t_point.x;
  point.y = t_point.y;
  return point;
}

foxglove_msgs::msg::ImageAnnotations ToMessage(const Hud& t_hud, const builtin_interfaces::msg::Time& t_stamp) {
  foxglove_msgs::msg::ImageAnnotations message;
  message.timestamp = t_stamp;
  for (const Line& line : t_hud.lines) {
    foxglove_msgs::msg::PointsAnnotation annotation;
    annotation.timestamp = t_stamp;
    annotation.type = foxglove_msgs::msg::PointsAnnotation::LINE_LIST;
    annotation.points = {ToMessage(line.from), ToMessage(line.to)};
    annotation.outline_color = ToMessage(line.colour);
    annotation.thickness = line.thickness;
    message.points.push_back(annotation);
  }
  for (const Circle& circle : t_hud.circles) {
    foxglove_msgs::msg::CircleAnnotation annotation;
    annotation.timestamp = t_stamp;
    annotation.position = ToMessage(circle.centre);
    annotation.diameter = circle.diameter;
    annotation.thickness = circle.thickness;
    annotation.outline_color = ToMessage(circle.outline);
    annotation.fill_color = ToMessage(circle.fill);
    message.circles.push_back(annotation);
  }
  for (const Text& text : t_hud.texts) {
    foxglove_msgs::msg::TextAnnotation annotation;
    annotation.timestamp = t_stamp;
    annotation.position = ToMessage(text.position);
    annotation.text = text.text;
    annotation.font_size = text.size;
    annotation.text_color = ToMessage(text.colour);
    message.texts.push_back(annotation);
  }
  return message;
}

std_msgs::msg::ColorRGBA ToMarkerColour(const Colour& t_colour) {
  std_msgs::msg::ColorRGBA colour;
  colour.r = static_cast<float>(t_colour.r);
  colour.g = static_cast<float>(t_colour.g);
  colour.b = static_cast<float>(t_colour.b);
  colour.a = static_cast<float>(t_colour.a);
  return colour;
}

geometry_msgs::msg::Quaternion ToMessage(const YawRotation& t_rotation) {
  geometry_msgs::msg::Quaternion quaternion;
  quaternion.z = t_rotation.z;
  quaternion.w = t_rotation.w;
  return quaternion;
}

geometry_msgs::msg::TransformStamped ToTransform(const BasePose& t_base, const builtin_interfaces::msg::Time& t_stamp) {
  geometry_msgs::msg::TransformStamped transform;
  transform.header.stamp = t_stamp;
  transform.header.frame_id = kFrameWalkStart;
  transform.child_frame_id = kFrameWalkBase;
  transform.transform.translation.x = t_base.x;
  transform.transform.translation.y = t_base.y;
  transform.transform.rotation = ToMessage(RotationOfYaw(t_base.yaw));
  return transform;
}

nav_msgs::msg::Path ToMessage(const Track& t_track, const builtin_interfaces::msg::Time& t_stamp) {
  nav_msgs::msg::Path path;
  path.header.stamp = t_stamp;
  path.header.frame_id = kFrameWalkStart;
  path.poses.reserve(t_track.poses().size());
  for (const BasePose& kept : t_track.poses()) {
    geometry_msgs::msg::PoseStamped pose;
    pose.header = path.header;
    pose.pose.position.x = kept.x;
    pose.pose.position.y = kept.y;
    pose.pose.orientation = ToMessage(RotationOfYaw(kept.yaw));
    path.poses.push_back(pose);
  }
  return path;
}

/** @brief A ball at every foot and the name of its leg above it, under numbers that stay the same. */
visualization_msgs::msg::MarkerArray ToMessage(const std::array<Foothold, kLegCount>& t_feet,
                                               const builtin_interfaces::msg::Time& t_stamp) {
  visualization_msgs::msg::MarkerArray markers;
  markers.markers.reserve(2 * kLegCount);
  for (std::size_t leg = 0; leg < kLegCount; ++leg) {
    const Foothold& foot = t_feet.at(leg);
    visualization_msgs::msg::Marker ball;
    ball.header.stamp = t_stamp;
    ball.header.frame_id = kFrameWalkBase;
    ball.ns = kMarkersFeet;
    ball.id = static_cast<std::int32_t>(leg);
    ball.type = visualization_msgs::msg::Marker::SPHERE;
    ball.action = visualization_msgs::msg::Marker::ADD;
    ball.pose.position.x = foot.x;
    ball.pose.position.y = foot.y;
    ball.pose.position.z = foot.z;
    ball.scale.x = kFootholdDiameterM;
    ball.scale.y = kFootholdDiameterM;
    ball.scale.z = kFootholdDiameterM;
    ball.color = ToMarkerColour(foot.colour);
    markers.markers.push_back(ball);

    visualization_msgs::msg::Marker name = ball;
    name.ns = kMarkersNames;
    name.type = visualization_msgs::msg::Marker::TEXT_VIEW_FACING;
    name.pose.position.z = foot.z + kFootholdLabelRiseM;
    name.scale.z = kFootholdLabelSizeM;
    name.text = std::string{foot.leg};
    markers.markers.push_back(name);
  }
  return markers;
}

/** @brief Tells a viewer to forget every foot it was sent. */
visualization_msgs::msg::MarkerArray NoFootholds(const builtin_interfaces::msg::Time& t_stamp) {
  visualization_msgs::msg::Marker all;
  all.header.stamp = t_stamp;
  all.header.frame_id = kFrameWalkBase;
  all.action = visualization_msgs::msg::Marker::DELETEALL;
  visualization_msgs::msg::MarkerArray markers;
  markers.markers.push_back(all);
  return markers;
}

TrackSettings ReadTrack(rclcpp::Node& t_node) {
  const auto step_m = t_node.declare_parameter<double>("track_step_m", kDefaultTrackStepM);
  const auto turn_rad = t_node.declare_parameter<double>("track_turn_rad", kDefaultTrackTurnRad);
  const auto jump_m = t_node.declare_parameter<double>("track_jump_m", kDefaultTrackJumpM);
  const auto length = t_node.declare_parameter<std::int64_t>("track_length", kDefaultTrackLength);
  if (length < 0) {
    throw std::invalid_argument("track_length must not be negative");
  }
  // The track refuses the rest.
  return {.step_m = step_m, .turn_rad = turn_rad, .jump_m = jump_m, .length = static_cast<std::size_t>(length)};
}

RateMeter::Clock::duration ReadRateWindow(rclcpp::Node& t_node) {
  const std::string name{"rate_window_ms"};
  // Declared once and read for both meters.
  const auto window_ms = t_node.has_parameter(name)
                             ? t_node.get_parameter(name).as_int()
                             : t_node.declare_parameter<std::int64_t>(name, kDefaultRateWindowMs);
  if (window_ms <= 0) {
    throw std::invalid_argument("rate_window_ms must be above zero");
  }
  return std::chrono::milliseconds{window_ms};
}

double ReadRate(rclcpp::Node& t_node, const std::string& t_name, const double t_default) {
  const auto rate_hz = t_node.declare_parameter<double>(t_name, t_default);
  if (const bool usable = rate_hz > 0.0 && rate_hz <= kFastestRateHz; !usable) {
    throw std::invalid_argument(t_name + " must be above 0 and at most 100");
  }
  return rate_hz;
}

}  // namespace

DashboardNode::DashboardNode()
    : rclcpp::Node("hexapod_dashboard"),
      pose_{declare_parameter<std::vector<double>>("joint_signs")},
      track_{ReadTrack(*this)},
      command_rate_{ReadRateWindow(*this)},
      camera_rate_{ReadRateWindow(*this)} {
  const auto silence_ms = declare_parameter<std::int64_t>("silence_ms", kDefaultSilenceMs);
  if (silence_ms <= 0) {
    throw std::invalid_argument("silence_ms must be above zero");
  }
  silence_ = std::chrono::milliseconds{silence_ms};
  const double joint_rate_hz = ReadRate(*this, "joint_rate_hz", kDefaultJointRateHz);
  const double hud_rate_hz = ReadRate(*this, "hud_rate_hz", kDefaultHudRateHz);
  const auto camera_info_topic = declare_parameter<std::string>("camera_info_topic");
  if (camera_info_topic.empty()) {
    throw std::invalid_argument("camera_info_topic must name the camera_info of the picture to draw over");
  }
  foot_ground_tolerance_m_ = declare_parameter<double>("foot_ground_tolerance_m", kDefaultFootGroundToleranceM);
  if (const bool usable = foot_ground_tolerance_m_ >= 0.0 && std::isfinite(foot_ground_tolerance_m_); !usable) {
    throw std::invalid_argument("foot_ground_tolerance_m must be zero or above");
  }

  joint_publisher_ = create_publisher<sensor_msgs::msg::JointState>(kTopicJointStates, rclcpp::QoS(kDepth));
  degrees_publisher_ = create_publisher<sensor_msgs::msg::JointState>(kTopicJointDegrees, rclcpp::QoS(kDepth));
  hud_publisher_ = create_publisher<foxglove_msgs::msg::ImageAnnotations>(kTopicHud, rclcpp::QoS(kDepth));
  status_publisher_ = create_publisher<hexapod_msgs::msg::DashboardStatus>(kTopicStatus, rclcpp::QoS(kDepth));
  track_publisher_ = create_publisher<nav_msgs::msg::Path>(kTopicTrack, rclcpp::QoS(kDepth));
  footholds_publisher_ = create_publisher<visualization_msgs::msg::MarkerArray>(kTopicFootholds, rclcpp::QoS(kDepth));
  walk_broadcaster_ = std::make_unique<tf2_ros::TransformBroadcaster>(*this);

  Subscribe(camera_info_topic);

  joint_timer_ =
      create_wall_timer(std::chrono::duration<double>{1.0 / joint_rate_hz}, [this]() { PublishJointStates(); });
  hud_timer_ = create_wall_timer(std::chrono::duration<double>{1.0 / hud_rate_hz}, [this]() {
    PublishHud();
    PublishStatus();
    PublishWalk();
  });

  RCLCPP_INFO(get_logger(),
              "joint_states shows the pose that was asked for; the overlay follows %s; the track is the way the walk "
              "counted, not a measurement",
              camera_info_topic.c_str());
}

void DashboardNode::Subscribe(const std::string& t_camera_info_topic) {
  command_subscriber_ = create_subscription<sensor_msgs::msg::JointState>(
      kTopicJointCommand, rclcpp::QoS(kDepth),
      [this](const sensor_msgs::msg::JointState& t_message) { OnJointCommand(t_message); });
  armed_subscriber_ = create_subscription<std_msgs::msg::Bool>(
      kTopicMotionEnabled, rclcpp::QoS(kDepth),
      [this](const std_msgs::msg::Bool& t_message) { armed_ = {.value = t_message.data, .at = Clock::now()}; });
  ready_subscriber_ = create_subscription<std_msgs::msg::Bool>(
      kTopicServoReady, rclcpp::QoS(kDepth),
      [this](const std_msgs::msg::Bool& t_message) { servo_ready_ = {.value = t_message.data, .at = Clock::now()}; });
  gait_subscriber_ = create_subscription<hexapod_msgs::msg::GaitState>(
      kTopicGaitState, rclcpp::QoS(kDepth),
      [this](const hexapod_msgs::msg::GaitState& t_message) { OnGaitState(t_message); });
  joypad_subscriber_ = create_subscription<hexapod_msgs::msg::JoypadState>(
      kTopicJoypadState, rclcpp::QoS(kDepth), [this](const hexapod_msgs::msg::JoypadState& t_message) {
        sticks_ = {.value = {.left_x = t_message.left_x,
                             .left_y = t_message.left_y,
                             .right_x = t_message.right_x,
                             .right_y = t_message.right_y},
                   .at = Clock::now()};
      });
  // Best effort hears a camera that publishes either way.
  camera_subscriber_ = create_subscription<sensor_msgs::msg::CameraInfo>(
      t_camera_info_topic, rclcpp::SensorDataQoS(),
      [this](const sensor_msgs::msg::CameraInfo& t_message) { OnCameraInfo(t_message); });
}

float DashboardNode::Age(const std::optional<Clock::time_point>& t_heard, const Clock::time_point t_now) {
  return t_heard ? std::chrono::duration<float>{t_now - *t_heard}.count() : kNeverHeard;
}

void DashboardNode::OnJointCommand(const sensor_msgs::msg::JointState& t_message) {
  // Heard and counted whatever it carries: the age and the rate are of the topic.
  const auto heard = Clock::now();
  command_heard_ = heard;
  command_rate_.Mark(heard);
  try {
    pose_.Update(t_message.name, t_message.position);
  } catch (const std::invalid_argument& error) {
    RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "a pose was not shown: %s", error.what());
  }
}

void DashboardNode::OnGaitState(const hexapod_msgs::msg::GaitState& t_message) {
  const auto heard = Clock::now();
  walk_ = {.value = {.gait = t_message.gait,
                     .selected = t_message.selected,
                     .pace = t_message.speed,
                     .walking = t_message.walking,
                     .x = t_message.base_x,
                     .y = t_message.base_y,
                     .yaw = t_message.base_yaw},
           .at = heard};
  try {
    const BasePose base{.x = t_message.base_x, .y = t_message.base_y, .yaw = t_message.base_yaw};
    const auto feet = ComposeFootholds(t_message.foot_x, t_message.foot_y, t_message.foot_z, foot_ground_tolerance_m_);
    track_.Add(base);
    walk_view_ = {.value = {.base = base, .feet = feet}, .at = heard};
  } catch (const std::invalid_argument& error) {
    RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs, "a step of the walk was not shown: %s",
                          error.what());
  }
}

void DashboardNode::OnCameraInfo(const sensor_msgs::msg::CameraInfo& t_message) {
  const auto heard = Clock::now();
  camera_heard_ = heard;
  camera_rate_.Mark(heard);
  if (t_message.width == 0 || t_message.height == 0) {
    RCLCPP_ERROR_THROTTLE(get_logger(), *get_clock(), kLogThrottleMs,
                          "the camera says its picture is %u by %u: nothing can be drawn over that", t_message.width,
                          t_message.height);
    return;
  }
  picture_ = {.value = {.width = t_message.width, .height = t_message.height}, .at = heard};
}

void DashboardNode::PublishJointStates() {
  sensor_msgs::msg::JointState message;
  message.header.stamp = now();
  message.name.reserve(kJointCount);
  for (const ModelJoint& joint : kModelJoints) {
    message.name.emplace_back(joint.joint);
  }
  message.position.assign(pose_.angles().begin(), pose_.angles().end());
  joint_publisher_->publish(message);
  // The same joints as they were commanded: degrees, 90 at rest, no sign.
  message.position.assign(pose_.commanded_degrees().begin(), pose_.commanded_degrees().end());
  degrees_publisher_->publish(message);
}

void DashboardNode::PublishHud() {
  if (!picture_) {
    return;  // no picture was ever seen to draw over
  }
  // A camera that fell silent keeps the size of its last picture, which the
  // viewer still shows, and is said to be silent over it.
  const PictureSize& size = picture_->value;
  const auto picture = Fresh(picture_);
  const Readings readings{.armed = Fresh(armed_),
                          .servo_ready = Fresh(servo_ready_),
                          .walk = Fresh(walk_),
                          .sticks = Fresh(sticks_),
                          .camera = picture ? std::optional{CameraReading{.width = picture->width,
                                                                          .height = picture->height,
                                                                          .rate_hz = camera_rate_.Rate(Clock::now())}}
                                            : std::nullopt};
  hud_publisher_->publish(
      ToMessage(ComposeHud(static_cast<double>(size.width), static_cast<double>(size.height), readings), now()));
}

void DashboardNode::PublishStatus() {
  const auto moment = Clock::now();
  const auto picture = Fresh(picture_);
  hexapod_msgs::msg::DashboardStatus status;
  status.joint_command_age_s = Age(command_heard_, moment);
  status.motion_enabled_age_s = Age(Heard(armed_), moment);
  status.servo_ready_age_s = Age(Heard(servo_ready_), moment);
  status.gait_state_age_s = Age(Heard(walk_), moment);
  status.joypad_state_age_s = Age(Heard(sticks_), moment);
  status.camera_age_s = Age(camera_heard_, moment);
  status.joint_command_rate_hz = static_cast<float>(command_rate_.Rate(moment));
  status.camera_rate_hz = static_cast<float>(camera_rate_.Rate(moment));
  status.camera_width = picture ? picture->width : 0U;
  status.camera_height = picture ? picture->height : 0U;
  status_publisher_->publish(status);
}

void DashboardNode::PublishWalk() {
  const auto view = Fresh(walk_view_);
  if (!view) {
    // Feet left in a viewer would look like a robot that still stands there.
    if (footholds_shown_) {
      footholds_publisher_->publish(NoFootholds(now()));
      footholds_shown_ = false;
    }
    return;
  }
  const builtin_interfaces::msg::Time stamp = now();
  walk_broadcaster_->sendTransform(ToTransform(view->base, stamp));
  track_publisher_->publish(ToMessage(track_, stamp));
  footholds_publisher_->publish(ToMessage(view->feet, stamp));
  footholds_shown_ = true;
}

}  // namespace hexapod::dashboard

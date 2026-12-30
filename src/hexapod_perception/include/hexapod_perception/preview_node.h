/**
 * @file preview_node.h
 * @brief The pictures of the depth sensor, small and slow, and what is near, for the dashboard.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_PERCEPTION_PREVIEW_NODE_H_
#define HEXAPOD_PERCEPTION_PREVIEW_NODE_H_

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <optional>
#include <rclcpp/rclcpp.hpp>
#include <string>
#include <vector>

#include "builtin_interfaces/msg/time.hpp"
#include "hexapod_msgs/msg/dashboard_obstacles.hpp"
#include "hexapod_perception/calibration_reader.h"
#include "hexapod_perception/depth_heatmap.h"
#include "hexapod_perception/depth_preview.h"
#include "hexapod_perception/obstacles.h"
#include "sensor_msgs/msg/image.hpp"

namespace hexapod::perception {

/**
 * @brief Republishes the depth picture with fewer pixels, fewer times a second.
 *
 * The full picture is 848 by 480 sixteen-bit pixels thirty times a second,
 * 24 MB/s. A viewer that asked for it over a WebSocket got a few pictures a
 * second and cost the machine a whole core. Half the pixels each
 * way at 5 Hz is 1 MB/s, and still millimetres.
 *
 * With `depth_alignment`, which is on by default, the small picture is then laid
 * over the colour picture by DepthAlignment, and all that follows is made from
 * that: it has the size of the colour picture divided by `decimation`, and is
 * in the frame of the colour lens. It needs the calibration of the camera, three
 * topics. **Until they are there, and whenever they cannot be used, nothing is
 * published**, neither depth nor obstacles, and the log says every five seconds
 * what is missing: a picture that only looks aligned would be worse than none.
 * Off, the small picture goes out as the depth lens saw it.
 *
 * With each small picture goes a `DashboardObstacles`: the place and the
 * distance of every part of the picture with something near in it, in the
 * pixels of the small picture and with its time stamp. How it is drawn is the
 * business of the viewer. It is the small picture read by ObstacleGrid, so it
 * lies over the colour picture if that does, and it is not a map. A
 * picture with nothing near sends a message with nothing in it, which is what
 * takes the last boxes away.
 *
 * For the layers of the viewer there are two more pictures: the small depth
 * drawn by DepthHeatmap, `bgr8`, and the infrared picture the depth is computed
 * from, made small in the same way, `mono8`. Both are raw: `republish` of
 * image_transport makes them JPEG, see camera_preview.launch.py. Neither is
 * worked out while nobody subscribes to it.
 *
 * With `depth_alignment` the infrared picture is laid over the colour picture
 * too, `bgr8` then, each pixel where the depth of the same pixel lies. It has no
 * distance of its own, so **where there is no depth there is a hole**, in
 * `kNoPlaceColour`. It needs the depth picture of the same moment, told by the
 * stamp, which the camera gives both: whichever comes first waits for the other,
 * and without it no infrared picture goes out, which is logged. So it comes as
 * often as the depth, `rate_hz`, and `infrared_rate_hz` can only make it fewer:
 * the places of a second depth picture would cost as much as the first.
 *
 * The node subscribes to a picture of the camera only while somebody
 * subscribes to something made from it, so a dashboard nobody looks at pulls
 * no picture across the network.
 *
 * Parameters: `input_topic`, `output_topic`, `rate_hz`, `decimation`,
 * `colour_topic`, `near_m`, `far_m`, `infrared_input_topic`, `infrared_topic`,
 * `infrared_rate_hz`, `obstacle_topic`, `obstacle_distance_m`,
 * `obstacle_fraction`, `obstacle_columns`, `obstacle_rows`, `depth_alignment`,
 * `depth_info_topic`, `colour_info_topic`, `depth_to_colour_topic`.
 */
class PreviewNode : public rclcpp::Node {
 public:
  /** @throws std::invalid_argument if a parameter is out of range */
  explicit PreviewNode(const rclcpp::NodeOptions& t_options = rclcpp::NodeOptions());

 private:
  /** @brief Subscribe when the first viewer comes, let go when the last leaves. */
  void FollowViewers();
  void OnDepth(const sensor_msgs::msg::Image::ConstSharedPtr& t_image);
  /**
   * @brief Lay the small picture in `pixels_` over the colour picture.
   *
   * @return false if it could not be, which was logged; `t_preview` is then of no use
   */
  bool Align(sensor_msgs::msg::Image& t_preview);
  void OnInfrared(const sensor_msgs::msg::Image::ConstSharedPtr& t_image);
  /** @brief Make the infrared picture small and send it, laid over the colour picture if the depth is. */
  void PublishInfrared(const sensor_msgs::msg::Image& t_image);
  /** @brief Send the infrared picture of the moment of the last aligned depth, once it is there. */
  void PairInfrared();

  std::string input_topic_;
  std::string infrared_input_topic_;
  std::size_t decimation_;
  RateGate gate_;
  RateGate infrared_gate_;
  DepthHeatmap heatmap_;
  ObstacleGrid obstacles_;
  std::vector<std::uint8_t> pixels_;
  std::vector<std::uint8_t> aligned_;
  /** @brief The newest infrared pictures, oldest first, until the depth of their moment comes. */
  std::deque<sensor_msgs::msg::Image::ConstSharedPtr> waiting_infrared_;
  /** @brief The moment of the last aligned depth, until its infrared picture went out. */
  std::optional<builtin_interfaces::msg::Time> unpaired_depth_;
  /** @brief None with `depth_alignment` off. */
  std::optional<CalibrationReader> calibration_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr publisher_;
  rclcpp::Publisher<hexapod_msgs::msg::DashboardObstacles>::SharedPtr obstacle_publisher_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr colour_publisher_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr infrared_publisher_;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr subscription_;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr infrared_subscription_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace hexapod::perception

#endif  // HEXAPOD_PERCEPTION_PREVIEW_NODE_H_

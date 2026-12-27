/**
 * @file preview_node.h
 * @brief The depth picture, small and slow, and what is near in it, for the dashboard.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef HEXAPOD_PERCEPTION_PREVIEW_NODE_H_
#define HEXAPOD_PERCEPTION_PREVIEW_NODE_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <rclcpp/rclcpp.hpp>
#include <string>
#include <vector>

#include "hexapod_msgs/msg/dashboard_obstacles.hpp"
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
 * With each small picture goes a `DashboardObstacles`: the place and the
 * distance of every part of the picture with something near in it, in the
 * pixels of the small picture and with its time stamp. How it is drawn is the
 * business of the viewer. It is the depth picture read by ObstacleGrid, so it
 * lies over the depth picture, not over the colour one, and it is not a map. A
 * picture with nothing near sends a message with nothing in it, which is what
 * takes the last boxes away.
 *
 * The node subscribes to the camera only while somebody subscribes to either
 * of the two, so a dashboard nobody looks at pulls no picture across the
 * network.
 *
 * Parameters: `input_topic`, `output_topic`, `rate_hz`, `decimation`,
 * `obstacle_topic`, `obstacle_distance_m`, `obstacle_fraction`,
 * `obstacle_columns`, `obstacle_rows`.
 */
class PreviewNode : public rclcpp::Node {
 public:
  /** @throws std::invalid_argument if a parameter is out of range */
  PreviewNode();

 private:
  /** @brief Subscribe when the first viewer comes, let go when the last leaves. */
  void FollowViewers();
  void OnImage(const sensor_msgs::msg::Image& t_image);

  std::string input_topic_;
  std::size_t decimation_;
  RateGate gate_;
  ObstacleGrid obstacles_;
  std::vector<std::uint8_t> pixels_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr publisher_;
  rclcpp::Publisher<hexapod_msgs::msg::DashboardObstacles>::SharedPtr obstacle_publisher_;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr subscription_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace hexapod::perception

#endif  // HEXAPOD_PERCEPTION_PREVIEW_NODE_H_

/**
 * @file preview_node.h
 * @brief The depth picture, small and slow, for the dashboard.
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

#include "hexapod_perception/depth_preview.h"
#include "sensor_msgs/msg/image.hpp"

namespace hexapod::perception {

/**
 * @brief Republishes the depth picture with fewer pixels, fewer times a second.
 *
 * The full picture is 848 by 480 sixteen-bit pixels thirty times a second,
 * 24 MB/s. A viewer that asked for it through the WebSocket bridge got a few
 * pictures a second and cost the machine a whole core. Half the pixels each
 * way at 5 Hz is 1 MB/s, and still millimetres.
 *
 * The node subscribes to the camera only while somebody subscribes to it, so
 * a dashboard nobody looks at pulls no picture across the network.
 *
 * Parameters: `input_topic`, `output_topic`, `rate_hz`, `decimation`.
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
  std::vector<std::uint8_t> pixels_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr publisher_;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr subscription_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}  // namespace hexapod::perception

#endif  // HEXAPOD_PERCEPTION_PREVIEW_NODE_H_

// sensor_msgs/Image -> Slint pixel buffer.
#pragma once

#include <optional>

#include <slint.h>

#include "sensor_msgs/msg/image.hpp"

namespace krabi_gui
{

/// Nothing if the image is empty, truncated or in an unknown layout. Thread-safe: it can be
/// done in the ROS thread, and the result given to the UI thread.
std::optional<slint::SharedPixelBuffer<slint::Rgba8Pixel>> to_pixel_buffer(
  const sensor_msgs::msg::Image & msg);

}  // namespace krabi_gui

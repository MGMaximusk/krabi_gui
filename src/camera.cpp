#include "krabi_gui/camera.hpp"

#include <algorithm>
#include <cctype>
#include <string>

namespace krabi_gui
{

std::optional<slint::SharedPixelBuffer<slint::Rgba8Pixel>> to_pixel_buffer(
  const sensor_msgs::msg::Image & msg)
{
  std::string enc = msg.encoding;
  std::transform(
    enc.begin(), enc.end(), enc.begin(), [](unsigned char c) {return std::tolower(c);});

  enum class Layout { Rgb, Bgr, Rgba, Bgra, Gray };
  Layout layout = Layout::Rgb;  // like the old GUI, anything unknown is shown as rgb8
  size_t bpp = 3;
  if (enc == "bgr8") {
    layout = Layout::Bgr;
  } else if (enc == "rgba8") {
    layout = Layout::Rgba;
    bpp = 4;
  } else if (enc == "bgra8") {
    layout = Layout::Bgra;
    bpp = 4;
  } else if (enc == "mono8" || enc == "8uc1") {
    layout = Layout::Gray;
    bpp = 1;
  }

  const size_t w = msg.width;
  const size_t h = msg.height;
  const size_t step = msg.step;
  if (w == 0 || h == 0 || step < w * bpp || msg.data.size() < step * h) {
    return std::nullopt;
  }

  slint::SharedPixelBuffer<slint::Rgba8Pixel> buffer(
    static_cast<uint32_t>(w), static_cast<uint32_t>(h));
  slint::Rgba8Pixel * out = buffer.begin();
  for (size_t y = 0; y < h; ++y) {
    const uint8_t * row = msg.data.data() + y * step;
    for (size_t x = 0; x < w; ++x, ++out) {
      const uint8_t * p = row + x * bpp;
      switch (layout) {
        case Layout::Rgb:
        case Layout::Rgba:
          *out = {p[0], p[1], p[2], 255};
          break;
        case Layout::Bgr:
        case Layout::Bgra:
          *out = {p[2], p[1], p[0], 255};
          break;
        case Layout::Gray:
          *out = {p[0], p[0], p[0], 255};
          break;
      }
    }
  }
  return buffer;
}

}  // namespace krabi_gui

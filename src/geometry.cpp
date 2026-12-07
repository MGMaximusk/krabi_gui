#include "krabi_gui/geometry.hpp"

#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <utility>

namespace krabi_gui
{

namespace
{

// Polygon given in the robot frame (front at -x), turned by -theta like the screen is y-down,
// then moved on the robot, and written as an SVG path.
std::string polygon(
  double x, double y, double theta, std::initializer_list<std::pair<double, double>> points)
{
  const double cx = kFieldW / 2.0 - x;
  const double cy = kFieldH / 2.0 + y;
  const double c = std::cos(theta);
  const double s = std::sin(theta);

  std::string out;
  char buf[96];
  bool first = true;
  for (const auto & [px, py] : points) {
    const double rx = px * c + py * s;
    const double ry = -px * s + py * c;
    std::snprintf(buf, sizeof buf, "%c %.4f %.4f ", first ? 'M' : 'L', cx + rx, cy + ry);
    out += buf;
    first = false;
  }
  return out + "Z";
}

}  // namespace

std::string robot_shape_path(double x, double y, double theta, double size)
{
  return polygon(
    x, y, theta,
    {{-size * 1.6, 0.0}, {size * 0.8, -size}, {size * 0.3, 0.0}, {size * 0.8, size}});
}

std::string arrow_path(double x, double y, double theta, double r)
{
  return polygon(
    x, y, theta, {{-r * 1.45, 0.0}, {-r * 0.95, -r * 0.4}, {-r * 0.95, r * 0.4}});
}

}  // namespace krabi_gui

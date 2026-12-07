// SVG paths drawn by the UI, in table metres from the top-left corner of the table.
//
// Robot frame: X positive = left, Y positive = bottom. The front of the robot is at -x.
#pragma once

#include <string>

namespace krabi_gui
{

constexpr double kFieldW = 3.0;
constexpr double kFieldH = 2.0;

/// The robot as a dart (Carte page). size in metres.
std::string robot_shape_path(double x, double y, double theta, double size);

/// A small arrow in front of a disc of radius r (Carte page).
std::string arrow_path(double x, double y, double theta, double r);

}  // namespace krabi_gui

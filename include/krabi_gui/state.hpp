// Plain state of the match, the robot and the tirette. UI thread only.
#pragma once

#include <optional>
#include <string>
#include <utility>

namespace krabi_gui
{

struct Match
{
  std::string team_color = "blue";
  bool color_editable = false;  // the GUI is the authority
  bool color_known = false;     // false until read from the robot
  int score = 0;
  int time_remaining = 100;
  std::string strategy_step;

  /// Returns true if the colour changed (or was read for the first time).
  bool set_team_color(const std::string & color)
  {
    if (team_color != color || !color_known) {
      team_color = color;
      color_known = true;
      return true;
    }
    return false;
  }
};

struct Tirette
{
  bool inserted = false;
  bool known = false;  // false until the robot says something

  /// From the /krabi_ns/tirette topic: true = tirette removed = GO.
  void update_removed(bool removed)
  {
    if (!known || inserted == removed) {
      known = true;
      inserted = !removed;
    }
  }
};

struct Battery
{
  double voltage = 0.0;
  double percentage = 0.0;

  bool ok() const {return percentage >= 0.2;}
};

struct RobotStatus
{
  double x = 0.0;
  double y = 0.0;
  double angle = 0.0;  // radians

  // Empty means "not yet received"
  std::optional<std::pair<double, double>> obstacle_front;
  std::optional<std::pair<double, double>> obstacle_behind;
  std::optional<Battery> power_battery;
  std::optional<Battery> elec_battery;
};

}  // namespace krabi_gui

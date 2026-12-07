// Live diagnostics: ROS DiagnosticArray + system checks. UI thread only, no Slint, no ROS.
#pragma once

#include <map>
#include <optional>
#include <utility>
#include <string>
#include <vector>

#include "krabi_gui/banner.hpp"
#include "krabi_gui/system.hpp"

namespace krabi_gui
{

struct RosStatus
{
  std::string name;
  int level = 0;  // diagnostic_msgs/DiagnosticStatus: 0 OK, 1 WARN, 2 ERROR, 3 STALE
  std::string message;
  std::vector<std::pair<std::string, std::string>> values;  // key / value of the diagnostic
};

struct RosItem
{
  std::string name;
  bool ok = false;
  bool warning = false;
  int level = 0;
  std::string message;
  std::string details;  // "key: value", one per line

  bool operator==(const RosItem & other) const = default;
};

/// The GoalStrat diagnostic ("<node>: GoalStrat"), if it is in the list.
std::optional<GoalStratStatus> find_goal_strat(const std::vector<RosStatus> & statuses);

class Diagnostics
{
public:
  static constexpr double kRosSilenceS = 5.0;

  void update_from_diagnostics(const std::vector<RosStatus> & statuses, double now_s);

  /// Forget the ROS statuses if nobody publishes them any more.
  void check_ros_silence(double now_s);

  void set_system(const SystemProbe & probe);

  /// Sorted by name.
  const std::vector<RosItem> & ros_items() const {return ros_items_;}
  const SystemProbe & system() const {return system_;}

  /// True once after each change of the lists (to refresh the models).
  bool take_ros_dirty() {return std::exchange(ros_dirty_, false);}
  bool take_services_dirty() {return std::exchange(services_dirty_, false);}

private:
  void rebuild();

  std::map<std::string, RosItem> ros_status_;
  std::vector<RosItem> ros_items_;
  double last_ros_time_ = 0.0;
  bool has_ros_time_ = false;
  SystemProbe system_;
  bool ros_dirty_ = true;
  bool services_dirty_ = true;
};

}  // namespace krabi_gui

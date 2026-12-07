#include "krabi_gui/diagnostics.hpp"

#include <string_view>

namespace krabi_gui
{

namespace
{

std::string format_details(const RosStatus & s)
{
  std::string details;
  for (const auto & [key, value] : s.values) {
    if (!details.empty()) {
      details += '\n';
    }
    details += key + ": " + value;
  }
  return details;
}

}  // namespace

std::optional<GoalStratStatus> find_goal_strat(const std::vector<RosStatus> & statuses)
{
  for (const auto & s : statuses) {
    // diagnostic_updater prefixes the name of the task with the one of the node
    if (std::string_view(s.name).ends_with("GoalStrat")) {
      GoalStratStatus status;
      status.level = s.level;
      status.message = s.message;
      for (const auto & [key, value] : s.values) {
        if (key == "state") {
          status.state = value;
        }
      }
      return status;
    }
  }
  return std::nullopt;
}

void Diagnostics::update_from_diagnostics(const std::vector<RosStatus> & statuses, double now_s)
{
  last_ros_time_ = now_s;
  has_ros_time_ = true;
  for (const auto & s : statuses) {
    ros_status_[s.name] = {
      s.name, s.level == 0, s.level == 1, s.level, s.message, format_details(s)};
  }
  rebuild();
}

void Diagnostics::check_ros_silence(double now_s)
{
  if (has_ros_time_ && now_s - last_ros_time_ > kRosSilenceS) {
    ros_status_.clear();
    rebuild();
  }
}

void Diagnostics::set_system(const SystemProbe & probe)
{
  if (probe.services != system_.services) {
    services_dirty_ = true;
  }
  system_ = probe;
}

void Diagnostics::rebuild()
{
  std::vector<RosItem> items;
  for (const auto & [name, item] : ros_status_) {
    items.push_back(item);
  }
  if (items != ros_items_) {
    ros_items_ = std::move(items);
    ros_dirty_ = true;
  }
}

}  // namespace krabi_gui

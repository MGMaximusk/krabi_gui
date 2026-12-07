#include "krabi_gui/banner.hpp"

#include <string_view>

namespace krabi_gui
{

namespace
{

bool recalage_in_progress(const GoalStratStatus & status)
{
  return std::string_view(status.message).starts_with(kRecalageInProgress);
}

}  // namespace

Banner banner(bool alive, const GoalStratStatus & status)
{
  if (!alive) {
    return {"ROBOT DÉMARRE…", "grey"};
  }
  const std::string & text = status.message.empty() ? status.state : status.message;
  if (status.level >= 2) {
    return {text, "error"};
  }
  if (status.level == 1) {
    return {text, "warn"};
  }
  if (recalage_in_progress(status) || status.state == "INIT") {
    return {text, "busy"};
  }
  if (status.state == "WAIT_TIRETTE_IN") {
    return {text, "wait"};
  }
  if (status.state == "WAIT_TIRETTE") {
    return {text, "ready"};
  }
  if (status.state == "RUN") {
    return {text, "match"};
  }
  if (status.state == "EXIT" || status.state == "ALL_DONE") {
    return {text, "end"};
  }
  return {text, "grey"};
}

bool can_recalage(bool alive, const GoalStratStatus & status)
{
  // Same condition as the service start_recalage (goal_strategy, recalage.cpp)
  return alive && (status.state == "WAIT_TIRETTE_IN" || status.state == "WAIT_TIRETTE") &&
         !recalage_in_progress(status);
}

bool can_restart(bool alive, const GoalStratStatus & status)
{
  return !(alive && status.state == "RUN");
}

}  // namespace krabi_gui

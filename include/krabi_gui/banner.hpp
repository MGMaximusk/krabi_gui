// Banner shown on every page: what the robot is doing, and whether it is ready.
//
// No Slint and no ROS here, so that the rules can be tested alone (test/test_banner.cpp).
#pragma once

#include <string>

namespace krabi_gui
{

struct Banner
{
  std::string text;
  // grey, wait (yellow, blinking), busy, ready, warn, error, match, end
  std::string kind;

  bool operator==(const Banner & other) const = default;
};

/// The GoalStrat diagnostic (goal_strategy, GoalStrat::produce_diagnostics).
struct GoalStratStatus
{
  int level = 0;  // diagnostic_msgs/DiagnosticStatus: 0 OK, 1 WARN, 2 ERROR, 3 STALE
  std::string message;
  /// Value of the "state" key: INIT, WAIT_TIRETTE_IN, WAIT_TIRETTE, RUN, EXIT or ALL_DONE.
  std::string state;

  bool operator==(const GoalStratStatus & other) const = default;
};

/// Message of the GoalStrat diagnostic while a recalage runs (the state does not change).
constexpr const char * kRecalageInProgress = "Recalage bordure in progress";

/// alive: GoalStrat published its diagnostic recently, and is not being restarted.
/// The text is the message of the diagnostic, its colour comes from the level and the state.
Banner banner(bool alive, const GoalStratStatus & status);

/// Allow a recalage while waiting for the tirette, not during init, another recalage or a match.
bool can_recalage(bool alive, const GoalStratStatus & status);

/// Forbid restarting the robot during a match, unless it is silent (crashed).
bool can_restart(bool alive, const GoalStratStatus & status);

}  // namespace krabi_gui

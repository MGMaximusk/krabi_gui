// Pre-match state of the robot (its GoalStrat diagnostic), recalage and restart.
// UI thread only, no Slint, no ROS.
#pragma once

#include <functional>
#include <optional>
#include <string>

#include "krabi_gui/banner.hpp"

namespace krabi_gui
{

class PreMatch
{
public:
  using Clock = std::function<double()>;  // seconds

  static constexpr double kSilenceS = 3.0;   // diagnostic_updater publishes at 1 Hz
  static constexpr double kRestartS = 20.0;  // no silence seen by then: the restart did not work

  explicit PreMatch(Clock clock = steady_seconds);

  // The GUI asks the robot, the owner of this object forwards the request
  std::function<void()> on_recalage_requested;
  std::function<void()> on_restart_requested;

  // ── Inputs ──────────────────────────────────────────────────────────────
  void on_goal_strat(const GoalStratStatus & status);
  void on_answer(bool success, const std::string & message);

  /// Recompute the banner: call it often (time passes).
  void refresh();

  // ── Actions ─────────────────────────────────────────────────────────────
  void start_recalage();
  /// RESTART COLOR: new ROS stack, so forget everything the old one said.
  void restart();

  // ── Outputs ─────────────────────────────────────────────────────────────
  const Banner & banner() const {return banner_;}
  bool can_recalage() const {return can_recalage_;}
  bool can_restart() const {return can_restart_;}
  /// RESTART COLOR asked, the old stack may still be talking: do not trust it.
  bool restarting() const {return restart_at_.has_value();}
  /// Last refusal of the robot, empty if none.
  const std::string & message() const {return message_;}

  static double steady_seconds();

private:
  bool alive() const;

  Clock clock_;

  GoalStratStatus status_;
  std::optional<double> last_state_;  // time of the last diagnostic received
  std::optional<double> restart_at_;  // time of the restart, until the robot goes silent
  std::string message_;
  Banner banner_;
  bool can_recalage_ = false;
  bool can_restart_ = true;
};

}  // namespace krabi_gui

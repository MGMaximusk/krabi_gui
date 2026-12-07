#include "krabi_gui/pre_match.hpp"

#include <chrono>
#include <utility>

namespace krabi_gui
{

double PreMatch::steady_seconds()
{
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}

PreMatch::PreMatch(Clock clock)
: clock_(std::move(clock))
{
  refresh();
}

bool PreMatch::alive() const
{
  return !restart_at_ && last_state_ && clock_() - *last_state_ < kSilenceS;
}

void PreMatch::on_goal_strat(const GoalStratStatus & status)
{
  const double now = clock_();
  if (restart_at_) {
    // Until it goes silent, this is still the old stack talking
    const bool silent = !last_state_ || now - *last_state_ >= kSilenceS;
    if (silent || now - *restart_at_ > kRestartS) {
      restart_at_.reset();
    }
  }
  last_state_ = now;
  if (!restart_at_) {
    if (status != status_) {
      message_.clear();
    }
    status_ = status;
  }
  refresh();
}

void PreMatch::on_answer(bool success, const std::string & message)
{
  message_ = success ? "" : message;
}

void PreMatch::refresh()
{
  // A robot which never published its diagnostic cannot show that it restarted: do not hide
  // its colour and tirette for ever.
  if (restart_at_ && !last_state_ && clock_() - *restart_at_ > kRestartS) {
    restart_at_.reset();
  }
  const bool is_alive = alive();
  banner_ = krabi_gui::banner(is_alive, status_);
  can_recalage_ = krabi_gui::can_recalage(is_alive, status_);
  can_restart_ = krabi_gui::can_restart(is_alive, status_);
}

void PreMatch::start_recalage()
{
  if (can_recalage_) {
    message_.clear();
    if (on_recalage_requested) {
      on_recalage_requested();
    }
  }
}

void PreMatch::restart()
{
  if (!can_restart_) {
    return;
  }
  restart_at_ = clock_();
  status_ = {};
  message_.clear();
  refresh();
  if (on_restart_requested) {
    on_restart_requested();
  }
}

}  // namespace krabi_gui

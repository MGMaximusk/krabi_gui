// Rules of the state banner (no Slint, no ROS).
#include <gtest/gtest.h>

#include "krabi_gui/banner.hpp"

using krabi_gui::Banner;
using krabi_gui::banner;
using krabi_gui::can_recalage;
using krabi_gui::can_restart;
using krabi_gui::GoalStratStatus;

namespace
{

struct Case
{
  bool alive;
  GoalStratStatus status;
  std::string text;
  std::string kind;
};

}  // namespace

TEST(Banner, Rules)
{
  const std::vector<Case> cases = {
    {false, {0, "Waiting for tirette to be in", "WAIT_TIRETTE_IN"}, "ROBOT DÉMARRE…", "grey"},
    {false, {}, "ROBOT DÉMARRE…", "grey"},
    {true, {0, "Initialisation in progress (elevator homing)", "INIT"},
      "Initialisation in progress (elevator homing)", "busy"},
    {true, {0, "Waiting for tirette to be in", "WAIT_TIRETTE_IN"},
      "Waiting for tirette to be in", "wait"},
    {true, {0, "Waiting for tirette to be out", "WAIT_TIRETTE"},
      "Waiting for tirette to be out", "ready"},
    {true, {0, "Recalage bordure in progress", "WAIT_TIRETTE_IN"},
      "Recalage bordure in progress", "busy"},
    {true, {1, "Recalage bordure failed: no contact", "WAIT_TIRETTE_IN"},
      "Recalage bordure failed: no contact", "warn"},
    {true, {2, "Unable to find a transform from map to odom", "WAIT_TIRETTE"},
      "Unable to find a transform from map to odom", "error"},
    {true, {3, "stale", "RUN"}, "stale", "error"},
    {true, {0, "Goalstrat running", "RUN"}, "Goalstrat running", "match"},
    {true, {0, "All done", "ALL_DONE"}, "All done", "end"},
    {true, {0, "Exiting", "EXIT"}, "Exiting", "end"},
    {true, {0, "", "RUN"}, "RUN", "match"},  // no message: show the state
    {true, {0, "whatever", "NEW_STATE"}, "whatever", "grey"},
  };
  for (const auto & c : cases) {
    SCOPED_TRACE(c.status.message);
    EXPECT_EQ(banner(c.alive, c.status), (Banner{c.text, c.kind}));
  }
}

TEST(Banner, CanRecalage)
{
  const std::vector<std::pair<GoalStratStatus, bool>> cases = {
    {{0, "Waiting for tirette to be in", "WAIT_TIRETTE_IN"}, true},
    {{0, "Waiting for tirette to be out", "WAIT_TIRETTE"}, true},
    {{1, "Recalage bordure failed: x", "WAIT_TIRETTE_IN"}, true},
    {{0, "Recalage bordure in progress", "WAIT_TIRETTE_IN"}, false},
    {{0, "Initialisation in progress (elevator homing)", "INIT"}, false},
    {{0, "Goalstrat running", "RUN"}, false},
    {{0, "All done", "ALL_DONE"}, false},
    {{}, false},
  };
  for (const auto & [status, allowed] : cases) {
    SCOPED_TRACE(status.message);
    EXPECT_EQ(can_recalage(true, status), allowed);
    EXPECT_FALSE(can_recalage(false, status));
  }
}

TEST(Banner, RestartIsForbiddenOnlyDuringAMatch)
{
  EXPECT_FALSE(can_restart(true, {0, "Goalstrat running", "RUN"}));
  EXPECT_TRUE(can_restart(false, {0, "Goalstrat running", "RUN"}));  // crashed
  EXPECT_TRUE(can_restart(true, {0, "All done", "ALL_DONE"}));
  EXPECT_TRUE(can_restart(true, {0, "Recalage bordure in progress", "WAIT_TIRETTE_IN"}));
}

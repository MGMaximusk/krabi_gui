// Restart / silence logic of the pre-match state (no Slint, no ROS).
#include <gtest/gtest.h>

#include "krabi_gui/pre_match.hpp"

using krabi_gui::GoalStratStatus;
using krabi_gui::PreMatch;

namespace
{

const GoalStratStatus kWaiting{0, "Waiting for tirette to be in", "WAIT_TIRETTE_IN"};
const GoalStratStatus kRecalage{0, "Recalage bordure in progress", "WAIT_TIRETTE_IN"};
const GoalStratStatus kInit{0, "Initialisation in progress (elevator homing)", "INIT"};
const GoalStratStatus kRun{0, "Goalstrat running", "RUN"};

struct Fixture : ::testing::Test
{
  double now = 100.0;
  int recalages = 0;
  int restarts = 0;
  PreMatch pm{[this] {return now;}};

  Fixture()
  {
    pm.on_recalage_requested = [this] {++recalages;};
    pm.on_restart_requested = [this] {++restarts;};
  }
};

}  // namespace

TEST_F(Fixture, SilentRobotIsStarting)
{
  EXPECT_EQ(pm.banner().kind, "grey");
  EXPECT_EQ(pm.banner().text, "ROBOT DÉMARRE…");
  EXPECT_FALSE(pm.can_recalage());
  pm.start_recalage();
  EXPECT_EQ(recalages, 0);
}

TEST_F(Fixture, DiagnosticGivesTheBannerAndGoesSilentAfterThreeSeconds)
{
  pm.on_goal_strat(kWaiting);
  EXPECT_EQ(pm.banner().kind, "wait");
  EXPECT_EQ(pm.banner().text, "Waiting for tirette to be in");
  EXPECT_TRUE(pm.can_recalage());

  now += 2.9;
  pm.refresh();
  EXPECT_EQ(pm.banner().kind, "wait");
  now += 0.2;
  pm.refresh();
  EXPECT_EQ(pm.banner().kind, "grey");
}

TEST_F(Fixture, RecalageRequestsAndRefusalIsKeptUntilTheDiagnosticChanges)
{
  pm.on_goal_strat(kWaiting);
  pm.start_recalage();
  EXPECT_EQ(recalages, 1);
  pm.on_answer(false, "pas maintenant");
  EXPECT_EQ(pm.message(), "pas maintenant");
  pm.on_goal_strat(kWaiting);
  EXPECT_EQ(pm.message(), "pas maintenant");
  pm.on_goal_strat(kRecalage);
  EXPECT_EQ(pm.message(), "");
  EXPECT_FALSE(pm.can_recalage());
}

TEST_F(Fixture, RestartForgetsTheOldStackUntilItGoesSilent)
{
  pm.on_goal_strat(kWaiting);
  pm.restart();
  EXPECT_EQ(restarts, 1);
  EXPECT_TRUE(pm.restarting());
  EXPECT_EQ(pm.banner().kind, "grey");

  // The old stack still talks: ignored
  now += 1.0;
  pm.on_goal_strat(kWaiting);
  EXPECT_TRUE(pm.restarting());
  EXPECT_EQ(pm.banner().kind, "grey");

  // It went silent, then the new stack talks
  now += 5.0;
  pm.on_goal_strat(kInit);
  EXPECT_FALSE(pm.restarting());
  EXPECT_EQ(pm.banner().kind, "busy");
}

TEST_F(Fixture, RestartThatDidNotWorkShowsTheOldRobotAgain)
{
  pm.on_goal_strat(kWaiting);
  pm.restart();
  for (int i = 0; i < 25; ++i) {  // 1 Hz for 25 s, it never goes silent
    now += 1.0;
    pm.on_goal_strat(kWaiting);
  }
  EXPECT_FALSE(pm.restarting());
  EXPECT_EQ(pm.banner().kind, "wait");
}

TEST_F(Fixture, RestartOfARobotWithoutDiagnosticEndsAfterTwentySeconds)
{
  pm.restart();
  EXPECT_TRUE(pm.restarting());
  now += 19.0;
  pm.refresh();
  EXPECT_TRUE(pm.restarting());
  now += 2.0;
  pm.refresh();
  EXPECT_FALSE(pm.restarting());
}

TEST_F(Fixture, RestartKeepsHidingARobotWhichWentSilent)
{
  pm.on_goal_strat(kWaiting);
  pm.restart();
  now += 60.0;
  pm.refresh();
  EXPECT_TRUE(pm.restarting());
}

TEST_F(Fixture, NoRestartDuringAMatch)
{
  pm.on_goal_strat(kRun);
  pm.restart();
  EXPECT_EQ(restarts, 0);
  EXPECT_FALSE(pm.restarting());
}

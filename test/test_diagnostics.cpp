// ROS diagnostics: the list, the details, and the GoalStrat one (no Slint, no ROS).
#include <gtest/gtest.h>

#include "krabi_gui/diagnostics.hpp"

using krabi_gui::Diagnostics;
using krabi_gui::find_goal_strat;
using krabi_gui::RosStatus;

TEST(Diagnostics, FindsGoalStratByTheEndOfItsName)
{
  const std::vector<RosStatus> statuses = {
    {"ldlidar: LD06", 2, "Unable to find lidar", {}},
    {"goal_strat: GoalStrat", 1, "Recalage bordure failed: x",
      {{"state", "WAIT_TIRETTE_IN"}}},
  };
  const auto goal_strat = find_goal_strat(statuses);
  ASSERT_TRUE(goal_strat);
  EXPECT_EQ(goal_strat->level, 1);
  EXPECT_EQ(goal_strat->message, "Recalage bordure failed: x");
  EXPECT_EQ(goal_strat->state, "WAIT_TIRETTE_IN");
  EXPECT_FALSE(find_goal_strat({statuses[0]}));
  EXPECT_FALSE(find_goal_strat({}));
}

TEST(Diagnostics, ItemKeepsLevelMessageAndDetails)
{
  Diagnostics d;
  d.update_from_diagnostics(
    {{"b: B", 0, "fine", {}}, {"a: A", 2, "a very long message", {{"k1", "v1"}, {"k2", "v2"}}}},
    10.0);
  const auto & items = d.ros_items();
  ASSERT_EQ(items.size(), 2u);
  EXPECT_EQ(items[0].name, "a: A");  // sorted by name
  EXPECT_FALSE(items[0].ok);
  EXPECT_FALSE(items[0].warning);
  EXPECT_EQ(items[0].level, 2);
  EXPECT_EQ(items[0].message, "a very long message");
  EXPECT_EQ(items[0].details, "k1: v1\nk2: v2");
  EXPECT_EQ(items[1].details, "");
  EXPECT_TRUE(items[1].ok);
}

TEST(Diagnostics, ForgetsTheStatusesWhenNobodyPublishes)
{
  Diagnostics d;
  d.update_from_diagnostics({{"a: A", 0, "ok", {}}}, 10.0);
  d.check_ros_silence(14.0);
  EXPECT_EQ(d.ros_items().size(), 1u);
  d.check_ros_silence(16.0);
  EXPECT_TRUE(d.ros_items().empty());
}

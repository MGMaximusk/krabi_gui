#include <gtest/gtest.h>

#include <cstdio>

#include "krabi_gui/geometry.hpp"

using krabi_gui::arrow_path;
using krabi_gui::robot_shape_path;

namespace
{

// First vertex of an SVG path "M x y L ..."
void first_point(const std::string & path, double & x, double & y)
{
  ASSERT_EQ(std::sscanf(path.c_str(), "M %lf %lf", &x, &y), 2) << path;
}

}  // namespace

TEST(Geometry, ArrowPointsToTheFrontOfTheRobotAtMinusX)
{
  double x = 0.0;
  double y = 0.0;
  // Robot at the table centre, angle 0: the tip is at -x of the robot, so towards +x of the screen
  first_point(arrow_path(0.0, 0.0, 0.0, 0.1), x, y);
  EXPECT_NEAR(x, 1.5 - 0.145, 1e-3);
  EXPECT_NEAR(y, 1.0, 1e-3);
}

TEST(Geometry, ArrowTurnsWithTheAngle)
{
  double x = 0.0;
  double y = 0.0;
  // The screen is y-down: a quarter turn puts the tip towards the bottom (+y of the screen)
  first_point(arrow_path(0.0, 0.0, 1.5707963267948966, 0.1), x, y);
  EXPECT_NEAR(x, 1.5, 1e-3);
  EXPECT_NEAR(y, 1.0 + 0.145, 1e-3);
}

TEST(Geometry, RobotIsMovedOnTheTable)
{
  double x = 0.0;
  double y = 0.0;
  // Robot at (1, 0.5): x+ is to the left of the screen, y+ to the bottom
  first_point(robot_shape_path(1.0, 0.5, 0.0, 0.1), x, y);
  EXPECT_NEAR(x, 1.5 - 1.0 - 0.16, 1e-3);
  EXPECT_NEAR(y, 1.0 + 0.5, 1e-3);
}

TEST(Geometry, PathIsClosed)
{
  const std::string path = robot_shape_path(0.0, 0.0, 0.0, 0.1);
  EXPECT_EQ(path.back(), 'Z');
}

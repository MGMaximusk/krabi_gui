// The ROS node of the GUI against a fake simulator (no Slint, no Gazebo).
//
// In simulation, the TF carry the simulated time, which restarts at 0 with the simulator. The GUI
// stays up: its pose must follow the new run, not stay on the last pose of the previous one
// (a TF buffer refuses data older than the data it holds: TF_OLD_DATA).
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <thread>
#include <unistd.h>

#include <gtest/gtest.h>
#include <rclcpp/rclcpp.hpp>
#include <rosgraph_msgs/msg/clock.hpp>
#include <tf2_msgs/msg/tf_message.hpp>

#include "krabi_gui/ros_node.hpp"

using namespace std::chrono_literals;

namespace
{

// A simulator: /clock at 100 Hz and the TF map -> base_link, whose x is a run counter * 100 plus
// the time since the start of the run. restart(): the clock starts again from a given time.
class FakeSimulator : public rclcpp::Node
{
public:
  FakeSimulator()
  : Node("fake_simulator")
  {
    clock_pub_ = create_publisher<rosgraph_msgs::msg::Clock>("/clock", 10);
    tf_pub_ = create_publisher<tf2_msgs::msg::TFMessage>("/tf", 100);
    timer_ = create_wall_timer(10ms, [this] {publish();});
  }

  void restart(double first_stamp, int run)
  {
    std::lock_guard<std::mutex> lock(mutex_);
    start_ = std::chrono::steady_clock::now();
    first_stamp_ = first_stamp;
    run_ = run;
  }

private:
  void publish()
  {
    std::lock_guard<std::mutex> lock(mutex_);
    const double elapsed = std::chrono::duration<double>(
      std::chrono::steady_clock::now() - start_).count();
    const double sim_time = first_stamp_ + elapsed;

    rosgraph_msgs::msg::Clock clock;
    clock.clock.sec = static_cast<int32_t>(sim_time);
    clock.clock.nanosec = static_cast<uint32_t>((sim_time - clock.clock.sec) * 1e9);
    clock_pub_->publish(clock);

    geometry_msgs::msg::TransformStamped tf;
    tf.header.stamp = clock.clock;
    tf.header.frame_id = "map";
    tf.child_frame_id = "base_link";
    tf.transform.translation.x = 100. * run_ + elapsed;
    tf.transform.rotation.w = 1.0;
    tf2_msgs::msg::TFMessage msg;
    msg.transforms.push_back(tf);
    tf_pub_->publish(msg);
  }

  std::mutex mutex_;
  std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now();
  double first_stamp_ = 0.;
  int run_ = 0;
  rclcpp::Publisher<rosgraph_msgs::msg::Clock>::SharedPtr clock_pub_;
  rclcpp::Publisher<tf2_msgs::msg::TFMessage>::SharedPtr tf_pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

bool wait_until(const std::function<bool()> & condition, std::chrono::milliseconds timeout)
{
  const auto deadline = std::chrono::steady_clock::now() + timeout;
  while (!condition() && std::chrono::steady_clock::now() < deadline) {
    std::this_thread::sleep_for(20ms);
  }
  return condition();
}

}  // namespace

TEST(RosNode, PoseFollowsARestartOfTheSimulator)
{
  std::atomic<double> last_x{-1.};
  krabi_gui::GuiSink sink;
  sink.pose = [&last_x](double x, double, double) {last_x = x;};

  krabi_gui::NodeOptions options;
  options.simu = true;
  auto gui = std::make_shared<krabi_gui::KrabiGuiNode>(sink, options);
  auto simulator = std::make_shared<FakeSimulator>();

  rclcpp::executors::MultiThreadedExecutor executor;
  executor.add_node(gui);
  executor.add_node(simulator);
  std::thread spinner([&executor] {executor.spin();});

  gui->enable_tf();

  // First run: the simulated time starts at 600 s (the simulator was up for 10 minutes)
  simulator->restart(600., 1);
  ASSERT_TRUE(wait_until([&last_x] {return last_x >= 100.5;}, 5s)) << "no pose in the first run";

  // The simulator is restarted: the clock starts again from 0
  simulator->restart(0., 2);
  EXPECT_TRUE(wait_until([&last_x] {return last_x >= 200.;}, 5s))
    << "the pose does not follow the new run (stuck at x=" << last_x << ")";

  executor.cancel();
  spinner.join();
}

int main(int argc, char ** argv)
{
  // Private ROS domain: the fake simulator must not reach a running robot or simulation
  setenv("ROS_DOMAIN_ID", std::to_string(1 + getpid() % 101).c_str(), 1);
  ::testing::InitGoogleTest(&argc, argv);
  rclcpp::init(argc, argv);
  const int result = RUN_ALL_TESTS();
  rclcpp::shutdown();
  return result;
}

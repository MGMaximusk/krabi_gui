// Krabi GUI — main entry point.
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "rclcpp/rclcpp.hpp"

#include "app.hpp"

namespace
{

std::atomic<bool> g_quit{false};

void on_signal(int)
{
  g_quit = true;
}

void usage()
{
  std::puts(
    "usage: krabi_gui [--simu] [--publish-tirette]\n"
    "  --simu              use the simulation camera topic and fixed battery values\n"
    "  --publish-tirette   publish the team colour to /krabi_ns/is_blue (default: subscribe)");
}

}  // namespace

int main(int argc, char ** argv)
{
  using namespace std::chrono_literals;

  // Not an error if ROS is unavailable: the GUI then runs in offline mode (see below)
  std::vector<std::string> args;
  bool ros_ok = true;
  try {
    args = rclcpp::init_and_remove_ros_arguments(argc, argv);
  } catch (const std::exception & e) {
    std::fprintf(stderr, "[krabi_gui] ROS unavailable — running in offline mode: %s\n", e.what());
    ros_ok = false;
    args.assign(argv, argv + argc);
  }

  krabi_gui::NodeOptions options;
  for (size_t i = 1; i < args.size(); ++i) {
    if (args[i] == "--simu") {
      options.simu = true;
    } else if (args[i] == "--publish-tirette") {
      options.publish_tirette = true;
    } else if (args[i] == "--help" || args[i] == "-h") {
      usage();
      return 0;
    } else {
      std::fprintf(stderr, "[krabi_gui] unknown argument: %s\n", args[i].c_str());
      usage();
      return 2;
    }
  }

  // Ctrl+C quits: the signal only raises a flag, the UI thread polls it
  std::signal(SIGINT, on_signal);
  std::signal(SIGTERM, on_signal);
  slint::Timer quit_timer;
  quit_timer.start(slint::TimerMode::Repeated, 200ms, [] {
      if (g_quit) {
        slint::quit_event_loop();
      }
  });

  auto window = MainWindow::create();
  krabi_gui::App app(window, options);

  // Start ROS (non-fatal if unavailable)
  rclcpp::executors::SingleThreadedExecutor executor;
  std::shared_ptr<krabi_gui::KrabiGuiNode> node;
  std::thread spin_thread;
  if (ros_ok) {
    try {
      node = std::make_shared<krabi_gui::KrabiGuiNode>(app.make_sink(), options);
      executor.add_node(node);
      app.set_node(node);
      spin_thread = std::thread([&executor] {
          try {
            executor.spin();
          } catch (const std::exception & e) {
            // Without this thread the GUI receives nothing any more: say why
            std::fprintf(stderr, "[krabi_gui] ROS thread stopped: %s\n", e.what());
          }
      });
    } catch (const std::exception & e) {
      std::fprintf(stderr, "[krabi_gui] ROS unavailable — running in offline mode: %s\n", e.what());
      node.reset();
    }
  }

  app.run();

  // The node holds functions that reach the App: stop it first
  if (spin_thread.joinable()) {
    executor.cancel();
    spin_thread.join();
  }
  app.set_node(nullptr);
  node.reset();
  if (ros_ok) {
    rclcpp::shutdown();
  }
  return 0;
}

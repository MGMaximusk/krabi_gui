// The glue: state of the GUI (UI thread), pushed to the Slint `Backend` global every 100 ms.
#pragma once

#include <atomic>
#include <memory>
#include <vector>

#include <slint.h>

#include "main.h"  // generated from ui/main.slint

#include "krabi_gui/diagnostics.hpp"
#include "krabi_gui/pre_match.hpp"
#include "krabi_gui/ros_node.hpp"
#include "krabi_gui/state.hpp"

namespace krabi_gui
{

class App
{
public:
  App(slint::ComponentHandle<MainWindow> window, NodeOptions options);
  ~App();

  App(const App &) = delete;
  App & operator=(const App &) = delete;

  /// What the ROS node tells the GUI: each function is called from the ROS thread, and does
  /// its work in the UI thread.
  GuiSink make_sink();

  /// Give the node once it exists (it needs the sink first). Not called when ROS is unavailable.
  void set_node(std::shared_ptr<KrabiGuiNode> node);

  void run() {window_->run();}

private:
  void on_page_changed(int page);
  void set_team_color(const std::string & color);
  void poll_system();
  void tick();
  void sync();
  static DiagItem to_diag_item(const RosItem & item);
  void sync_selected_diagnostic();

  slint::ComponentHandle<MainWindow> window_;
  NodeOptions options_;
  std::shared_ptr<KrabiGuiNode> node_;

  Match match_;
  RobotStatus robot_;
  Tirette tirette_;
  Diagnostics diagnostics_;
  PreMatch pre_match_;
  bool recording_ = false;
  std::string selected_diag_;  // name of the ROS diagnostic shown in detail
  bool selected_dirty_ = false;

  std::shared_ptr<slint::VectorModel<DiagItem>> ros_model_;
  std::shared_ptr<slint::VectorModel<DiagItem>> services_model_;

  bool has_frame_ = false;
  std::atomic<double> last_frame_s_{0.0};  // ROS thread: rate limit of the camera

  // Tells the worker threads that the App is gone
  std::shared_ptr<std::atomic<bool>> alive_ = std::make_shared<std::atomic<bool>>(true);
  std::atomic<bool> probing_{false};

  slint::Timer sync_timer_;
  slint::Timer poll_timer_;
};

}  // namespace krabi_gui

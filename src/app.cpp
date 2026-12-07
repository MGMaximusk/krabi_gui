#include "app.hpp"

#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <thread>

#include "krabi_gui/camera.hpp"
#include "krabi_gui/geometry.hpp"
#include "krabi_gui/system.hpp"

namespace krabi_gui
{

namespace
{

using namespace std::chrono_literals;

constexpr double kPi = 3.14159265358979323846;
constexpr int kCameraPage = 3;
constexpr double kMaxCameraFps = 10.0;
constexpr const char * kDefaultCameraTopic = "/krabi_ns/krabi_cam/image_raw";
constexpr double kRobotSize = 0.11;     // m, dart of the Carte page
constexpr double kRobotArrowRadius = 0.0715;  // m, arrow in the dart of the Carte page

bool is_map_page(int page)
{
  return page == 1;  // Carte: needs the pose of the robot (TF)
}

std::string format(const char * fmt, ...) __attribute__((format(printf, 1, 2)));
std::string format(const char * fmt, ...)
{
  char buf[256];
  va_list args;
  va_start(args, fmt);
  std::vsnprintf(buf, sizeof buf, fmt, args);
  va_end(args);
  return buf;
}

slint::SharedString ss(const std::string & s)
{
  return slint::SharedString(s);
}

std::string battery_short(const char * letter, const std::optional<Battery> & b)
{
  return b ? format("%s: %.1fV", letter, b->voltage) : format("%s: —V", letter);
}

// From any thread: do the work in the UI thread, if the App still exists.
template<class F>
void post(const std::shared_ptr<std::atomic<bool>> & alive, F f)
{
  slint::invoke_from_event_loop([alive, f = std::move(f)] {
      if (alive->load()) {
        f();
      }
  });
}

}  // namespace

App::App(slint::ComponentHandle<MainWindow> window, NodeOptions options)
: window_(std::move(window)),
  options_(options),
  ros_model_(std::make_shared<slint::VectorModel<DiagItem>>()),
  services_model_(std::make_shared<slint::VectorModel<DiagItem>>())
{
  match_.color_editable = options_.publish_tirette;
  match_.color_known = options_.publish_tirette;
  recording_ = recording_flag();

  if (options_.simu) {
    robot_.power_battery = Battery{11.6, 0.78};
    robot_.elec_battery = Battery{10.4, 0.43};
  }

  pre_match_.on_restart_requested = [] {restart_krabi_color();};
  pre_match_.on_recalage_requested = [this] {
      if (node_) {
        node_->start_recalage();
      }
  };

  const auto & backend = window_->global<Backend>();
  backend.set_ros_items(ros_model_);
  backend.set_services(services_model_);
  backend.set_camera_topic(ss(kDefaultCameraTopic));

  backend.on_page_changed([this](int page) {on_page_changed(page);});
  backend.on_set_team_color([this](slint::SharedString color) {
      set_team_color(std::string(color));
  });
  // TODO: publish the start / stop of the match (KrabiGuiNode::publish_start). They did nothing
  // in the previous GUI either.
  backend.on_start_match([] {});
  backend.on_stop_match([] {});
  backend.on_start_recalage([this] {pre_match_.start_recalage();});
  backend.on_pull_tirette([this] {
      if (node_ && options_.simu) {
        node_->pull_tirette();
      }
  });
  backend.on_select_diagnostic([this](slint::SharedString name) {
      selected_diag_ = std::string(name);
      selected_dirty_ = true;
  });
  backend.set_simu(options_.simu);
  backend.on_restart([this] {pre_match_.restart();});
  backend.on_poweroff([] {poweroff();});
  backend.on_toggle_recording([this] {
      toggle_recording_flag();
      recording_ = recording_flag();
  });
  backend.on_toggle_camera([this] {
      if (node_) {
        node_->toggle_camera_topic();
      }
  });

  sync_timer_.start(slint::TimerMode::Repeated, 100ms, [this] {tick();});
  poll_timer_.start(slint::TimerMode::Repeated, 5s, [this] {poll_system();});
  slint::Timer::single_shot(100ms, [this] {poll_system();});

  sync();
}

App::~App()
{
  alive_->store(false);
}

void App::set_node(std::shared_ptr<KrabiGuiNode> node)
{
  node_ = std::move(node);
  // Apply the initial state: page 0 (Prépa) → camera and TF both inactive
  on_page_changed(window_->get_page());
}

GuiSink App::make_sink()
{
  const auto alive = alive_;
  GuiSink sink;
  sink.time_remaining = [this, alive](int s) {
      post(alive, [this, s] {match_.time_remaining = s;});
  };
  sink.score = [this, alive](int s) {
      post(alive, [this, s] {match_.score = s;});
  };
  sink.pose = [this, alive](double x, double y, double yaw) {
      post(alive, [this, x, y, yaw] {robot_.x = x; robot_.y = y; robot_.angle = yaw;});
  };
  sink.obstacle_front = [this, alive](double x, double y) {
      post(alive, [this, x, y] {robot_.obstacle_front = std::make_pair(x, y);});
  };
  sink.obstacle_behind = [this, alive](double x, double y) {
      post(alive, [this, x, y] {robot_.obstacle_behind = std::make_pair(x, y);});
  };
  sink.power_battery = [this, alive](double v, double pct) {
      post(alive, [this, v, pct] {robot_.power_battery = Battery{v, pct};});
  };
  sink.elec_battery = [this, alive](double v, double pct) {
      post(alive, [this, v, pct] {robot_.elec_battery = Battery{v, pct};});
  };
  sink.tirette_removed = [this, alive](bool removed) {
      post(alive, [this, removed] {tirette_.update_removed(removed);});
  };
  sink.diagnostics = [this, alive](const std::vector<RosStatus> & statuses) {
      post(alive, [this, statuses] {
          diagnostics_.update_from_diagnostics(statuses, PreMatch::steady_seconds());
          if (const auto goal_strat = find_goal_strat(statuses)) {
            pre_match_.on_goal_strat(*goal_strat);
          }
      });
  };
  sink.is_blue = [this, alive](bool is_blue) {
      post(alive, [this, is_blue] {match_.set_team_color(is_blue ? "blue" : "yellow");});
  };
  sink.service_answer = [this, alive](bool success, const std::string & message) {
      post(alive, [this, success, message] {pre_match_.on_answer(success, message);});
  };
  sink.image = [this, alive](sensor_msgs::msg::Image::ConstSharedPtr msg) {
      const double now = PreMatch::steady_seconds();
      if (now - last_frame_s_.load() < 1.0 / kMaxCameraFps) {
        return;
      }
      last_frame_s_.store(now);
      auto buffer = to_pixel_buffer(*msg);
      if (!buffer) {
        return;
      }
      post(alive, [this, buffer = std::move(*buffer)] {
          const auto & backend = window_->global<Backend>();
          backend.set_frame(slint::Image(buffer));
          has_frame_ = true;
      });
  };
  return sink;
}

void App::on_page_changed(int page)
{
  if (!node_) {
    return;
  }
  if (page == kCameraPage) {
    node_->enable_camera();
  } else {
    node_->disable_camera();
  }
  if (is_map_page(page)) {
    node_->enable_tf();
  } else {
    node_->disable_tf();
  }
}

void App::set_team_color(const std::string & color)
{
  if (!match_.color_editable) {
    return;
  }
  if (match_.set_team_color(color) && node_) {
    node_->publish_team(color == "blue");
  }
}

DiagItem App::to_diag_item(const RosItem & i)
{
  DiagItem d;
  d.name = ss(i.name);
  d.ok = i.ok;
  d.warning = i.warning;
  d.level = i.level;
  d.message = ss(i.message);
  d.details = ss(i.details);
  return d;
}

void App::sync_selected_diagnostic()
{
  const auto & b = window_->global<Backend>();
  b.set_has_selection(!selected_diag_.empty());
  DiagItem selected;
  selected.name = ss(selected_diag_);
  selected.level = 3;
  selected.message = ss("Plus de nouvelles de ce diagnostic");
  for (const auto & i : diagnostics_.ros_items()) {
    if (i.name == selected_diag_) {
      selected = to_diag_item(i);
    }
  }
  b.set_selected_diag(selected);
}

void App::poll_system()
{
  diagnostics_.check_ros_silence(PreMatch::steady_seconds());

  if (probing_.exchange(true)) {
    return;
  }
  std::thread([this, alive = alive_] {
      const SystemProbe probe = probe_system();
      post(alive, [this, probe] {
          diagnostics_.set_system(probe);
          probing_ = false;
      });
  }).detach();
}

void App::tick()
{
  pre_match_.refresh();
  sync();
}

void App::sync()
{
  const auto & b = window_->global<Backend>();

  // ── Match ────────────────────────────────────────────────────────────────
  b.set_team_color(ss(match_.team_color));
  b.set_team_color_known(match_.color_known);
  b.set_team_color_editable(match_.color_editable);
  b.set_score(match_.score);
  b.set_time_remaining(match_.time_remaining);
  b.set_strategy_step(ss(match_.strategy_step));

  // ── Robot ────────────────────────────────────────────────────────────────
  b.set_robot_x(static_cast<float>(robot_.x));
  b.set_robot_y(static_cast<float>(robot_.y));
  b.set_robot_angle(static_cast<float>(robot_.angle));
  b.set_robot_x_text(ss(format("%.3f m", robot_.x)));
  b.set_robot_y_text(ss(format("%.3f m", robot_.y)));
  b.set_robot_angle_text(ss(format("%.1f°", robot_.angle * 180.0 / kPi)));
  b.set_robot_path(ss(robot_shape_path(robot_.x, robot_.y, robot_.angle, kRobotSize)));
  b.set_robot_arrow_path(
    ss(arrow_path(robot_.x, robot_.y, robot_.angle, kRobotArrowRadius)));

  b.set_obstacle_front_visible(robot_.obstacle_front.has_value());
  if (robot_.obstacle_front) {
    b.set_obstacle_front_x(static_cast<float>(robot_.obstacle_front->first));
    b.set_obstacle_front_y(static_cast<float>(robot_.obstacle_front->second));
  }
  b.set_obstacle_behind_visible(robot_.obstacle_behind.has_value());
  if (robot_.obstacle_behind) {
    b.set_obstacle_behind_x(static_cast<float>(robot_.obstacle_behind->first));
    b.set_obstacle_behind_y(static_cast<float>(robot_.obstacle_behind->second));
  }

  // ── Batteries ────────────────────────────────────────────────────────────
  b.set_power_short_text(ss(battery_short("P", robot_.power_battery)));
  b.set_power_ok(robot_.power_battery && robot_.power_battery->ok());
  b.set_elec_short_text(ss(battery_short("E", robot_.elec_battery)));
  b.set_elec_ok(robot_.elec_battery && robot_.elec_battery->ok());

  // ── Tirette ──────────────────────────────────────────────────────────────
  b.set_tirette_known(tirette_.known);
  b.set_tirette_inserted(tirette_.inserted);

  // ── Pre-match ────────────────────────────────────────────────────────────
  b.set_banner_text(ss(pre_match_.banner().text));
  b.set_banner_kind(ss(pre_match_.banner().kind));
  b.set_can_recalage(pre_match_.can_recalage());
  b.set_can_restart(pre_match_.can_restart());
  b.set_restarting(pre_match_.restarting());
  b.set_message(ss(pre_match_.message()));

  // ── Diagnostics ──────────────────────────────────────────────────────────
  const bool ros_dirty = diagnostics_.take_ros_dirty();
  if (ros_dirty) {
    std::vector<DiagItem> items;
    for (const auto & i : diagnostics_.ros_items()) {
      items.push_back(to_diag_item(i));
    }
    ros_model_->set_vector(std::move(items));
  }
  if (ros_dirty || selected_dirty_) {
    selected_dirty_ = false;
    sync_selected_diagnostic();
  }
  if (diagnostics_.take_services_dirty()) {
    std::vector<DiagItem> items;
    for (const auto & s : diagnostics_.system().services) {
      DiagItem d;
      d.name = ss(s.name);
      d.ok = s.ok;
      d.warning = s.warning;
      d.message = ss(s.state);
      items.push_back(d);
    }
    services_model_->set_vector(std::move(items));
  }
  b.set_can_bus(diagnostics_.system().can_bus);
  b.set_wifi(diagnostics_.system().wifi);
  b.set_wifi_ip(ss(diagnostics_.system().wifi_ip));
  b.set_recording(recording_);

  // ── Camera ───────────────────────────────────────────────────────────────
  b.set_has_frame(has_frame_);
  b.set_camera_topic(ss(node_ ? node_->camera_topic() : std::string(kDefaultCameraTopic)));
  b.set_debug_camera(node_ && node_->debug_camera());
}

}  // namespace krabi_gui

// Live system checks (CAN, WiFi, systemd services) and the few commands the GUI can launch.
// No Slint, no ROS.
#pragma once

#include <optional>
#include <string>
#include <vector>

namespace krabi_gui
{

/// Run a command (no shell), return its stdout, or nothing if it failed or lasted too long.
std::optional<std::string> run_command(const std::vector<std::string> & argv, int timeout_ms = 2000);

/// Start a command (no shell) and forget it.
void spawn_detached(const std::vector<std::string> & argv);

struct ServiceState
{
  std::string name;   // without ".service"
  std::string state;  // systemctl is-active
  bool ok = false;
  bool warning = false;

  bool operator==(const ServiceState & other) const = default;
};

struct SystemProbe
{
  bool can_bus = false;
  bool wifi = false;
  std::string wifi_ip;
  std::vector<ServiceState> services;
};

/// Blocking (a few seconds at worst): call it from a worker thread.
SystemProbe probe_system();

bool recording_flag();
/// Create or remove the file that tells the robot to record its bag.
void toggle_recording_flag();

void poweroff();
void restart_krabi_color();

}  // namespace krabi_gui

#include "krabi_gui/system.hpp"

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <regex>
#include <thread>
#include <tuple>

extern char ** environ;

namespace krabi_gui
{

namespace
{

constexpr std::array<const char *, 3> kServices = {
  "krabi_color.service", "krabi_lidar.service", "krabi.service"};
constexpr const char * kRecordFlag = "/var/log/krabi/do_record";

// Returns the pid, or -1. out_fd (if not null) receives the read end of a pipe on stdout.
pid_t spawn(const std::vector<std::string> & argv, int * out_fd)
{
  std::vector<char *> args;
  for (const auto & a : argv) {
    args.push_back(const_cast<char *>(a.c_str()));
  }
  args.push_back(nullptr);

  int fds[2] = {-1, -1};
  if (out_fd != nullptr && pipe2(fds, O_CLOEXEC) != 0) {
    return -1;
  }

  posix_spawn_file_actions_t actions;
  posix_spawn_file_actions_init(&actions);
  if (out_fd != nullptr) {
    posix_spawn_file_actions_adddup2(&actions, fds[1], STDOUT_FILENO);
  } else {
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
  }
  posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);

  pid_t pid = -1;
  const int rc = posix_spawnp(&pid, args[0], &actions, nullptr, args.data(), environ);
  posix_spawn_file_actions_destroy(&actions);

  if (out_fd != nullptr) {
    close(fds[1]);
    if (rc != 0) {
      close(fds[0]);
    } else {
      *out_fd = fds[0];
    }
  }
  return rc == 0 ? pid : -1;
}

std::string get_iface_ip(const std::string & iface)
{
  const auto out = run_command({"ip", "-4", "addr", "show", iface});
  if (!out) {
    return "";
  }
  static const std::regex re(R"(inet (\d+\.\d+\.\d+\.\d+))");
  std::smatch m;
  return std::regex_search(*out, m, re) ? m[1].str() : "";
}

bool probe_can()
{
  // True if at least one CAN interface is UP and ERROR-ACTIVE
  const auto out = run_command({"ip", "-details", "link", "show", "type", "can"});
  return out && out->find("UP") != std::string::npos &&
         out->find("ERROR-ACTIVE") != std::string::npos;
}

std::pair<bool, std::string> probe_wifi()
{
  namespace fs = std::filesystem;
  std::error_code ec;
  for (const auto & entry : fs::directory_iterator("/sys/class/net", ec)) {
    const auto & dir = entry.path();
    if (!fs::is_directory(dir / "wireless", ec)) {
      continue;
    }
    std::ifstream f(dir / "operstate");
    std::string state;
    if (f >> state && state == "up") {
      return {true, get_iface_ip(dir.filename().string())};
    }
  }
  return {false, ""};
}

std::vector<ServiceState> probe_services()
{
  std::vector<ServiceState> items;
  for (const std::string svc : kServices) {
    std::string state = "unknown";
    if (const auto out = run_command({"systemctl", "is-active", "--", svc})) {
      state = *out;
      while (!state.empty() && (state.back() == '\n' || state.back() == ' ')) {
        state.pop_back();
      }
    }
    ServiceState item;
    item.name = svc.substr(0, svc.size() - std::string(".service").size());
    item.state = state;
    item.ok = state == "active";
    item.warning = state == "activating" || state == "deactivating" || state == "reloading";
    items.push_back(item);
  }
  return items;
}

}  // namespace

std::optional<std::string> run_command(const std::vector<std::string> & argv, int timeout_ms)
{
  int fd = -1;
  const pid_t pid = spawn(argv, &fd);
  if (pid < 0) {
    return std::nullopt;
  }

  std::string out;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);
  bool timed_out = false;
  for (;;) {
    const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
      deadline - std::chrono::steady_clock::now()).count();
    if (left <= 0) {
      timed_out = true;
      break;
    }
    pollfd p{fd, POLLIN, 0};
    const int r = poll(&p, 1, static_cast<int>(left));
    if (r < 0 && errno == EINTR) {
      continue;
    }
    if (r <= 0) {
      timed_out = r == 0;
      break;
    }
    char buf[4096];
    const ssize_t n = read(fd, buf, sizeof buf);
    if (n <= 0) {
      break;  // EOF
    }
    out.append(buf, static_cast<size_t>(n));
  }
  close(fd);

  if (timed_out) {
    kill(pid, SIGKILL);
  }
  int status = 0;
  while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
  }
  if (timed_out || !WIFEXITED(status)) {
    return std::nullopt;
  }
  // Like Python's subprocess.run without check=True: a non-zero exit still gives its output
  // (systemctl is-active prints "inactive" and exits 3).
  return out;
}

void spawn_detached(const std::vector<std::string> & argv)
{
  const pid_t pid = spawn(argv, nullptr);
  if (pid < 0) {
    return;
  }
  // Reap it, without blocking the UI
  std::thread([pid] {
      int status = 0;
      while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
      }
  }).detach();
}

SystemProbe probe_system()
{
  SystemProbe probe;
  probe.can_bus = probe_can();
  std::tie(probe.wifi, probe.wifi_ip) = probe_wifi();
  probe.services = probe_services();
  return probe;
}

bool recording_flag()
{
  std::error_code ec;
  return std::filesystem::exists(kRecordFlag, ec);
}

void toggle_recording_flag()
{
  std::error_code ec;
  if (recording_flag()) {
    std::filesystem::remove(kRecordFlag, ec);
  } else {
    std::ofstream(kRecordFlag).close();
  }
}

void poweroff()
{
  spawn_detached({"sudo", "poweroff"});
}

void restart_krabi_color()
{
  spawn_detached({"sudo", "systemctl", "restart", "krabi_color.service"});
}

}  // namespace krabi_gui

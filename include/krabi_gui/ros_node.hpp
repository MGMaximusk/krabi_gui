// The single ROS 2 node of the GUI. It knows nothing about Slint: everything it learns goes
// through a GuiSink, whose functions are called from the ROS thread.
#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "geometry_msgs/msg/pose_stamped.hpp"
#include "rclcpp/rclcpp.hpp"
#include "sensor_msgs/msg/image.hpp"
#include "std_msgs/msg/bool.hpp"
#include "std_srvs/srv/trigger.hpp"
#include "tf2_ros/buffer.h"
#include "tf2_ros/transform_listener.h"

#include "krabi_gui/diagnostics.hpp"

namespace krabi_gui
{

struct GuiSink
{
  std::function<void(int)> time_remaining;
  std::function<void(int)> score;
  std::function<void(double, double, double)> pose;  // x, y, yaw, in the map frame
  std::function<void(double, double)> obstacle_front;
  std::function<void(double, double)> obstacle_behind;
  std::function<void(double, double)> power_battery;  // voltage, percentage (0..1)
  std::function<void(double, double)> elec_battery;
  std::function<void(bool)> tirette_removed;
  std::function<void(const std::vector<RosStatus> &)> diagnostics;
  std::function<void(bool)> is_blue;
  // Answer of a service (start_recalage, pull_tirette): success, message
  std::function<void(bool, const std::string &)> service_answer;
  std::function<void(sensor_msgs::msg::Image::ConstSharedPtr)> image;
};

struct NodeOptions
{
  bool publish_tirette = false;  // the GUI is the authority for the team colour
  bool simu = false;
};

class KrabiGuiNode : public rclcpp::Node
{
public:
  KrabiGuiNode(GuiSink sink, NodeOptions options);

  // Page-aware subscription management (called from the UI thread)
  void enable_camera();
  void disable_camera();
  void toggle_camera_topic();
  const std::string & camera_topic() const {return cam_topic_;}
  bool debug_camera() const {return debug_camera_;}
  void enable_tf();
  void disable_tf();

  // Publishers and services (called from the UI thread)
  void publish_team(bool is_blue);
  void start_recalage();
  void pull_tirette();  // simulation only
  void publish_start();

private:
  void on_tf_timer();
  void subscribe_camera();
  void call_trigger(
    const rclcpp::Client<std_srvs::srv::Trigger>::SharedPtr & client, const std::string & what);

  GuiSink sink_;
  NodeOptions options_;

  std::shared_ptr<tf2_ros::Buffer> tf_buffer_;
  std::unique_ptr<tf2_ros::TransformListener> tf_listener_;  // created lazily in enable_tf()
  std::atomic<bool> tf_active_{false};
  std::mutex tf_mutex_;  // the listener is created in the UI thread, used by the timer

  std::optional<geometry_msgs::msg::PoseStamped> obstacle_front_;
  std::optional<geometry_msgs::msg::PoseStamped> obstacle_behind_;

  std::string main_cam_topic_;
  std::string cam_topic_;
  bool debug_camera_ = false;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr cam_sub_;

  rclcpp::TimerBase::SharedPtr tf_timer_;
  std::vector<rclcpp::SubscriptionBase::SharedPtr> subs_;
  rclcpp::Publisher<std_msgs::msg::Bool>::SharedPtr team_pub_;
  rclcpp::Publisher<std_msgs::msg::Bool>::SharedPtr start_pub_;
  rclcpp::Client<std_srvs::srv::Trigger>::SharedPtr recalage_client_;
  rclcpp::Client<std_srvs::srv::Trigger>::SharedPtr pull_tirette_client_;
};

}  // namespace krabi_gui

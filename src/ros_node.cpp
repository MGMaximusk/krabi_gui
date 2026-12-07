#include "krabi_gui/ros_node.hpp"

#include <chrono>
#include <cmath>
#include <mutex>

#include "builtin_interfaces/msg/duration.hpp"
#include "diagnostic_msgs/msg/diagnostic_array.hpp"
#include "krabi_msgs/msg/actuators2025.hpp"
#include "sensor_msgs/msg/battery_state.hpp"
#include "tf2_geometry_msgs/tf2_geometry_msgs.hpp"

namespace krabi_gui
{

namespace
{

using namespace std::chrono_literals;

const char * const kDebugCamTopic = "/krabi_ns/debug_image";

double yaw_of(const geometry_msgs::msg::Quaternion & q)
{
  return std::atan2(2.0 * (q.w * q.z + q.x * q.y), 1.0 - 2.0 * (q.y * q.y + q.z * q.z));
}

// In simulation the TF carry the simulated time, which restarts at 0 with the simulator. With
// the wall clock, the TF buffer keeps the poses of the previous run and refuses the new ones
// (TF_OLD_DATA): the robot would not move any more until the new run reaches the old time. With
// the sim time, the buffer sees the clock jump back and clears itself.
rclcpp::NodeOptions node_options(const NodeOptions & options)
{
  rclcpp::NodeOptions node_options;
  if (options.simu) {
    node_options.append_parameter_override("use_sim_time", true);
  }
  return node_options;
}

}  // namespace

KrabiGuiNode::KrabiGuiNode(GuiSink sink, NodeOptions options)
: rclcpp::Node("krabi_gui_node", node_options(options)), sink_(std::move(sink)), options_(options)
{
  tf_buffer_ = std::make_shared<tf2_ros::Buffer>(get_clock());
  tf_timer_ = create_wall_timer(300ms, [this] {on_tf_timer();});  // 3.3 Hz

  main_cam_topic_ = options_.simu ? "/krabi_ns/krabi_cam_simu/image_raw" :
    "/krabi_ns/krabi_cam/image_raw";
  cam_topic_ = main_cam_topic_;  // the subscription itself is created lazily by enable_camera()

  // Published by main_strategy at the root (not in krabi_ns)
  subs_.push_back(
    create_subscription<builtin_interfaces::msg::Duration>(
      "/remaining_time", 10, [this](builtin_interfaces::msg::Duration::ConstSharedPtr msg) {
        sink_.time_remaining(msg->sec);
      }));

  subs_.push_back(
    create_subscription<krabi_msgs::msg::Actuators2025>(
      "/krabi_ns/actuators2026", 10,
      [this](krabi_msgs::msg::Actuators2025::ConstSharedPtr msg) {sink_.score(msg->score);}));

  subs_.push_back(
    create_subscription<geometry_msgs::msg::PoseStamped>(
      "/krabi_ns/obstacle_pose_stamped", 10,
      [this](geometry_msgs::msg::PoseStamped::ConstSharedPtr msg) {obstacle_front_ = *msg;}));
  subs_.push_back(
    create_subscription<geometry_msgs::msg::PoseStamped>(
      "/krabi_ns/obstacle_behind_pose_stamped", 10,
      [this](geometry_msgs::msg::PoseStamped::ConstSharedPtr msg) {obstacle_behind_ = *msg;}));

  if (!options_.simu) {  // in simulation, the GUI shows fixed values
    subs_.push_back(
      create_subscription<sensor_msgs::msg::BatteryState>(
        "/krabi_ns/power_battery", 10,
        [this](sensor_msgs::msg::BatteryState::ConstSharedPtr msg) {
          sink_.power_battery(msg->voltage, msg->percentage);
        }));
    subs_.push_back(
      create_subscription<sensor_msgs::msg::BatteryState>(
        "/krabi_ns/elec_battery", 10,
        [this](sensor_msgs::msg::BatteryState::ConstSharedPtr msg) {
          sink_.elec_battery(msg->voltage, msg->percentage);
        }));
  }

  subs_.push_back(
    create_subscription<std_msgs::msg::Bool>(
      "/krabi_ns/tirette", 10,
      [this](std_msgs::msg::Bool::ConstSharedPtr msg) {sink_.tirette_removed(msg->data);}));

  subs_.push_back(
    create_subscription<diagnostic_msgs::msg::DiagnosticArray>(
      "/diagnostics", 10, [this](diagnostic_msgs::msg::DiagnosticArray::ConstSharedPtr msg) {
        std::vector<RosStatus> statuses;
        statuses.reserve(msg->status.size());
        for (const auto & s : msg->status) {
          RosStatus status{s.name, s.level, s.message, {}};
          for (const auto & kv : s.values) {
            status.values.emplace_back(kv.key, kv.value);
          }
          statuses.push_back(std::move(status));
        }
        sink_.diagnostics(statuses);
      }));

  // Team colour: publish when the GUI is the authority, subscribe otherwise
  if (options_.publish_tirette) {
    team_pub_ = create_publisher<std_msgs::msg::Bool>("/krabi_ns/is_blue", 1);
  } else {
    subs_.push_back(
      create_subscription<std_msgs::msg::Bool>(
        "/krabi_ns/is_blue", 1,
        [this](std_msgs::msg::Bool::ConstSharedPtr msg) {sink_.is_blue(msg->data);}));
  }

  recalage_client_ = create_client<std_srvs::srv::Trigger>("/krabi_ns/start_recalage");
  if (options_.simu) {  // the simulated tirette (krabi_bringup, tirette.py, hold_tirette:=True)
    pull_tirette_client_ = create_client<std_srvs::srv::Trigger>("/krabi_ns/pull_tirette");
  }

  start_pub_ = create_publisher<std_msgs::msg::Bool>("/krabi_ns/match_start", 1);
}

// ----------------------------------------------------------------------------
// Page-aware subscription management (UI thread)
// ----------------------------------------------------------------------------

void KrabiGuiNode::subscribe_camera()
{
  cam_sub_ = create_subscription<sensor_msgs::msg::Image>(
    cam_topic_, rclcpp::SensorDataQoS().keep_last(1),
    [this](sensor_msgs::msg::Image::ConstSharedPtr msg) {sink_.image(std::move(msg));});
}

void KrabiGuiNode::enable_camera()
{
  if (!cam_sub_) {
    subscribe_camera();
  }
}

void KrabiGuiNode::disable_camera()
{
  cam_sub_.reset();
}

void KrabiGuiNode::toggle_camera_topic()
{
  debug_camera_ = !debug_camera_;
  cam_topic_ = debug_camera_ ? kDebugCamTopic : main_cam_topic_;
  if (cam_sub_) {
    subscribe_camera();
  }
}

void KrabiGuiNode::enable_tf()
{
  std::lock_guard<std::mutex> lock(tf_mutex_);
  if (!tf_active_) {
    // spin_thread = false: the subscriptions are served by our executor
    tf_listener_ = std::make_unique<tf2_ros::TransformListener>(
      *tf_buffer_, shared_from_this(), false);
    tf_active_ = true;
  }
}

void KrabiGuiNode::disable_tf()
{
  std::lock_guard<std::mutex> lock(tf_mutex_);
  tf_active_ = false;
  tf_listener_.reset();
}

// ----------------------------------------------------------------------------
// ROS thread
// ----------------------------------------------------------------------------

void KrabiGuiNode::on_tf_timer()
{
  if (!tf_active_) {
    return;
  }
  std::lock_guard<std::mutex> lock(tf_mutex_);
  if (!tf_active_) {
    return;
  }
  try {
    const auto tf = tf_buffer_->lookupTransform("map", "base_link", tf2::TimePointZero);
    sink_.pose(
      tf.transform.translation.x, tf.transform.translation.y, yaw_of(tf.transform.rotation));

    if (obstacle_front_) {
      const auto p = tf_buffer_->transform(*obstacle_front_, "map", tf2::durationFromSec(0.0));
      sink_.obstacle_front(p.pose.position.x, p.pose.position.y);
    }
    if (obstacle_behind_) {
      const auto p = tf_buffer_->transform(*obstacle_behind_, "map", tf2::durationFromSec(0.0));
      sink_.obstacle_behind(p.pose.position.x, p.pose.position.y);
    }
  } catch (const tf2::TransformException &) {
    // TF not yet available: keep the last known pose
  }
}

// ----------------------------------------------------------------------------
// Publishers and services (UI thread)
// ----------------------------------------------------------------------------

void KrabiGuiNode::publish_team(bool is_blue)
{
  if (team_pub_) {
    std_msgs::msg::Bool m;
    m.data = is_blue;
    team_pub_->publish(m);
  }
}

void KrabiGuiNode::call_trigger(
  const rclcpp::Client<std_srvs::srv::Trigger>::SharedPtr & client, const std::string & what)
{
  if (!client || !client->service_is_ready()) {
    sink_.service_answer(false, what + " ne répond pas");
    return;
  }
  client->async_send_request(
    std::make_shared<std_srvs::srv::Trigger::Request>(),
    [this](rclcpp::Client<std_srvs::srv::Trigger>::SharedFuture future) {
      try {
        const auto response = future.get();
        sink_.service_answer(response->success, response->message);
      } catch (const std::exception & e) {
        sink_.service_answer(false, e.what());
      }
    });
}

void KrabiGuiNode::start_recalage()
{
  call_trigger(recalage_client_, "le robot");
}

void KrabiGuiNode::pull_tirette()
{
  call_trigger(pull_tirette_client_, "la tirette simulée");
}

void KrabiGuiNode::publish_start()
{
  std_msgs::msg::Bool m;
  m.data = true;
  start_pub_->publish(m);
}

}  // namespace krabi_gui

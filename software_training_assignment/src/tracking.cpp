#include <chrono>
#include <functional>
#include <memory>
#include <optional>

#include "geometry_msgs/msg/twist.hpp"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_action/rclcpp_action.hpp"
#include "rclcpp_components/register_node_macro.hpp"
#include "turtlesim/msg/pose.hpp"
#include "turtlesim/srv/teleport_absolute.hpp"

#include "software_training_assignment/action/waypoint.hpp"
#include "software_training_assignment/motion.hpp"
#include "software_training_assignment/msg/distance.hpp"
#include "software_training_assignment/srv/reset.hpp"

namespace software_training_assignment
{
using namespace std::chrono_literals;
using Pose = turtlesim::msg::Pose;
using Twist = geometry_msgs::msg::Twist;
using Teleport = turtlesim::srv::TeleportAbsolute;

// Each component keeps its callbacks in its default mutually exclusive group.
class ResetMovingTurtle : public rclcpp::Node
{
public:
  explicit ResetMovingTurtle(const rclcpp::NodeOptions & options)
  : Node("reset_moving_turtle", options)
  {
    pose_sub_ = create_subscription<Pose>("/moving_turtle/pose", 10,
      [this](Pose::SharedPtr pose) {
        if (!initial_pose_) {
          initial_pose_ = *pose;
        }
      });
    teleport_client_ = create_client<Teleport>("/moving_turtle/teleport_absolute");
    reset_service_ = create_service<srv::Reset>("/reset_moving_turtle",
      [this](std::shared_ptr<rmw_request_id_t> header, srv::Reset::Request::SharedPtr) {
        handle_reset(header);
      });
  }

private:
  void reply(const std::shared_ptr<rmw_request_id_t> & header, bool success)
  {
    srv::Reset::Response response;
    response.success = success;
    reset_service_->send_response(*header, response);
  }

  void handle_reset(const std::shared_ptr<rmw_request_id_t> & header)
  {
    if (!initial_pose_ || pending_ || !teleport_client_->service_is_ready()) {
      reply(header, false);
      return;
    }

    auto req = std::make_shared<Teleport::Request>();
    req->x = initial_pose_->x;
    req->y = initial_pose_->y;
    req->theta = initial_pose_->theta;
    pending_ = header;
    // Defer the service reply so the executor can dispatch the teleport response.
    const auto request_id = teleport_client_->async_send_request(
      req, [this, header](rclcpp::Client<Teleport>::SharedFuture future) {
        if (pending_ != header) {
          return;
        }
        timeout_->cancel();
        pending_.reset();
        bool success = false;
        try {
          success = future.get() != nullptr;
        } catch (const std::exception & e) {
          RCLCPP_ERROR(get_logger(), "Teleport failed: %s", e.what());
        }
        reply(header, success);
      }).request_id;
    timeout_ = create_wall_timer(2s, [this, header, request_id] {
      if (pending_ == header) {
        timeout_->cancel();
        teleport_client_->remove_pending_request(request_id);
        pending_.reset();
        reply(header, false);
      }
    });
  }

  std::optional<Pose> initial_pose_;
  std::shared_ptr<rmw_request_id_t> pending_;
  rclcpp::Subscription<Pose>::SharedPtr pose_sub_;
  rclcpp::Client<Teleport>::SharedPtr teleport_client_;
  rclcpp::Service<srv::Reset>::SharedPtr reset_service_;
  rclcpp::TimerBase::SharedPtr timeout_;
};

class DistancePublisher : public rclcpp::Node
{
public:
  explicit DistancePublisher(const rclcpp::NodeOptions & options)
  : Node("distance_publisher", options)
  {
    pub_ = create_publisher<msg::Distance>("/turtle_distance", 10);
    stationary_sub_ = create_subscription<Pose>("/stationary_turtle/pose", 10,
      [this](Pose::SharedPtr pose) { stationary_pose_ = pose; });
    moving_sub_ = create_subscription<Pose>("/moving_turtle/pose", 10,
      [this](Pose::SharedPtr pose) { moving_pose_ = pose; });
    timer_ = create_wall_timer(50ms, [this] { publish_distance(); });
  }

private:
  void publish_distance()
  {
    if (!stationary_pose_ || !moving_pose_) {
      return;
    }
    const auto delta = calculate_distance(
      stationary_pose_->x, stationary_pose_->y, moving_pose_->x, moving_pose_->y);
    msg::Distance out;
    out.x_distance = delta.x_distance;
    out.y_distance = delta.y_distance;
    out.distance = delta.distance;
    pub_->publish(out);
  }

  Pose::SharedPtr stationary_pose_;
  Pose::SharedPtr moving_pose_;
  rclcpp::Subscription<Pose>::SharedPtr stationary_sub_;
  rclcpp::Subscription<Pose>::SharedPtr moving_sub_;
  rclcpp::Publisher<msg::Distance>::SharedPtr pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

class WaypointServer : public rclcpp::Node
{
  using Waypoint = action::Waypoint;
  using GoalHandle = rclcpp_action::ServerGoalHandle<Waypoint>;
  using Clock = std::chrono::steady_clock;

public:
  explicit WaypointServer(const rclcpp::NodeOptions & options)
  : Node("waypoint_server", options)
  {
    cmd_pub_ = create_publisher<Twist>("/moving_turtle/cmd_vel", 10);
    pose_sub_ = create_subscription<Pose>("/moving_turtle/pose", 10,
      [this](Pose::SharedPtr pose) {
        current_pose_ = pose;
        last_pose_ = Clock::now();
      });
    action_server_ = rclcpp_action::create_server<Waypoint>(
      this, "waypoint",
      [this](const rclcpp_action::GoalUUID &, std::shared_ptr<const Waypoint::Goal> goal) {
        if (active_ || !pose_fresh() || !reachable(goal->x, goal->y)) {
          return rclcpp_action::GoalResponse::REJECT;
        }
        return rclcpp_action::GoalResponse::ACCEPT_AND_EXECUTE;
      },
      [](std::shared_ptr<GoalHandle>) { return rclcpp_action::CancelResponse::ACCEPT; },
      [this](std::shared_ptr<GoalHandle> handle) {
        active_ = handle;
        start_time_ = Clock::now();
        aligned_ = false;
        timer_->reset();
      });
    timer_ = create_wall_timer(20ms, [this] { execute(); });
    timer_->cancel();
  }

private:
  bool pose_fresh() const
  {
    return current_pose_ && Clock::now() - last_pose_ < 1s;
  }

  void finish(bool reached)
  {
    timer_->cancel();
    cmd_pub_->publish(Twist{});
    auto result = std::make_shared<Waypoint::Result>();
    result->duration = std::chrono::duration_cast<std::chrono::nanoseconds>(
      Clock::now() - start_time_).count();
    if (active_->is_canceling()) {
      active_->canceled(result);
    } else if (reached) {
      active_->succeed(result);
    } else {
      active_->abort(result);
    }
    active_.reset();
  }

  void execute()
  {
    if (active_->is_canceling() || !pose_fresh()) {
      finish(false);
      return;
    }
    const auto goal = active_->get_goal();
    const auto cmd = steer(goal->x - current_pose_->x, goal->y - current_pose_->y,
      current_pose_->theta, aligned_);
    auto feedback = std::make_shared<Waypoint::Feedback>();
    feedback->distance = static_cast<float>(cmd.distance);
    active_->publish_feedback(feedback);
    if (cmd.arrived) {
      finish(true);
      return;
    }
    Twist velocity;
    velocity.linear.x = cmd.linear;
    velocity.angular.z = cmd.angular;
    cmd_pub_->publish(velocity);
  }

  bool aligned_{false};
  Clock::time_point start_time_;
  Clock::time_point last_pose_;
  Pose::SharedPtr current_pose_;
  std::shared_ptr<GoalHandle> active_;
  rclcpp::Publisher<Twist>::SharedPtr cmd_pub_;
  rclcpp::Subscription<Pose>::SharedPtr pose_sub_;
  rclcpp_action::Server<Waypoint>::SharedPtr action_server_;
  rclcpp::TimerBase::SharedPtr timer_;
};
}  // namespace software_training_assignment

RCLCPP_COMPONENTS_REGISTER_NODE(software_training_assignment::ResetMovingTurtle)
RCLCPP_COMPONENTS_REGISTER_NODE(software_training_assignment::DistancePublisher)
RCLCPP_COMPONENTS_REGISTER_NODE(software_training_assignment::WaypointServer)

#include "software_training_assignment/components.hpp"

#include "geometry_msgs/msg/twist.hpp"
#include "rclcpp_components/register_node_macro.hpp"
#include "turtlesim/srv/spawn.hpp"

namespace software_training_assignment
{
using namespace std::chrono_literals;

class CircleTurtle : public rclcpp::Node
{
public:
  explicit CircleTurtle(const rclcpp::NodeOptions & options)
  : Node("circle_turtle", options)
  {
    const auto linear_speed = declare_parameter<double>("linear_speed", 2.0);
    const auto angular_speed = declare_parameter<double>("angular_speed", 1.0);
    cmd_pub_ = create_publisher<geometry_msgs::msg::Twist>("/turtle1/cmd_vel", 10);
    timer_ = create_wall_timer(20ms, [this, linear_speed, angular_speed] {
      geometry_msgs::msg::Twist msg;
      msg.linear.x = linear_speed;
      msg.angular.z = angular_speed;
      cmd_pub_->publish(msg);
    });
  }

private:
  rclcpp::Publisher<geometry_msgs::msg::Twist>::SharedPtr cmd_pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

class SpawnTurtles : public rclcpp::Node
{
public:
  explicit SpawnTurtles(const rclcpp::NodeOptions & options)
  : Node("spawn_turtles", options)
  {
    spawn_client_ = create_client<turtlesim::srv::Spawn>("/spawn");
    timer_ = create_wall_timer(200ms, [this] {
      if (!spawn_client_->service_is_ready()) {
        return;
      }
      timer_->cancel();
      spawn_one("turtle1", 5.5f, 5.5f, 0.0f);
      spawn_one("stationary_turtle", 5.0f, 5.0f, 0.0f);
      spawn_one("moving_turtle", 25.0f, 10.0f, 0.0f);
    });
  }

private:
  void spawn_one(const std::string & name, float x, float y, float theta)
  {
    auto req = std::make_shared<turtlesim::srv::Spawn::Request>();
    req->name = name;
    req->x = x;
    req->y = y;
    req->theta = theta;
    spawn_client_->async_send_request(
      req, [this, name, x, y](rclcpp::Client<turtlesim::srv::Spawn>::SharedFuture future) {
        try {
          if (future.get()->name != name) {
            RCLCPP_ERROR(get_logger(), "Spawn request failed for '%s'", name.c_str());
            return;
          }
          RCLCPP_INFO(get_logger(), "Spawned '%s' (requested %.2f, %.2f)", name.c_str(), x, y);
        } catch (const std::exception & e) {
          RCLCPP_ERROR(get_logger(), "Failed to spawn '%s': %s", name.c_str(), e.what());
        }
      });
  }

  rclcpp::Client<turtlesim::srv::Spawn>::SharedPtr spawn_client_;
  rclcpp::TimerBase::SharedPtr timer_;
};
}  // namespace software_training_assignment

RCLCPP_COMPONENTS_REGISTER_NODE(software_training_assignment::ClearTurtles)
RCLCPP_COMPONENTS_REGISTER_NODE(software_training_assignment::CircleTurtle)
RCLCPP_COMPONENTS_REGISTER_NODE(software_training_assignment::SpawnTurtles)

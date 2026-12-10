#pragma once

#include <algorithm>
#include <chrono>
#include <memory>
#include <set>
#include <string>

#include "rclcpp/rclcpp.hpp"
#include "turtlesim/srv/kill.hpp"

namespace software_training_assignment
{
class ClearTurtles : public rclcpp::Node
{
public:
  explicit ClearTurtles(const rclcpp::NodeOptions & options)
  : Node("clear_turtles", options)
  {
    kill_client_ = create_client<turtlesim::srv::Kill>("/kill");
    timer_ = create_wall_timer(std::chrono::milliseconds(200), [this] { try_clear(); });
  }

  bool done() const { return timer_->is_canceled(); }

private:
  std::set<std::string> discover_turtles() const
  {
    std::set<std::string> names;
    for (const auto & [topic, types] : get_topic_names_and_types()) {
      if (topic.size() <= 6 || topic.front() != '/' || topic.rfind("/pose") != topic.size() - 5 ||
        std::find(types.begin(), types.end(), "turtlesim/msg/Pose") == types.end())
      {
        continue;
      }
      if (count_publishers(topic) > 0) {
        names.insert(topic.substr(1, topic.size() - 6));
      }
    }
    return names;
  }

  void try_clear()
  {
    if (!kill_client_->service_is_ready()) {
      empty_scans_ = 0;
      return;
    }
    const auto targets = discover_turtles();
    if (targets.empty() && pending_.empty()) {
      // Allow time for graph discovery and removal of stale publishers.
      if (++empty_scans_ >= 3) {
        RCLCPP_INFO(get_logger(), "No turtles remain");
        timer_->cancel();
      }
      return;
    }
    empty_scans_ = 0;
    for (const auto & name : targets) {
      if (!pending_.insert(name).second) {
        continue;
      }
      auto req = std::make_shared<turtlesim::srv::Kill::Request>();
      req->name = name;
      kill_client_->async_send_request(
        req, [this, name](rclcpp::Client<turtlesim::srv::Kill>::SharedFuture future) {
          pending_.erase(name);
          try {
            (void)future.get();
          } catch (const std::exception & e) {
            RCLCPP_WARN(get_logger(), "Kill failed for '%s': %s", name.c_str(), e.what());
          }
        });
    }
  }

  int empty_scans_{0};
  std::set<std::string> pending_;
  rclcpp::Client<turtlesim::srv::Kill>::SharedPtr kill_client_;
  rclcpp::TimerBase::SharedPtr timer_;
};
}  // namespace software_training_assignment

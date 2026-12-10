#include "software_training_assignment/components.hpp"

int main(int argc, char ** argv)
{
  using namespace std::chrono_literals;
  rclcpp::init(argc, argv);
  auto node = std::make_shared<software_training_assignment::ClearTurtles>(rclcpp::NodeOptions{});
  rclcpp::executors::SingleThreadedExecutor executor;
  executor.add_node(node);
  const auto deadline = std::chrono::steady_clock::now() + 30s;
  while (rclcpp::ok() && !node->done() && std::chrono::steady_clock::now() < deadline) {
    executor.spin_once(200ms);
  }
  const bool cleared = node->done();
  if (!cleared) {
    RCLCPP_ERROR(node->get_logger(), "Cleanup did not complete");
  }
  rclcpp::shutdown();
  return cleared ? 0 : 1;
}

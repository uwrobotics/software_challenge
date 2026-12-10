#include <cmath>
#include <limits>
#include "software_training_assignment/motion.hpp"

using namespace software_training_assignment;

bool reaches(double x, double y, double theta, double goal_x, double goal_y)
{
  bool aligned = false;
  constexpr double dt = 0.02;
  for (int tick = 0; tick < 1000; ++tick) {
    const auto cmd = steer(goal_x - x, goal_y - y, theta, aligned);
    if (cmd.arrived) {
      return cmd.linear == 0 && cmd.angular == 0 && std::hypot(goal_x - x, goal_y - y) <= 0.08;
    }
    if (std::fabs(cmd.angular) > 2 || cmd.linear < 0 || cmd.linear > 2) {
      return false;
    }
    theta += dt * cmd.angular;
    x += dt * cmd.linear * std::cos(theta);
    y += dt * cmd.linear * std::sin(theta);
  }
  return false;
}

int main()
{
  const auto forward = calculate_distance(5, 5, 8, 9);
  const auto reverse = calculate_distance(5, 5, 2, 1);
  if (forward.x_distance != 3 || forward.y_distance != 4 || forward.distance != 5 ||
    reverse.x_distance != 3 || reverse.y_distance != 4 || reverse.distance != 5 ||
    calculate_distance(5, 5, 5, 5).distance != 0 ||
    std::fabs(calculate_distance(0, 0, 1, 1).distance - std::sqrt(2.0)) > 1e-6)
  {
    return 1;
  }
  if (!reachable(0, 0) || !reachable(11.08f, 10) || reachable(25, 10) ||
    reachable(-1, 1) || reachable(1, std::numeric_limits<float>::quiet_NaN()))
  {
    return 2;
  }
  bool aligned = false;
  if (steer(-1, 0, 0, aligned).linear != 0 ||
    !reaches(11.088889, 10, 0, 3, 8) || !reaches(5, 5, 0, 5, 5) ||
    !reaches(5, 5, 3.13, 1, 4.9) || !reaches(0, 0, -2, 11, 11))
  {
    return 3;
  }
  return 0;
}

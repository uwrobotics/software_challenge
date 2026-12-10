#pragma once

#include <algorithm>
#include <cmath>

namespace software_training_assignment
{
struct Distance
{
  float x_distance;
  float y_distance;
  float distance;
};

inline Distance calculate_distance(float sx, float sy, float mx, float my)
{
  const float dx = std::fabs(mx - sx);
  const float dy = std::fabs(my - sy);
  return {dx, dy, std::hypot(dx, dy)};
}

inline bool reachable(float x, float y)
{
  constexpr float kWorldMax = 11.088889f;
  return x >= 0 && x <= kWorldMax && y >= 0 && y <= kWorldMax;
}

struct Motion
{
  double linear;
  double angular;
  double distance;
  bool arrived;
};

inline Motion steer(double dx, double dy, double theta, bool & aligned)
{
  constexpr double kGoalTolerance = 0.08;
  constexpr double kYawTolerance = 0.04;
  const double dist = std::hypot(dx, dy);
  if (dist <= kGoalTolerance) {
    return {0, 0, dist, true};
  }

  const double error = std::atan2(dy, dx) - theta;
  const double yaw_err = std::atan2(std::sin(error), std::cos(error));
  if (!aligned && std::fabs(yaw_err) > kYawTolerance) {
    return {0, std::clamp(2.5 * yaw_err, -2.0, 2.0), dist, false};
  }
  aligned = true;
  return {std::clamp(1.5 * dist, 0.25, 2.0),
    std::clamp(1.5 * yaw_err, -1.0, 1.0), dist, false};
}
}  // namespace software_training_assignment

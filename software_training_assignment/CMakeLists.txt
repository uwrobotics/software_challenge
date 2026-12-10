cmake_minimum_required(VERSION 3.8)
project(software_training_assignment)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ament_cmake REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_action REQUIRED)
find_package(rclcpp_components REQUIRED)
find_package(rosidl_default_generators REQUIRED)
find_package(turtlesim REQUIRED)

rosidl_generate_interfaces(${PROJECT_NAME}
  "msg/Distance.msg"
  "srv/Reset.srv"
  "action/Waypoint.action"
)
rosidl_get_typesupport_target(cpp_typesupport ${PROJECT_NAME} rosidl_typesupport_cpp)

add_library(training_components SHARED src/setup.cpp src/tracking.cpp)
target_include_directories(training_components PRIVATE include)
ament_target_dependencies(training_components
  geometry_msgs rclcpp rclcpp_action rclcpp_components turtlesim)
target_link_libraries(training_components "${cpp_typesupport}")

# Cleanup needs a process that exits once the last turtle disappears.
add_executable(clear_turtles src/clear_main.cpp)
target_include_directories(clear_turtles PRIVATE include)
ament_target_dependencies(clear_turtles rclcpp turtlesim)
rclcpp_components_register_nodes(training_components "software_training_assignment::ClearTurtles")
rclcpp_components_register_node(training_components
  PLUGIN "software_training_assignment::SpawnTurtles" EXECUTABLE spawn_turtles)
rclcpp_components_register_node(training_components
  PLUGIN "software_training_assignment::CircleTurtle" EXECUTABLE circle_turtle)
rclcpp_components_register_node(training_components
  PLUGIN "software_training_assignment::ResetMovingTurtle" EXECUTABLE reset_moving_turtle)
rclcpp_components_register_node(training_components
  PLUGIN "software_training_assignment::DistancePublisher" EXECUTABLE distance_publisher)
rclcpp_components_register_node(training_components
  PLUGIN "software_training_assignment::WaypointServer" EXECUTABLE waypoint_server)

install(TARGETS training_components
  ARCHIVE DESTINATION lib
  LIBRARY DESTINATION lib
  RUNTIME DESTINATION bin)
install(TARGETS clear_turtles DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY launch DESTINATION share/${PROJECT_NAME})

if(BUILD_TESTING)
  enable_testing()
  add_executable(motion_test test/motion_test.cpp)
  target_include_directories(motion_test PRIVATE include)
  add_test(NAME motion_test COMMAND motion_test)
endif()

ament_export_dependencies(rosidl_default_runtime)
ament_package()

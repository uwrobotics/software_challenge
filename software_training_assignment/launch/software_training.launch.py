from launch import LaunchDescription
from launch.actions import RegisterEventHandler, Shutdown
from launch.event_handlers import OnProcessExit, OnProcessStart
from launch_ros.actions import Node


def training_node(executable):
    return Node(
        package="software_training_assignment",
        executable=executable,
        output="screen",
    )


def generate_launch_description():
    turtlesim_node = Node(
        package="turtlesim",
        executable="turtlesim_node",
        name="turtlesim",
        output="screen",
        on_exit=Shutdown(reason="Turtlesim closed"),
    )
    clear_turtles_node = training_node("clear_turtles")

    def after_clear(event, context):
        if event.returncode != 0:
            return [Shutdown(reason="Turtle cleanup failed")]
        return [
            training_node("spawn_turtles"),
            training_node("circle_turtle"),
            training_node("reset_moving_turtle"),
            training_node("distance_publisher"),
            training_node("waypoint_server"),
        ]

    return LaunchDescription([
        RegisterEventHandler(OnProcessExit(
            target_action=clear_turtles_node, on_exit=after_clear,
        )),
        RegisterEventHandler(OnProcessStart(
            target_action=turtlesim_node, on_start=[clear_turtles_node],
        )),
        turtlesim_node,
    ])

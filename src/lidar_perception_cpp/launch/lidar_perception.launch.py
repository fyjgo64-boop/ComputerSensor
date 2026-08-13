import os

from ament_index_python.packages import get_package_share_directory

from launch import LaunchDescription

from launch_ros.actions import Node


def generate_launch_description():

    package_share = get_package_share_directory(
        'lidar_perception_cpp'
    )


    config_file = os.path.join(
        package_share,
        'config',
        'lidar.yaml'
    )


    recovery_node = Node(

        package='lidar_perception_cpp',

        executable='recovery_wall_detector',

        name='recovery_wall_detector',

        output='screen',

        parameters=[
            config_file
        ],
    )


    object_node = Node(

        package='lidar_perception_cpp',

        executable='platform_object_detector',

        name='platform_object_detector',

        output='screen',

        parameters=[
            config_file
        ],
    )


    return LaunchDescription(
        [
            recovery_node,
            object_node,
        ]
    )
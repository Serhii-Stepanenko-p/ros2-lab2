import os

from ament_index_python.packages import get_package_share_directory
from launch import LaunchDescription
from launch_ros.actions import Node

def generate_launch_description():
    params = os.path.join(
        get_package_share_directory('lab2_data_filter'), 'config', 'data_filter.yaml')

    return LaunchDescription([
        Node(
            package='lab2_data_filter',
            executable='data_filter',
            name='data_filter',
            output='screen',
            parameters=[params],
        ),
    ])

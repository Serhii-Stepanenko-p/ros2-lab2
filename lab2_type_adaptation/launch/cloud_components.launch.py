from launch import LaunchDescription
from launch.actions import DeclareLaunchArgument, OpaqueFunction
from launch.substitutions import LaunchConfiguration
from launch_ros.actions import ComposableNodeContainer
from launch_ros.descriptions import ComposableNode

def launch_setup(context, *args, **kwargs):
    ipc = LaunchConfiguration('intra_process').perform(context).lower() in ('true', '1', 'yes')
    num_points = int(LaunchConfiguration('num_points').perform(context))

    container = ComposableNodeContainer(
        name='cloud_container',
        namespace='',
        package='rclcpp_components',
        executable='component_container',
        output='screen',
        composable_node_descriptions=[
            ComposableNode(
                package='lab2_type_adaptation',
                plugin='lab2_type_adaptation::CloudPublisher',
                name='cloud_publisher',
                parameters=[{'num_points': num_points}],
                extra_arguments=[{'use_intra_process_comms': ipc}],
            ),
            ComposableNode(
                package='lab2_type_adaptation',
                plugin='lab2_type_adaptation::CloudSubscriber',
                name='cloud_subscriber',
                extra_arguments=[{'use_intra_process_comms': ipc}],
            ),
        ],
    )
    return [container]

def generate_launch_description():
    return LaunchDescription([
        DeclareLaunchArgument('intra_process', default_value='true'),
        DeclareLaunchArgument('num_points', default_value='200000'),
        OpaqueFunction(function=launch_setup),
    ])

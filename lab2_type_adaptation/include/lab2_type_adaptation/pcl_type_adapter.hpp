#ifndef LAB2_TYPE_ADAPTATION__PCL_TYPE_ADAPTER_HPP_
#define LAB2_TYPE_ADAPTATION__PCL_TYPE_ADAPTER_HPP_

#include <atomic>
#include <cstdint>
#include <type_traits>

#include <pcl/point_cloud.h>
#include <pcl/point_types.h>
#include <pcl_conversions/pcl_conversions.h>

#include "rclcpp/type_adapter.hpp"
#include "sensor_msgs/msg/point_cloud2.hpp"

namespace lab2_type_adaptation
{
using Cloud = pcl::PointCloud<pcl::PointXYZ>;

inline std::atomic<uint64_t> & to_ros_conversions()
{
  static std::atomic<uint64_t> counter{0};
  return counter;
}
inline std::atomic<uint64_t> & to_custom_conversions()
{
  static std::atomic<uint64_t> counter{0};
  return counter;
}
}

template<>
struct rclcpp::TypeAdapter<lab2_type_adaptation::Cloud, sensor_msgs::msg::PointCloud2>
{
  using is_specialized = std::true_type;
  using custom_type = lab2_type_adaptation::Cloud;
  using ros_message_type = sensor_msgs::msg::PointCloud2;

  static void convert_to_ros_message(const custom_type & source, ros_message_type & destination)
  {
    pcl::toROSMsg(source, destination);
    ++lab2_type_adaptation::to_ros_conversions();
  }

  static void convert_to_custom(const ros_message_type & source, custom_type & destination)
  {
    pcl::fromROSMsg(source, destination);
    ++lab2_type_adaptation::to_custom_conversions();
  }
};

namespace lab2_type_adaptation
{
using AdaptedCloud = rclcpp::TypeAdapter<Cloud, sensor_msgs::msg::PointCloud2>;
}

#endif

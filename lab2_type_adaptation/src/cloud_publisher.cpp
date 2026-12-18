#include <chrono>
#include <cmath>
#include <memory>

#include "rclcpp/rclcpp.hpp"
#include "rclcpp_components/register_node_macro.hpp"

#include "lab2_type_adaptation/pcl_type_adapter.hpp"

namespace lab2_type_adaptation
{

class CloudPublisher : public rclcpp::Node
{
public:
  explicit CloudPublisher(const rclcpp::NodeOptions & options)
  : Node("cloud_publisher", options)
  {
    num_points_ = declare_parameter<int>("num_points", 200000);
    const int period_ms = declare_parameter<int>("period_ms", 500);

    pub_ = create_publisher<AdaptedCloud>("cloud", rclcpp::QoS(10));
    timer_ = create_wall_timer(
      std::chrono::milliseconds(period_ms), [this]() {publish_cloud();});

    RCLCPP_INFO(
      get_logger(), "cloud_publisher: %d точок, intra-process=%s", num_points_,
      options.use_intra_process_comms() ? "ON" : "OFF");
  }

private:
  void publish_cloud()
  {

    auto cloud = std::make_unique<Cloud>();
    cloud->header.frame_id = "map";
    cloud->header.stamp = static_cast<std::uint64_t>(now().nanoseconds() / 1000);
    cloud->points.resize(static_cast<size_t>(num_points_));
    cloud->width = static_cast<uint32_t>(num_points_);
    cloud->height = 1;
    cloud->is_dense = true;

    const float t = static_cast<float>(count_) * 0.1f;
    for (int i = 0; i < num_points_; ++i) {
      const float a = t + 0.001f * static_cast<float>(i);
      cloud->points[static_cast<size_t>(i)] = pcl::PointXYZ(
        std::cos(a), std::sin(a), 0.0001f * static_cast<float>(i));
    }

    const void * address = cloud.get();
    pub_->publish(std::move(cloud));

    ++count_;
    RCLCPP_INFO(
      get_logger(), "[pub #%lu] адреса=%p | convert_to_ros_message викликів: %lu",
      static_cast<unsigned long>(count_), address,
      static_cast<unsigned long>(to_ros_conversions().load()));
  }

  int num_points_{0};
  uint64_t count_{0};
  rclcpp::Publisher<AdaptedCloud>::SharedPtr pub_;
  rclcpp::TimerBase::SharedPtr timer_;
};

}

RCLCPP_COMPONENTS_REGISTER_NODE(lab2_type_adaptation::CloudPublisher)

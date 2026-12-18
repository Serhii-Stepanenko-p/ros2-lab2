#include <memory>

#include "rclcpp/rclcpp.hpp"
#include "rclcpp_components/register_node_macro.hpp"

#include "lab2_type_adaptation/pcl_type_adapter.hpp"

namespace lab2_type_adaptation
{

class CloudSubscriber : public rclcpp::Node
{
public:
  explicit CloudSubscriber(const rclcpp::NodeOptions & options)
  : Node("cloud_subscriber", options)
  {
    sub_ = create_subscription<AdaptedCloud>(
      "cloud", rclcpp::QoS(10),
      [this](std::unique_ptr<Cloud> cloud) {on_cloud(std::move(cloud));});

    RCLCPP_INFO(
      get_logger(), "cloud_subscriber: intra-process=%s",
      options.use_intra_process_comms() ? "ON" : "OFF");
  }

private:
  void on_cloud(std::unique_ptr<Cloud> cloud)
  {
    ++count_;
    RCLCPP_INFO(
      get_logger(), "[sub #%lu] адреса=%p, точок=%zu | convert_to_custom викликів: %lu",
      static_cast<unsigned long>(count_), static_cast<const void *>(cloud.get()),
      cloud->size(), static_cast<unsigned long>(to_custom_conversions().load()));
  }

  uint64_t count_{0};
  rclcpp::Subscription<AdaptedCloud>::SharedPtr sub_;
};

}

RCLCPP_COMPONENTS_REGISTER_NODE(lab2_type_adaptation::CloudSubscriber)

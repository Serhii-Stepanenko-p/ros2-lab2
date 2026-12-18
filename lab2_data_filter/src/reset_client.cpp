#include <chrono>
#include <future>
#include <memory>
#include <thread>

#include "rcl/service_introspection.h"
#include "rclcpp/rclcpp.hpp"

#include "lab2_interfaces/srv/reset_filter.hpp"

using ResetFilter = lab2_interfaces::srv::ResetFilter;
using namespace std::chrono_literals;

class ResetClient : public rclcpp::Node
{
public:
  ResetClient()
  : Node("reset_client")
  {
    timeout_ms_ = static_cast<int>(declare_parameter<double>("timeout_s", 2.0) * 1000);
    period_ms_ = static_cast<int>(declare_parameter<double>("call_period_s", 5.0) * 1000);
    clear_last_ = declare_parameter<bool>("clear_last_message", false);
    demo_deadlock_ = declare_parameter<bool>("demo_deadlock", false);

    client_group_ = create_callback_group(rclcpp::CallbackGroupType::MutuallyExclusive);
    client_ = create_client<ResetFilter>("reset_filter", rclcpp::ServicesQoS(), client_group_);
    client_->configure_introspection(
      get_clock(), rclcpp::SystemDefaultsQoS(), RCL_SERVICE_INTROSPECTION_CONTENTS);

    if (demo_deadlock_) {

      timer_ = create_wall_timer(
        std::chrono::milliseconds(period_ms_), [this]() {call_reset();}, client_group_);
    }

    RCLCPP_INFO(
      get_logger(), "reset_client: період %d мс, таймаут %d мс, режим: %s",
      period_ms_, timeout_ms_, demo_deadlock_ ?
      "DEMO DEADLOCK (виклик з таймера, SingleThreadedExecutor)" :
      "виконавець у фоновому потоці, MultiThreadedExecutor");
  }

  bool demo_deadlock() const {return demo_deadlock_;}
  int period_ms() const {return period_ms_;}

  void call_reset()
  {
    if (!client_->service_is_ready()) {
      RCLCPP_WARN(get_logger(), "Сервіс 'reset_filter' недоступний, пропускаю виклик");
      return;
    }

    auto request = std::make_shared<ResetFilter::Request>();
    request->clear_last_message = clear_last_;

    auto future_and_id = client_->async_send_request(request);
    RCLCPP_INFO(get_logger(), "Запит #%ld надіслано, чекаю до %d мс...",
      static_cast<long>(future_and_id.request_id), timeout_ms_);

    const auto status = future_and_id.future.wait_for(std::chrono::milliseconds(timeout_ms_));

    if (status == std::future_status::ready) {
      const auto response = future_and_id.future.get();
      RCLCPP_INFO(
        get_logger(), "Відповідь: success=%s, '%s', оброблено до скидання: %lu",
        response->success ? "true" : "false", response->message.c_str(),
        static_cast<unsigned long>(response->processed_before_reset));
    } else {
      RCLCPP_ERROR(
        get_logger(), "ТАЙМАУТ: відповідь не отримано за %d мс (запит #%ld скасовано)",
        timeout_ms_, static_cast<long>(future_and_id.request_id));
      client_->remove_pending_request(future_and_id.request_id);
    }
  }

private:
  rclcpp::CallbackGroup::SharedPtr client_group_;
  rclcpp::Client<ResetFilter>::SharedPtr client_;
  rclcpp::TimerBase::SharedPtr timer_;
  int timeout_ms_{2000};
  int period_ms_{5000};
  bool clear_last_{false};
  bool demo_deadlock_{false};
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<ResetClient>();

  if (node->demo_deadlock()) {

    rclcpp::executors::SingleThreadedExecutor exec;
    exec.add_node(node);
    exec.spin();
  } else {

    rclcpp::executors::MultiThreadedExecutor exec;
    exec.add_node(node);
    std::thread spin_thread([&exec]() {exec.spin();});

    while (rclcpp::ok()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(node->period_ms()));
      if (!rclcpp::ok()) {
        break;
      }
      node->call_reset();
    }

    exec.cancel();
    spin_thread.join();
  }

  rclcpp::shutdown();
  return 0;
}

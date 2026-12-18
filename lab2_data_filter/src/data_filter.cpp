#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "rcl/service_introspection.h"
#include "rclcpp/rclcpp.hpp"
#include "rclcpp_action/rclcpp_action.hpp"
#include "std_msgs/msg/string.hpp"

#include "lab2_interfaces/action/process_array.hpp"
#include "lab2_interfaces/srv/reset_filter.hpp"

class DataFilter : public rclcpp::Node
{
public:
  using String = std_msgs::msg::String;
  using ResetFilter = lab2_interfaces::srv::ResetFilter;
  using ProcessArray = lab2_interfaces::action::ProcessArray;
  using GoalHandle = rclcpp_action::ServerGoalHandle<ProcessArray>;

  explicit DataFilter(const rclcpp::NodeOptions & options = rclcpp::NodeOptions())
  : Node("data_filter", options)
  {
    input_topic_ = declare_parameter<std::string>("input_topic", "input_topic");
    output_topic_ = declare_parameter<std::string>("output_topic", "uppercase_topic");
    const auto introspection = declare_parameter<std::string>("service_introspection", "contents");

    rclcpp::QoS pub_qos(rclcpp::KeepLast(1));
    pub_qos.reliable().transient_local();

    rclcpp::PublisherOptions pub_options;

    pub_options.qos_overriding_options = rclcpp::QosOverridingOptions(
      {
        rclcpp::QosPolicyKind::Depth,
        rclcpp::QosPolicyKind::Reliability,
        rclcpp::QosPolicyKind::Durability,
      },
      [](const rclcpp::QoS & qos) {
        rclcpp::QosCallbackResult result;
        result.successful = qos.depth() >= 1 && qos.depth() <= 100;
        if (!result.successful) {
          result.reason = "depth має бути в межах [1, 100]";
        }
        return result;
      });

    pub_options.event_callbacks.matched_callback =
      [this](rclcpp::MatchedInfo & info) {on_matched(info);};

    publisher_ = create_publisher<String>(output_topic_, pub_qos, pub_options);

    const auto actual = publisher_->get_actual_qos();
    RCLCPP_INFO(
      get_logger(), "Видавець '%s': depth=%zu, reliability=%s, durability=%s",
      publisher_->get_topic_name(), actual.depth(),
      actual.reliability() == rclcpp::ReliabilityPolicy::Reliable ? "reliable" : "best_effort",
      actual.durability() == rclcpp::DurabilityPolicy::TransientLocal ? "transient_local" :
      "volatile");

    reset_srv_ = create_service<ResetFilter>(
      "reset_filter",
      [this](const std::shared_ptr<ResetFilter::Request> req,
      std::shared_ptr<ResetFilter::Response> res) {handle_reset(req, res);});

    reset_srv_->configure_introspection(
      get_clock(), rclcpp::SystemDefaultsQoS(), to_introspection_state(introspection));

    action_server_ = rclcpp_action::create_server<ProcessArray>(
      this, "process_array",
      [this](const rclcpp_action::GoalUUID & uuid, std::shared_ptr<const ProcessArray::Goal> goal) {
        return handle_goal(uuid, goal);
      },
      [this](const std::shared_ptr<GoalHandle> gh) {return handle_cancel(gh);},
      [this](const std::shared_ptr<GoalHandle> gh) {handle_accepted(gh);});

    RCLCPP_INFO(
      get_logger(), "data_filter готовий. Вхід '%s' буде підписано лише коли з'явиться слухач.",
      input_topic_.c_str());
  }

  ~DataFilter() override
  {
    stopping_ = true;
    std::lock_guard<std::mutex> lock(workers_mutex_);
    for (auto & t : workers_) {
      if (t.joinable()) {
        t.join();
      }
    }
  }

private:

  void on_matched(const rclcpp::MatchedInfo & info)
  {
    RCLCPP_INFO(
      get_logger(), "[matched] слухачів на '%s': %zu (зміна %d)",
      output_topic_.c_str(), info.current_count, static_cast<int>(info.current_count_change));

    if (info.current_count > 0 && !input_sub_) {
      input_sub_ = create_subscription<String>(
        input_topic_, rclcpp::QoS(10),
        [this](String::ConstSharedPtr msg) {on_input(*msg);});
      RCLCPP_INFO(get_logger(), "  -> підписку на '%s' СТВОРЕНО", input_topic_.c_str());
    } else if (info.current_count == 0 && input_sub_) {
      input_sub_.reset();
      RCLCPP_INFO(get_logger(), "  -> підписку на '%s' ЗНИЩЕНО (немає слухачів)", input_topic_.c_str());
    }
  }

  void on_input(const String & msg)
  {
    auto out = std::make_unique<String>();
    out->data = msg.data;

    std::transform(
      out->data.begin(), out->data.end(), out->data.begin(),
      [](unsigned char c) {return static_cast<char>(std::toupper(c));});

    ++processed_count_;
    RCLCPP_INFO(get_logger(), "#%lu '%s' -> '%s'",
      static_cast<unsigned long>(processed_count_.load()), msg.data.c_str(), out->data.c_str());
    publisher_->publish(std::move(out));
  }

  void handle_reset(
    const std::shared_ptr<ResetFilter::Request> req,
    std::shared_ptr<ResetFilter::Response> res)
  {
    res->processed_before_reset = processed_count_.exchange(0);
    if (req->clear_last_message) {

      publisher_->publish(String());
    }
    res->success = true;
    res->message = req->clear_last_message ?
      "Лічильник скинуто, останнє повідомлення очищено" : "Лічильник скинуто";
    RCLCPP_INFO(
      get_logger(), "[reset_filter] %s (було оброблено: %lu)",
      res->message.c_str(), static_cast<unsigned long>(res->processed_before_reset));
  }

  static rcl_service_introspection_state_t to_introspection_state(const std::string & s)
  {
    if (s == "off") {
      return RCL_SERVICE_INTROSPECTION_OFF;
    }
    if (s == "metadata") {
      return RCL_SERVICE_INTROSPECTION_METADATA;
    }
    return RCL_SERVICE_INTROSPECTION_CONTENTS;
  }

  rclcpp_action::GoalResponse handle_goal(
    const rclcpp_action::GoalUUID &, std::shared_ptr<const ProcessArray::Goal> goal)
  {
    if (goal->data.empty()) {
      RCLCPP_WARN(get_logger(), "[action] ціль відхилено: порожній масив");
      return rclcpp_action::GoalResponse::REJECT;
    }
    RCLCPP_INFO(get_logger(), "[action] нова ціль: %zu елементів", goal->data.size());
    return rclcpp_action::GoalResponse::ACCEPT_AND_EXECUTE;
  }

  rclcpp_action::CancelResponse handle_cancel(const std::shared_ptr<GoalHandle>)
  {
    RCLCPP_INFO(get_logger(), "[action] отримано запит на скасування");
    return rclcpp_action::CancelResponse::ACCEPT;
  }

  void handle_accepted(const std::shared_ptr<GoalHandle> goal_handle)
  {

    std::lock_guard<std::mutex> lock(workers_mutex_);
    workers_.emplace_back([this, goal_handle]() {execute(goal_handle);});
  }

  void execute(const std::shared_ptr<GoalHandle> goal_handle)
  {
    const auto goal = goal_handle->get_goal();
    auto feedback = std::make_shared<ProcessArray::Feedback>();
    auto result = std::make_shared<ProcessArray::Result>();

    const auto total = static_cast<uint32_t>(goal->data.size());
    const auto delay = std::chrono::duration<double>(std::max(0.0, goal->delay_per_item));

    double sum = 0.0;
    double mn = std::numeric_limits<double>::infinity();
    double mx = -std::numeric_limits<double>::infinity();

    auto fill_result = [&](uint32_t count) {
        result->sum = sum;
        result->processed_count = count;
        result->mean = count ? sum / count : 0.0;
        result->min = count ? mn : 0.0;
        result->max = count ? mx : 0.0;
      };

    for (uint32_t i = 0; i < total; ++i) {
      if (stopping_ || !rclcpp::ok()) {
        return;
      }
      if (goal_handle->is_canceling()) {
        fill_result(i);
        goal_handle->canceled(result);
        RCLCPP_INFO(get_logger(), "[action] CANCELED після %u з %u елементів", i, total);
        return;
      }

      const double v = goal->data[i];
      sum += v;
      mn = std::min(mn, v);
      mx = std::max(mx, v);

      feedback->current_index = i + 1;
      feedback->total = total;
      feedback->progress_percent = 100.0f * static_cast<float>(i + 1) / static_cast<float>(total);
      feedback->partial_sum = sum;
      goal_handle->publish_feedback(feedback);

      std::this_thread::sleep_for(delay);
    }

    fill_result(total);
    goal_handle->succeed(result);
    RCLCPP_INFO(
      get_logger(), "[action] SUCCEEDED: sum=%.3f mean=%.3f min=%.3f max=%.3f",
      result->sum, result->mean, result->min, result->max);
  }

  std::string input_topic_;
  std::string output_topic_;
  std::atomic<uint64_t> processed_count_{0};

  rclcpp::Publisher<String>::SharedPtr publisher_;
  rclcpp::Subscription<String>::SharedPtr input_sub_;
  rclcpp::Service<ResetFilter>::SharedPtr reset_srv_;
  rclcpp_action::Server<ProcessArray>::SharedPtr action_server_;

  std::atomic<bool> stopping_{false};
  std::mutex workers_mutex_;
  std::vector<std::thread> workers_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<DataFilter>());
  rclcpp::shutdown();
  return 0;
}

cmake_minimum_required(VERSION 3.8)
project(lab2_data_filter)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()
set(CMAKE_CXX_STANDARD 17)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_action REQUIRED)
find_package(std_msgs REQUIRED)
find_package(lab2_interfaces REQUIRED)

add_executable(data_filter src/data_filter.cpp)
target_link_libraries(data_filter PUBLIC
  rclcpp::rclcpp
  rclcpp_action::rclcpp_action
  ${std_msgs_TARGETS}
  ${lab2_interfaces_TARGETS})

add_executable(reset_client src/reset_client.cpp)
target_link_libraries(reset_client PUBLIC
  rclcpp::rclcpp
  ${lab2_interfaces_TARGETS})

install(TARGETS data_filter reset_client DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY launch config DESTINATION share/${PROJECT_NAME})

ament_package()

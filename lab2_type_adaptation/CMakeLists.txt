cmake_minimum_required(VERSION 3.20)
project(lab2_type_adaptation)

set(CMAKE_CXX_STANDARD 17)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_components REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(pcl_conversions REQUIRED)
find_package(PCL REQUIRED COMPONENTS common)

foreach(comp publisher subscriber)
  add_library(cloud_${comp}_component SHARED src/cloud_${comp}.cpp)
  target_include_directories(cloud_${comp}_component PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    ${PCL_INCLUDE_DIRS})
  target_link_libraries(cloud_${comp}_component PUBLIC
    rclcpp::rclcpp
    rclcpp_components::component
    ${sensor_msgs_TARGETS}
    ${PCL_LIBRARIES})
  if(TARGET pcl_conversions::pcl_conversions)
    target_link_libraries(cloud_${comp}_component PUBLIC pcl_conversions::pcl_conversions)
  else()
    target_include_directories(cloud_${comp}_component PUBLIC ${pcl_conversions_INCLUDE_DIRS})
  endif()
  install(TARGETS cloud_${comp}_component
    ARCHIVE DESTINATION lib LIBRARY DESTINATION lib RUNTIME DESTINATION bin)
endforeach()

rclcpp_components_register_node(cloud_publisher_component
  PLUGIN "lab2_type_adaptation::CloudPublisher" EXECUTABLE cloud_publisher)
rclcpp_components_register_node(cloud_subscriber_component
  PLUGIN "lab2_type_adaptation::CloudSubscriber" EXECUTABLE cloud_subscriber)

install(DIRECTORY include/ DESTINATION include)
install(DIRECTORY launch DESTINATION share/${PROJECT_NAME})

ament_package()

// Host-only harness verification. Never a C6 performance result.
#include <rclcpp/rclcpp.hpp>
#if BENCH_BYTES == 64
#include <bench_interfaces/msg/ping64.hpp>
using Message = bench_interfaces::msg::Ping64;
#else
#include <bench_interfaces/msg/ping256.hpp>
using Message = bench_interfaces::msg::Ping256;
#endif
int main(int argc, char **argv)
{
  rclcpp::init(argc, argv);
  auto node = std::make_shared<rclcpp::Node>("host_only_fixture");
  auto qos = rclcpp::QoS(rclcpp::KeepLast(1)).best_effort().durability_volatile();
  auto pub = node->create_publisher<Message>("/bench/pong", qos);
  auto sub = node->create_subscription<Message>(
      "/bench/ping", qos, [pub](Message::ConstSharedPtr m) { pub->publish(*m); });
  rclcpp::spin(node);
  rclcpp::shutdown();
}

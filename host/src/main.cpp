#include "tracker.hpp"
#include <rclcpp/rclcpp.hpp>
#if BENCH_BYTES == 64
#include <bench_interfaces/msg/ping64.hpp>
using Message = bench_interfaces::msg::Ping64;
#else
#include <bench_interfaces/msg/ping256.hpp>
using Message = bench_interfaces::msg::Ping256;
#endif
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
using Clock = std::chrono::steady_clock;
static int64_t stamp()
{
  return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now().time_since_epoch())
      .count();
}
int main(int argc, char **argv)
{
  // Fixed timing for qualification, pilot, and the later gated campaign.
  if (argc < 2 || argc > 3 ||
      (argc == 3 && std::string(argv[2]) != "--smoke" && std::string(argv[2]) != "--pilot")) {
    std::cerr << "usage: bench_peer NEW_OUTPUT_DIRECTORY [--smoke|--pilot]\n";
    return 2;
  }
  const bool smoke = argc == 3 && std::string(argv[2]) == "--smoke";
  const bool pilot = argc == 3 && std::string(argv[2]) == "--pilot";
  const uint32_t warmup = (smoke || pilot) ? 0 : 200, count = smoke ? 100 : (pilot ? 1000 : 10000);
  const int64_t period = 10000000, timeout = 500000000;
  const char *base_env = std::getenv("BENCH_SEQ_BASE");
  if (!base_env) {
    std::cerr << "Set BENCH_SEQ_BASE using scripts/run_peer.py (sequence lease).\n";
    return 2;
  }
  uint64_t first_seq = 0;
  try {
    size_t used = 0;
    first_seq = std::stoull(base_env, &used);
    if (used != std::string(base_env).size())
      throw std::invalid_argument("trailing text");
  } catch (...) {
    std::cerr << "Invalid BENCH_SEQ_BASE\n";
    return 2;
  }
  if (!first_seq || first_seq + warmup + count > UINT32_MAX)
    return 2;
  const std::filesystem::path out(argv[1]);
  if (!std::filesystem::create_directory(out)) {
    std::cerr << "output directory already exists; refusing to overwrite evidence\n";
    return 2;
  }
  // Buffer in host RAM; write files only after the measurement window.
  bench::Tracker tracker(timeout, static_cast<uint32_t>(first_seq));
  tracker.attempts.reserve(warmup + count);
  tracker.events.reserve(warmup + count);
  rclcpp::init(0, nullptr);
  rclcpp::NodeOptions options;
  options.start_parameter_services(false).start_parameter_event_publisher(false).enable_rosout(
      false);
  auto node = std::make_shared<rclcpp::Node>("bench_peer", options);
  const auto qos = rclcpp::QoS(rclcpp::KeepLast(1)).best_effort().durability_volatile();
  auto pub = node->create_publisher<Message>("/bench/ping", qos);
  auto sub = node->create_subscription<Message>(
      "/bench/pong", qos, [&tracker](Message::ConstSharedPtr message) {
        const auto t1 = stamp(); // First callback operation, before content validation.
        bool valid = true;
        for (size_t i = 0; i < message->payload.size(); ++i)
          valid &= message->payload[i] == bench::payload_byte(message->seq, i);
        tracker.receive(message->seq, valid, t1);
      });
  rclcpp::executors::SingleThreadedExecutor executor;
  executor.add_node(node);
  const auto discovery_deadline = stamp() + 30000000000LL;
  while (rclcpp::ok() && stamp() < discovery_deadline &&
         (pub->get_subscription_count() == 0 || sub->get_publisher_count() == 0))
    executor.spin_once(std::chrono::milliseconds(10));
  const bool available =
      rclcpp::ok() && pub->get_subscription_count() && sub->get_publisher_count();
  // Apply the same fixed post-match discovery settling interval to every stack.
  // Initial endpoint matching can precede a usable cross-vendor data path.
  const auto settled = stamp() + 2000000000LL;
  while (available && rclcpp::ok() && stamp() < settled)
    executor.spin_once(std::chrono::milliseconds(10));
  uint64_t missed = 0;
  auto due = stamp();
  const auto started = due;
  if (available) {
    for (uint32_t ordinal = 1; rclcpp::ok() && ordinal <= warmup + count; ++ordinal) {
      const auto seq = static_cast<uint32_t>(first_seq + ordinal - 1);
      auto now = stamp();
      if (now > due) {
        const auto skip = (now - due) / period;
        due += skip * period;
        missed += skip;
      }
      while (rclcpp::ok() && stamp() < due)
        executor.spin_once(std::chrono::nanoseconds(std::max<int64_t>(1, due - stamp())));
      if (!rclcpp::ok())
        break;
      Message message;
      message.seq = seq;
      for (size_t i = 0; i < message.payload.size(); ++i)
        message.payload[i] = bench::payload_byte(seq, i);
      // Prepare bookkeeping first; t0 sits immediately before the publish call.
      tracker.send(seq, ordinal <= warmup, 0);
      tracker.attempts.back().sent_ns = stamp();
      try {
        pub->publish(message);
      } catch (const std::exception &) {
        tracker.attempts.back().status = "publish_error";
      }
      due = tracker.attempts.back().sent_ns + period;
      while (rclcpp::ok() && tracker.pending()) {
        const auto remaining = timeout - (stamp() - tracker.attempts.back().sent_ns);
        if (remaining <= 0) {
          tracker.expire(stamp());
          break;
        }
        executor.spin_once(std::chrono::nanoseconds(remaining));
        tracker.expire(stamp());
      }
    }
  }
  const auto finished = stamp();
  if (tracker.pending())
    tracker.attempts.back().status = "interrupted";
  // Finite late-response observation window, excluded from offered-rate interval.
  const auto drain_end = finished + timeout;
  while (rclcpp::ok() && stamp() < drain_end)
    executor.spin_once(std::chrono::nanoseconds(std::max<int64_t>(1, drain_end - stamp())));
  std::ofstream raw(out / "attempts.csv");
  raw << "seq,phase,sent_ns,received_ns,status,rtt_ns\n";
  for (const auto &a : tracker.attempts) {
    raw << a.seq << ',' << (a.warmup ? "warmup" : "measure") << ',' << a.sent_ns << ',';
    if (a.status == "received")
      raw << a.received_ns;
    raw << ',' << a.status << ',';
    if (a.status == "received")
      raw << a.received_ns - a.sent_ns;
    raw << '\n';
  }
  std::ofstream events(out / "events.csv");
  events << "seq,at_ns,kind\n";
  for (const auto &e : tracker.events)
    events << e.seq << ',' << e.at_ns << ',' << e.kind << '\n';
  std::ofstream meta(out / "run.json");
  const bool complete = available && tracker.attempts.size() == warmup + count && rclcpp::ok();
  meta << "{\n\"application_bytes\":" << BENCH_BYTES << ",\n\"discovery_settle_ns\":2000000000"
       << ",\n\"sequence_base\":" << first_seq
       << ",\n\"available\":" << (available ? "true" : "false")
       << ",\n\"complete\":" << (complete ? "true" : "false")
       << ",\n\"attempts_requested\":" << count << ",\n\"warmup_requested\":" << warmup
       << ",\n\"period_ns\":" << period << ",\n\"timeout_ns\":" << timeout
       << ",\n\"missed_opportunities_total\":" << missed << ",\n\"started_ns\":" << started
       << ",\n\"finished_ns\":" << finished << ",\n\"late_observation_window_ns\":" << timeout
       << "\n}\n";
  const bool failures = std::any_of(tracker.attempts.begin(), tracker.attempts.end(),
                                    [](const auto &a) { return a.status != "received"; }) ||
                        !tracker.events.empty();
  rclcpp::shutdown();
  return !complete ? 3 : (failures ? 4 : 0);
}

#pragma once
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>
namespace bench
{
struct Attempt {
  uint32_t seq;
  bool warmup;
  int64_t sent_ns;
  int64_t received_ns = 0;
  std::string status = "pending";
  bool seen = false;
};
struct Event {
  uint32_t seq;
  int64_t at_ns;
  std::string kind;
};
class Tracker
{
public:
  std::vector<Attempt> attempts;
  std::vector<Event> events;
  int64_t timeout_ns;
  uint32_t first_seq;
  explicit Tracker(int64_t timeout, uint32_t first = 1) : timeout_ns(timeout), first_seq(first) {}
  void send(uint32_t seq, bool warmup, int64_t now)
  {
    if (seq != attempts.size() + first_seq ||
        (!attempts.empty() && attempts.back().status == "pending"))
      throw std::logic_error("sequence reuse or multiple outstanding requests");
    attempts.push_back({seq, warmup, now});
  }
  void expire(int64_t now)
  {
    if (!attempts.empty()) {
      auto &a = attempts.back();
      if (a.status == "pending" && now - a.sent_ns >= timeout_ns)
        a.status = "timeout";
    }
  }
  void receive(uint32_t seq, bool valid, int64_t now)
  {
    expire(now);
    if (seq < first_seq || uint64_t(seq) - first_seq >= attempts.size()) {
      events.push_back({seq, now, "unexpected"});
      return;
    }
    auto &a = attempts.at(seq - first_seq);
    if (!valid) {
      events.push_back({seq, now, "corrupt"});
      return;
    }
    if (a.seen) {
      events.push_back({seq, now, "duplicate"});
      return;
    }
    a.seen = true;
    if (a.status == "timeout") {
      events.push_back({seq, now, "late"});
      return;
    }
    a.received_ns = now;
    a.status = "received";
  }
  bool pending() const { return !attempts.empty() && attempts.back().status == "pending"; }
};
inline uint8_t payload_byte(uint32_t seq, size_t i)
{
  return static_cast<uint8_t>((seq >> ((i % 4) * 8)) ^ (i * 73 + 19));
}
} // namespace bench

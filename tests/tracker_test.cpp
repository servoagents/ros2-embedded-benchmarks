#include "../host/src/tracker.hpp"
#include <cassert>
int main()
{
  bench::Tracker shifted(500, 1000);
  shifted.send(1000, false, 1);
  shifted.receive(999, true, 2);
  assert(shifted.pending() && shifted.events.back().kind == "unexpected");
  shifted.receive(1000, true, 3);
  assert(shifted.attempts[0].received_ns == 3);
  bench::Tracker t(500);
  t.send(1, true, 100);
  t.receive(1, false, 110); // Corruption cannot turn into a successful RTT.
  assert(t.pending() && t.events.back().kind == "corrupt");
  t.receive(1, true, 120);
  t.receive(1, true, 130);
  assert(t.attempts[0].received_ns == 120 && t.events.back().kind == "duplicate");
  t.send(2, false, 200);
  t.receive(2, true, 700); // At the deadline is censored, even before expire is called.
  assert(t.attempts[1].status == "timeout" && t.events.back().kind == "late");
  t.send(3, false, 800);
  t.receive(2, true, 810);
  assert(t.pending() && t.events.back().kind == "duplicate");
  t.receive(9, true, 820);
  assert(t.pending() && t.events.back().kind == "unexpected");
  bool threw = false;
  try {
    t.send(4, false, 900);
  } catch (const std::logic_error &) {
    threw = true;
  }
  assert(threw);
  t.expire(1300);
  assert(t.attempts[2].status == "timeout");
}

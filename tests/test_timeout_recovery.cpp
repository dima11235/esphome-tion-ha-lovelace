// Native unit test: g++ -std=c++17 -Wall -Wextra -Werror -Icomponents
// tests/test_timeout_recovery.cpp -o /tmp/test_timeout && /tmp/test_timeout
// No ESPHome, HA, network or firmware build is involved.
#include "tion_timeout_recovery/recovery.h"
#include <cassert>
#include <iostream>
#include <limits>
using namespace tion_timeout_recovery;

static Mode mode() { return {1, 2, 850, 23, true, false, true, 1}; }
static void working(Recovery &r, uint32_t now, const Mode &m) {
  r.running(now, m, true, m.heat, m.temperature);
}
int main() {
  {
    BootHeat b;
    assert(!b.command()); // RESTORE_DEFAULT_OFF is not a request for FAN_ONLY.
    b.setup_done();
    assert(!b.adopt(false, true, 1, false)); // Bad frame cannot decide.
    assert(!b.adopt(true, true, 0, false));
    assert(b.adopt(true, true, 1, false)); // Trust first running HEAT or FAN_ONLY.
    assert(!b.waiting());
    assert(!b.adopt(true, true, 1, false)); // No bypass of later settle guards.
  }
  {
    BootHeat b;
    b.setup_done();
    assert(b.command()); // Explicit request before first hardware reply.
    assert(!b.adopt(true, true, 1, false));
    BootHeat pending;
    pending.setup_done();
    assert(!pending.adopt(true, true, 1, true)); // Keep real deferred command.
    assert(!pending.adopt(true, true, 1, false));
    BootHeat stopped;
    stopped.setup_done();
    assert(!stopped.adopt(true, false, 1, false)); // OFF cannot report chosen heat.
    assert(!stopped.adopt(true, true, 1, false));
    assert(stopped.command());
  }
  {
    Recovery r; auto m = mode(); r.begin(0, false); working(r, 120000, m);
    assert(!r.off(120001, m, true)); // Ordinary remote OFF accepted normally.
  }
  {
    Recovery r; auto m = mode(); r.begin(0, false); working(r, 120000, m);
    r.timeout(123000, true, m);
    assert(r.off(150000, m, true)); // Recorded 27-second timeout -> OFF.
    assert(r.pending()); assert(r.restore_speed() == 1);
    assert(!r.off(151000, m, true)); // Only one command while awaiting confirmation.
    assert(r.running(151000, m, true, true, 23) == Result::CONFIRMED);
    r.timeout(160000, true, m);
    assert(!r.off(187000, m, true)); // Cooldown, even after success.
    working(r, 3750000, m); r.timeout(3751000, true, m);
    assert(r.off(3778000, m, true));
  }
  {
    Recovery r; auto m = mode(); r.begin(0, false); working(r, 120000, m);
    r.timeout(123000, true, m); working(r, 150000, m);
    assert(!r.off(151000, m, true)); // Recovered communication consumes token.
    r.timeout(160000, true, m);
    assert(!r.off(206001, m, true)); // Old timeout cannot justify later OFF.
  }
  {
    Recovery r; auto m = mode(); r.begin(0, false); working(r, 120000, m);
    r.timeout(123000, true, m);
    assert(r.running(150000, m, false, true, 23) == Result::NONE);
    assert(!r.off(151000, m, true)); // Valid ON/fan=0 also consumes the fault.
    working(r, 200000, m); r.timeout(203000, true, m);
    assert(r.off(230000, m, true));
    assert(r.running(231000, m, false, true, 23) == Result::NONE);
    assert(r.pending()); // ON/fan=0 is not a successful restart.
    assert(r.running(232000, m, true, true, 23) == Result::CONFIRMED);
  }
  {
    Recovery r; auto m = mode(); r.begin(0, false);
    r.timeout(123000, true, m); assert(!r.off(150000, m, true)); // No running baseline.
    working(r, 160000, m); r.timeout(163000, false, m);
    assert(!r.off(190000, m, true)); // Boot/settle/error/explicit OFF guard.
  }
  {
    Recovery r; auto m = mode(); r.begin(0, false); working(r, 120000, m);
    r.timeout(123000, true, m); r.cancel(); assert(!r.off(150000, m, true));
    r.timeout(153000, true, m); assert(!r.off(180000, m, false)); // Hardware error.
    working(r, 200000, m); r.timeout(203000, true, m); auto changed=m; changed.co2=900;
    assert(!r.off(230000, changed, true)); // Keep the new requested settings.
  }
  {
    Recovery r; auto m = mode(); r.begin(0, false); working(r, 120000, m);
    r.timeout(123000, true, m); assert(r.off(150000, m, true));
    assert(r.poll(194999, m) == Result::NONE);
    assert(r.running(195000, m, true, false, 23) == Result::NONE);
    assert(r.poll(195000, m) == Result::FAILED); assert(!r.pending());
    working(r, 200000, m); r.timeout(203000, true, m);
    assert(!r.off(230000, m, true)); // Failure cannot become a retry loop.
  }
  {
    Recovery r; auto m = mode(); r.begin(0, false); working(r, 120000, m);
    r.timeout(123000, true, m); assert(r.off(150000, m, true));
    auto changed=m; changed.heat=false;
    assert(r.poll(151000, changed) == Result::CANCELLED);
    assert(!r.pending());
    r.begin(0, true); working(r, 120000, m); r.timeout(123000, true, m);
    assert(!r.off(150000, m, true)); // Restored cooldown survives a reboot conservatively.
  }
  {
    for (auto bad : {0.0f, std::numeric_limits<float>::quiet_NaN()}) {
      Recovery r; auto m=mode(); m.min_speed=bad;
      r.begin(0,false); working(r,120000,m); r.timeout(123000,true,m);
      assert(!r.off(150000,m,true)); // PID zero and corrupt configuration.
    }
  }
  {
    Recovery r; auto m=mode(); m.heat=false; m.min_speed=m.max_speed=2; m.speed=2;
    r.begin(0,false); working(r,120000,m); r.timeout(123000,true,m);
    assert(r.off(150000,m,true)); assert(r.restore_speed()==2);
    assert(r.running(151000,m,true,true,23)==Result::NONE);
    assert(r.running(152000,m,true,false,23)==Result::CONFIRMED); // FAN_ONLY preserved.
  }
  {
    Recovery r; auto m=mode(); m.min_speed=2; m.max_speed=4; m.silent=true;
    r.begin(0,false); working(r,120000,m); r.timeout(123000,true,m);
    assert(r.off(150000,m,true)); assert(r.restore_speed()==1);
  }
  {
    Recovery r; auto m=mode(); uint32_t t=0xfffff000U;
    r.begin(t,false); working(r,t,m); r.timeout(t+100,true,m);
    assert(r.off(t+27100,m,true));
    assert(r.poll(t+72100,m)==Result::FAILED); // millis wraps through zero.
  }
  std::cout << "timeout recovery policy: all scenarios passed\n";
}

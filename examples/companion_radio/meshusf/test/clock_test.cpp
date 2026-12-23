// Host-side test of when the clock is saved and used (Clock.h). Not part of the firmware
// build. Run from the repo root:
//   c++ -std=c++17 -I examples/companion_radio/meshusf -o /tmp/clock_test \
//       examples/companion_radio/meshusf/test/clock_test.cpp \
//       examples/companion_radio/meshusf/ClockRules.cpp && /tmp/clock_test

#include "Clock.h"
#include "Config.h"
#include <cstdio>
using namespace meshusf;

static int fails = 0;

static void check(const char* what, bool got, bool want) {
  if (got != want) fails++;
  printf("%s  %-60s %s\n", got == want ? "pass" : "FAIL", what, got ? "yes" : "no");
}

int main() {
  const uint32_t NOW = 1797984000;            // 23 Dec 2026
  const uint32_t BUILT_IN = 1715770351;       // where MeshCore starts a clock that was never set
  const uint32_t HOUR = CLOCK_SAVE_EVERY_SECS, FIRST = CLOCK_FIRST_SAVE_SECS;

  check("set: a real time", clockIsSet(NOW), true);
  check("set: MeshCore's built-in start date", clockIsSet(BUILT_IN), false);
  check("set: 0", clockIsSet(0), false);
  check("set: nonsense far in the future", clockIsSet(0xFFFFFFFFu), false);

  check("save: right after power-on", clockSaveDue(FIRST - 1, NOW, 0, false), false);
  check("save: a minute after power-on", clockSaveDue(FIRST, NOW, 0, false), true);
  check("save: also if the saved time is recent", clockSaveDue(FIRST, NOW, NOW - 5, false), true);
  check("save: again a minute later", clockSaveDue(FIRST * 2, NOW + FIRST, NOW, true), false);
  check("save: just under an hour later", clockSaveDue(HOUR, NOW + HOUR - 1, NOW, true), false);
  check("save: an hour later", clockSaveDue(HOUR + FIRST, NOW + HOUR, NOW, true), true);
  check("save: a clock that was never set", clockSaveDue(HOUR, BUILT_IN + HOUR, 0, false), false);
  check("save: a phone moved it forward a day", clockSaveDue(FIRST * 3, NOW + 86400, NOW, true), true);
  check("save: GPS moved it back 2 s", clockSaveDue(FIRST * 3, NOW - 2, NOW, true), false);
  check("save: GPS moved it back a day", clockSaveDue(FIRST * 3, NOW - 86400, NOW, true), true);

  check("use: saved is later than the clock", clockShouldAdopt(NOW - 86400 * 5, NOW), true);
  check("use: saved is the same second", clockShouldAdopt(NOW, NOW), true);
  check("use: saved is older", clockShouldAdopt(NOW, NOW - 1), false);
  check("use: nothing saved", clockShouldAdopt(NOW, 0), false);
  check("use: nothing saved, clock never set", clockShouldAdopt(BUILT_IN, 0), false);
  check("use: clock never set", clockShouldAdopt(BUILT_IN, NOW), true);
  check("use: saved is nonsense", clockShouldAdopt(NOW, 0xFFFFFFFFu), false);

  check("far ahead: same time", clockFarAhead(NOW, NOW), false);
  check("far ahead: radio behind by a week", clockFarAhead(NOW, NOW - 604800), false);
  check("far ahead: radio ahead by 5 min", clockFarAhead(NOW, NOW + 300), false);
  check("far ahead: radio ahead by a day", clockFarAhead(NOW, NOW + 86400), true);

  printf(fails ? "%d FAILED\n" : "all passed\n", fails);
  return fails ? 1 : 0;
}

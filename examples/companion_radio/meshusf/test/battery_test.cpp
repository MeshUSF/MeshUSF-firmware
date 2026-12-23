// Host-side test of the battery level on Home. Not part of the firmware build. Run from the
// repo root:
//   c++ -std=c++17 -I examples/companion_radio/meshusf -o /tmp/battery_test \
//       examples/companion_radio/meshusf/test/battery_test.cpp \
//       examples/companion_radio/meshusf/Battery.cpp && /tmp/battery_test

#include "Battery.h"
#include <cstdio>
#include <vector>
using namespace meshusf;

static int fails = 0;

static void check(const char* what, int got, int want) {
  bool ok = got == want;
  if (!ok) fails++;
  printf("%s  %-52s %d%s%s\n", ok ? "pass" : "FAIL", what, got, ok ? "" : "  wanted ", ok ? "" : std::to_string(want).c_str());
}

static Battery after(std::vector<int> mv) {
  Battery b;
  for (int v : mv) b.add((uint16_t)v);
  return b;
}

int main() {
  check("4.2 V", batteryPercent(4200), 100);
  check("charging, above 4.2 V", batteryPercent(4350), 100);
  check("4.0 V", batteryPercent(4000), 83);
  check("3.6 V", batteryPercent(3600), 50);
  check("3.0 V", batteryPercent(3000), 0);
  check("below 3.0 V", batteryPercent(2500), 0);

  check("nothing read yet", after({}).known(), 0);
  check("a failed reading does not count", after({0, 0}).known(), 0);
  check("first reading shows at once", after({4000}).percent(), 83);
  check("a failed reading keeps the last level", after({4000, 0}).percent(), 83);
  check("one dip while transmitting never shows", after({4000, 4000, 3500, 4000, 4000}).percent(), 83);
  check("two dips in five never show", after({4000, 3500, 4000, 3500, 4000}).milliVolts(), 4000);
  check("a real drop shows", after({4000, 4000, 3700, 3700, 3700}).percent(), 58);

  int flicker = 0;                                     // readings that wobble by one V3 step (18 mV)
  for (int mv = 2990; mv <= 4210; mv++) {
    Battery w = after({mv, mv, mv, mv, mv});
    int changes = 0, last = w.percent();
    for (int i = 0; i < 40; i++) {
      w.add((uint16_t)(i % 2 ? mv : mv + 18));
      if (w.percent() != last) changes++;
      last = w.percent();
    }
    if (changes > 1) flicker++;                        // reaching 0 or 100 once is fine
  }
  check("a wobble of one step never flickers, at any voltage", flicker, 0);

  Battery b = after({4000});
  for (int mv = 4000; mv >= 3000; mv--) b.add((uint16_t)mv);
  for (int i = 0; i < 5; i++) b.add(3000);
  check("slow discharge ends at 0", b.percent(), 0);
  for (int mv = 3000; mv <= 4200; mv++) b.add((uint16_t)mv);
  for (int i = 0; i < 5; i++) b.add(4200);
  check("slow charge ends at 100", b.percent(), 100);

  check("low", after({BATTERY_LOW_MV - 1}).low(), 1);
  check("not low", after({BATTERY_LOW_MV}).low(), 0);
  check("not low before the first reading", after({}).low(), 0);
  check("one dip is not low", after({3700, 3700, 3400}).low(), 0);

  Battery c = after({3600, 3600, 3600, 3600, 3600});   // the charger is plugged in
  c.reset();
  check("after a reset there is no level", c.known(), 0);
  c.add(4100);
  check("...and the next reading shows at once", c.percent(), 92);

  printf(fails ? "%d FAILED\n" : "all passed\n", fails);
  return fails ? 1 : 0;
}

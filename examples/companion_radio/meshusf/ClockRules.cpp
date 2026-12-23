// When to save and use the clock. No MeshCore or Arduino here, so test/clock_test.cpp can run
// it on a computer.

#include "Clock.h"
#include "Config.h"

namespace meshusf {

static constexpr uint32_t YEAR_2025 = 1735689600UL;   // earlier or later than these: not a real time
static constexpr uint32_t YEAR_2100 = 4102444800UL;

bool clockIsSet(uint32_t t) { return t >= YEAR_2025 && t < YEAR_2100; }

bool clockSaveDue(uint32_t uptime, uint32_t clock_now, uint32_t saved, bool saved_since_boot) {
  if (!clockIsSet(clock_now)) return false;   // nothing worth keeping
  if (uptime < CLOCK_FIRST_SAVE_SECS) return false;
  if (!saved_since_boot) return true;        // so a restart never repeats the same minutes
  if (clock_now < saved) return saved - clock_now > CLOCK_FIRST_SAVE_SECS;   // GPS set it back
  return clock_now - saved >= CLOCK_SAVE_EVERY_SECS;
}

bool clockShouldAdopt(uint32_t clock_now, uint32_t saved) {
  return clockIsSet(saved) && saved >= clock_now;
}

bool clockFarAhead(uint32_t phone, uint32_t radio) {
  return radio > phone && radio - phone > CLOCK_AHEAD_LIMIT_SECS;
}

}  // namespace meshusf

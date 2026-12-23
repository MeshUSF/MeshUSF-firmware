#include "Battery.h"

namespace meshusf {

int batteryPercent(uint16_t mv) {
  int range = BATTERY_FULL_MV - BATTERY_EMPTY_MV;
  int pct = ((int)mv - BATTERY_EMPTY_MV) * 100;
  pct = (pct + range / 2) / range;   // rounded, like the phone app
  if (mv <= BATTERY_EMPTY_MV) return 0;
  return pct > 100 ? 100 : pct;
}

void Battery::add(uint16_t mv) {
  if (mv == 0) return;
  bool first = _count == 0;
  _mv[_next] = mv;
  _next = (_next + 1) % KEEP;
  if (_count < KEEP) _count++;

  int pct = batteryPercent(milliVolts());
  int change = pct - _shown;
  if (first || change >= 3 || change <= -3 || pct == 0 || pct == 100) _shown = pct;
}

uint16_t Battery::milliVolts() const {
  uint16_t sorted[KEEP];
  for (int i = 0; i < _count; i++) {   // insertion sort: at most 5 values
    uint16_t v = _mv[i];
    int j = i;
    for (; j > 0 && sorted[j - 1] > v; j--) sorted[j] = sorted[j - 1];
    sorted[j] = v;
  }
  return _count > 0 ? sorted[_count / 2] : 0;
}

}  // namespace meshusf

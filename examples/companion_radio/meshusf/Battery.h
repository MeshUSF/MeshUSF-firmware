#pragma once

// MeshUSF battery level, shown on Home. No Arduino or MeshCore here, so test/battery_test.cpp
// can run it on a computer.

#include <stdint.h>
#include "Config.h"

namespace meshusf {

// Percent for a voltage: 3.0 V = 0, 4.2 V = 100. The same simple formula as MeshCore's own
// screen and the phone app, so they all show about the same number. It reads high once a battery
// is nearly empty, which is why Battery::low() goes by the voltage instead.
int batteryPercent(uint16_t mv);

class Battery {
  static constexpr int KEEP = 5;
  uint16_t _mv[KEEP];
  uint8_t _count = 0;
  uint8_t _next = 0;
  int _shown = 0;

public:
  // Add a reading. 0 means it could not be read, and is ignored.
  void add(uint16_t mv);

  // Forget old readings, so the next one shows at once (the charger was plugged in or out).
  void reset() { _count = 0; _next = 0; }

  bool known() const { return _count > 0; }

  // The middle one of the last few readings: one odd reading, such as the dip while the radio
  // transmits, never shows.
  uint16_t milliVolts() const;

  // Moves in steps of at least 3. The V3 measures in steps worth almost 2, so anything less
  // would flicker between two numbers.
  int percent() const { return _shown; }

  bool low() const { return known() && milliVolts() < BATTERY_LOW_MV; }
};

}  // namespace meshusf

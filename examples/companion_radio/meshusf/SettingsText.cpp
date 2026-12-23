// Settings to and from text. No MeshCore or Arduino here, so test/settings_test.cpp can
// run it on a computer.

#include "Settings.h"
#include "Channels.h"
#include <stdio.h>

namespace meshusf {

void encodeSettings(const UiSettings& s, char* buf, int len) {
  int idx = s.timeout_idx < SCREEN_TIMEOUT_COUNT ? s.timeout_idx : SCREEN_TIMEOUT_DEFAULT_IDX;
  int n = snprintf(buf, len, "c%ut%uw%ua%u", (unsigned)s.default_channel, (unsigned)SCREEN_TIMEOUT_SECS[idx],
                   s.cancel_window ? 1u : 0u, s.auto_location ? 1u : 0u);
  if (s.channel_tag != 0 && n > 0 && n < len) snprintf(buf + n, len - n, "k%lu", (unsigned long)s.channel_tag);
}

// Reads "<letter><number>" at *p and moves past it. False if it is not there.
static bool field(const char*& p, char letter, uint32_t max, uint32_t& value) {
  if (*p != letter || p[1] < '0' || p[1] > '9') return false;
  uint32_t v = 0;
  for (p++; *p >= '0' && *p <= '9'; p++) {
    if (v <= max) v = v * 10 + (uint32_t)(*p - '0');   // stops growing once out of range
  }
  if (v > max) return false;
  value = v;
  return true;
}

void decodeSettings(const char* text, UiSettings& s) {
  const char* p = text;
  uint32_t v;
  if (field(p, 'c', 254, v)) s.default_channel = (uint8_t)v;   // 255 is NO_CHANNEL
  if (field(p, 't', 65535, v)) {
    for (int i = 0; i < SCREEN_TIMEOUT_COUNT; i++) {
      if (SCREEN_TIMEOUT_SECS[i] == v) s.timeout_idx = (uint8_t)i;
    }
  }
  if (field(p, 'w', 1, v)) s.cancel_window = v != 0;
  if (field(p, 'a', 1, v)) s.auto_location = v != 0;
  if (field(p, 'k', CHANNEL_TAG_MAX, v)) s.channel_tag = v;   // not in settings saved before it was added
}

}  // namespace meshusf

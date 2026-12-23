// Host-side test of how MeshUSF settings are written and read back. Not part of the
// firmware build. Run from the repo root:
//   c++ -std=c++17 -I examples/companion_radio/meshusf -o /tmp/settings_test \
//       examples/companion_radio/meshusf/test/settings_test.cpp \
//       examples/companion_radio/meshusf/SettingsText.cpp \
//       examples/companion_radio/meshusf/ChannelTag.cpp && /tmp/settings_test

#include "Settings.h"
#include "Channels.h"
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
using namespace meshusf;

static int fails = 0;

static std::string show(const UiSettings& s) {
  char b[SETTINGS_TEXT_LEN];
  encodeSettings(s, b, sizeof(b));
  return b;
}

static void check(const char* what, const std::string& got, const std::string& want) {
  bool ok = got == want;
  if (!ok) fails++;
  printf("%s  %-34s %s%s%s\n", ok ? "pass" : "FAIL", what, got.c_str(), ok ? "" : "  wanted ", ok ? "" : want.c_str());
}

static std::string read(const char* text) {
  UiSettings s;
  decodeSettings(text, s);
  return show(s);
}

int main() {
  check("defaults", show(UiSettings()), "c0t30w1a0");

  int bad = 0, n = 0;   // every combination comes back unchanged
  for (int c = 0; c < 255; c++)
    for (int t = 0; t < SCREEN_TIMEOUT_COUNT; t++)
      for (int w = 0; w < 2; w++)
        for (int a = 0; a < 2; a++)
          for (uint32_t k : {0u, 1u, 4660u, (unsigned)CHANNEL_TAG_MAX}) {
            UiSettings s, r;
            s.default_channel = c; s.timeout_idx = t; s.cancel_window = w; s.auto_location = a; s.channel_tag = k;
            decodeSettings(show(s).c_str(), r);
            n++;
            if (r.default_channel != c || r.timeout_idx != t || r.cancel_window != (w != 0)
                || r.auto_location != (a != 0) || r.channel_tag != k) bad++;
          }
  check("every combination round-trips", std::to_string(n - bad) + "/" + std::to_string(n), "20400/20400");

  UiSettings longest;
  longest.default_channel = 255; longest.timeout_idx = SCREEN_TIMEOUT_COUNT - 1; longest.auto_location = true;
  longest.channel_tag = CHANNEL_TAG_MAX;
  check("longest text fits", show(longest).size() < SETTINGS_TEXT_LEN - 1 ? "yes" : "no", "yes");

  check("empty: defaults", read(""), "c0t30w1a0");
  check("not ours: defaults", read("hello"), "c0t30w1a0");
  check("cut short: rest are defaults", read("c3t60"), "c3t60w1a0");
  check("timeout no longer offered", read("c3t45w0a1"), "c3t30w0a1");
  check("channel out of range", read("c255t60w0a1"), "c0t60w0a1");
  check("huge number does not wrap", read("c4294967299t60w0a1"), "c0t60w0a1");
  check("letter without a number", read("ct60w0a1"), "c0t30w1a0");
  check("switch value out of range", read("c1t60w7a1"), "c1t60w1a1");
  check("later version added a field", read("c1t60w0a1z9"), "c1t60w0a1");
  check("saved before the channel tag", read("c1t60w0a1"), "c1t60w0a1");
  check("channel tag", read("c1t60w0a1k1234567"), "c1t60w0a1k1234567");
  check("channel tag out of range", read("c1t60w0a1k99999999"), "c1t60w0a1");

  std::set<uint32_t> tags;   // channel keys that differ in one bit get different tags
  uint8_t key[32] = {0};
  tags.insert(tagForKey(key, sizeof(key)));
  for (int bit = 0; bit < 128; bit++) {
    memset(key, 0, sizeof(key));
    key[bit / 8] = (uint8_t)(1 << (bit % 8));
    tags.insert(tagForKey(key, sizeof(key)));
  }
  check("one bit of key changes the tag", std::to_string(tags.size()), "129");
  check("tag is never 0 or too big", *tags.begin() > 0 && *tags.rbegin() <= CHANNEL_TAG_MAX ? "yes" : "no", "yes");

  printf(fails ? "%d FAILED\n" : "all passed\n", fails);
  return fails ? 1 : 0;
}

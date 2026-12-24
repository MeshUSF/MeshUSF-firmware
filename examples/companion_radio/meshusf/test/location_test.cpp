// Host-side test of which position is sent, how it is worded, when Auto posts it, and when it goes
// to flash (Location.h). Not part of the firmware build. Run from the repo root:
//   c++ -std=c++17 -I examples/companion_radio/meshusf -o /tmp/location_test \
//       examples/companion_radio/meshusf/test/location_test.cpp \
//       examples/companion_radio/meshusf/LocationRules.cpp \
//       examples/companion_radio/meshusf/Format.cpp && /tmp/location_test

#include "Location.h"
#include "Config.h"
#include <cstdio>
#include <string>
using namespace meshusf;

static int fails = 0;

static void check(const char* what, const std::string& got, const std::string& want) {
  bool ok = got == want;
  if (!ok) fails++;
  printf("%s  %-46s %s%s%s\n", ok ? "pass" : "FAIL", what, got.c_str(), ok ? "" : "  wanted ", ok ? "" : want.c_str());
}
static void check(const char* what, bool got, bool want) { check(what, std::string(got ? "yes" : "no"), std::string(want ? "yes" : "no")); }

static const uint32_t NOW = 1000000;   // seconds since power-on
static Fix ago(double lat, double lon, uint32_t secs) { Fix f; f.known = true; f.lat = lat; f.lon = lon; f.at = NOW - secs; return f; }

static std::string on_air(const Fix& gps, const Fix& phone, bool connected, double slat = 0, double slon = 0, bool automatic = false) {
  Position p = choosePosition(gps, phone, connected, slat, slon, NOW);
  if (p.source == LocSource::NONE) return "nothing";
  char b[POSITION_TEXT_LEN];
  positionText(p, automatic, b, sizeof(b));
  return b;
}
static std::string on_screen(const Fix& gps, const Fix& phone, bool connected, double slat = 0, double slon = 0) {
  char b[24];
  describePosition(choosePosition(gps, phone, connected, slat, slon, NOW), b, sizeof(b));
  return b;
}

int main() {
  const Fix none;
  check("nothing at all", on_air(none, none, false), "nothing");
  check("  on screen", on_screen(none, none, false), "No location set");
  check("only a saved one", on_air(none, none, true, 28.06, -82.41), "POS 28.06000,-82.41000 (saved, may be old)");
  check("  on screen", on_screen(none, none, true, 28.06, -82.41), "Saved, may be old");

  check("GPS now", on_air(ago(1, 2, 0), none, false), "POS 1.00000,2.00000 (GPS)");
  check("  on screen", on_screen(ago(1, 2, 0), none, false), "GPS location");
  check("GPS, 2 min", on_air(ago(1, 2, POSITION_LIVE_SECS), none, false), "POS 1.00000,2.00000 (GPS)");
  check("GPS, a second more", on_air(ago(1, 2, POSITION_LIVE_SECS + 1), none, false), "POS 1.00000,2.00000 (GPS, 2m ago)");
  check("  on screen", on_screen(ago(1, 2, POSITION_LIVE_SECS + 1), none, false), "GPS, 2m ago");
  check("GPS, 3 hours", on_air(ago(1, 2, 3 * 3600), none, false), "POS 1.00000,2.00000 (GPS, 3h ago)");

  check("phone connected, 15 min", on_air(none, ago(3, 4, PHONE_LIVE_SECS), true), "POS 3.00000,4.00000 (phone)");
  check("  on screen", on_screen(none, ago(3, 4, PHONE_LIVE_SECS), true), "Phone location");
  check("phone connected, silent for longer", on_air(none, ago(3, 4, PHONE_LIVE_SECS + 60), true), "POS 3.00000,4.00000 (phone, 16m ago)");
  check("phone gone a minute ago", on_air(none, ago(3, 4, 60), false), "POS 3.00000,4.00000 (phone)");
  check("phone gone 5 min ago", on_air(none, ago(3, 4, 300), false), "POS 3.00000,4.00000 (phone, 5m ago)");
  check("phone gone 2 days ago", on_air(none, ago(3, 4, 2 * 86400), false), "POS 3.00000,4.00000 (phone, 2d ago)");

  check("both now: GPS", on_air(ago(1, 2, 5), ago(3, 4, 1), true), "POS 1.00000,2.00000 (GPS)");
  check("GPS lost, phone now: phone", on_air(ago(1, 2, 600), ago(3, 4, 5), true), "POS 3.00000,4.00000 (phone)");
  check("both old: GPS is newer", on_air(ago(1, 2, 1000), ago(3, 4, 2000), false), "POS 1.00000,2.00000 (GPS, 16m ago)");
  check("both old: phone is newer", on_air(ago(1, 2, 2000), ago(3, 4, 1000), false), "POS 3.00000,4.00000 (phone, 16m ago)");
  check("an old one beats the saved one", on_air(none, ago(3, 4, 90000), false, 28, -82), "POS 3.00000,4.00000 (phone, 1d ago)");

  check("rounded to 5 decimals", on_air(ago(28.064149, -82.413355, 0), none, false), "POS 28.06415,-82.41336 (GPS)");
  check("small and negative", on_air(ago(-0.000012, 0.5, 0), none, false), "POS -0.00001,0.50000 (GPS)");
  check("on the equator is a real place", on_air(ago(0, 7.5, 0), none, false), "POS 0.00000,7.50000 (GPS)");
  check("longest text fits", on_air(none, ago(-89.99999, -179.99999, 400 * 86400), false), "POS -89.99999,-179.99999 (phone, 400d ago)");
  check("longest text, saved", on_air(none, none, false, -89.99999, -179.99999), "POS -89.99999,-179.99999 (saved, may be old)");

  // Posts made by Auto say so
  check("Auto, GPS now", on_air(ago(1, 2, 0), none, false, 0, 0, true), "POS 1.00000,2.00000 (GPS, auto)");
  check("Auto, phone 2 h ago", on_air(none, ago(3, 4, 7200), false, 0, 0, true), "POS 3.00000,4.00000 (phone, 2h ago, auto)");
  std::string longest = on_air(none, none, false, -89.99999, -179.99999, true);
  check("Auto, longest text", longest, "POS -89.99999,-179.99999 (saved, may be old, auto)");
  check("  it fits", longest.size() < POSITION_TEXT_LEN - 1, true);
  check("  and is known as one", isAutoPosition(longest.c_str()), true);
  check("one sent by hand is not", isAutoPosition("POS 1.00000,2.00000 (GPS)"), false);
  check("other text is not", isAutoPosition("Engine (manual, auto)") || isAutoPosition("") || isAutoPosition("POS "), false);

  // When Auto posts
  const uint32_t TEN = AUTO_LOCATION_SECS;
  AutoTimer a;
  check("auto: just turned on, never posted: now", a.due(500), true);
  a.sent(500);
  check("auto: then not again", a.due(501), false);
  check("auto: off and on 3 min later: 7 min left", (a.turnedOff(), (int)a.secsLeft(680) == (int)TEN - 180), true);
  check("auto: due after 10 min", !a.due(500 + TEN - 1) && a.due(500 + TEN), true);
  a.notSent(500 + TEN);
  check("auto: no location: says so", a.failing(), true);
  check("auto: tries again soon, not at once", !a.due(501 + TEN) && a.due(500 + TEN + AUTO_RETRY_SECS), true);
  a.sent(520 + TEN);
  check("auto: went out: fine again", !a.failing() && !a.due(521 + TEN) && a.due(520 + 2 * TEN), true);
  a.sent(700 + 2 * TEN);
  check("auto: one sent by hand counts too", a.due(520 + 3 * TEN), false);
  AutoTimer b;
  b.powerOn(3);
  check("auto: left on: first one after a full 10 min", !b.due(3 + TEN - 1) && b.due(3 + TEN), true);
  b.powerOn(3);
  b.turnedOff();
  check("auto: off and on after power-on does not hurry it", b.due(20), false);

  PhoneSaver s;
  s.begin(28.06, -82.41);
  check("saver: same place as in flash", s.writeNow(28.06, -82.41, 10), false);
  check("saver: 5 m away", s.writeNow(28.06005, -82.41, 20), false);
  check("saver: 100 m away", s.writeNow(28.061, -82.41, 30), true);
  s.written(28.061, -82.41, 30);
  check("saver: moved again too soon", s.writeNow(28.062, -82.41, 60), false);
  check("saver: it waits", s.waiting(), true);
  check("saver: not due yet", s.due(30 + PHONE_SAVE_EVERY_SECS - 1), false);
  check("saver: due after 10 min", s.due(30 + PHONE_SAVE_EVERY_SECS), true);
  s.written(28.062, -82.41, 700);
  check("saver: nothing waits after that", s.waiting(), false);
  s.writeNow(28.063, -82.41, 710);
  s.writeNow(28.062, -82.41, 720);
  check("saver: went back where it was: nothing to do", s.waiting(), false);
  check("saver: phone clears it", s.writeNow(0, 0, 2000), true);
  s.written(0, 0, 2000);
  check("saver: clears it again", s.writeNow(0, 0, 9000), false);
  check("saver: set next to 0,0 is still a change", s.writeNow(0.00001, 0, 9000), true);

  printf(fails ? "%d FAILED\n" : "all passed\n", fails);
  return fails ? 1 : 0;
}

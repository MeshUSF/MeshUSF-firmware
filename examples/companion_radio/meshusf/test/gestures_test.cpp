// Host-side test of the MeshUSF gesture detector. Not part of the firmware build
// (the MeshUSF envs only compile meshusf/*.cpp, not this folder).
//
// Run from the repo root:
//   c++ -std=c++17 -I examples/companion_radio/meshusf -o /tmp/gestures_test \
//       examples/companion_radio/meshusf/test/gestures_test.cpp \
//       examples/companion_radio/meshusf/Gestures.cpp && /tmp/gestures_test
//
// Each script is a list of (button level, milliseconds), simulated in 1 ms steps.
// Event times are ms from the start; every press and release lands DEBOUNCE_MS late.
// Expected times are computed from Config.h, so the test follows the settings.

#include "Gestures.h"
#include "Config.h"
#include <cstdio>
#include <string>
#include <vector>
using namespace meshusf;

static const char* name(Gesture g) {
  switch (g) {
    case Gesture::DOWN: return "DOWN";
    case Gesture::SHORT: return "SHORT";
    case Gesture::SELECT: return "SELECT";
    case Gesture::BACK: return "BACK";
    default: return "";
  }
}

static std::string run(std::vector<std::pair<int, int>> script, bool back = true, int swallow_at = -1) {
  Gestures g;
  g.setBackEnabled(back);
  std::string out;
  uint32_t t = 1000;
  for (auto& s : script) {
    for (int i = 0; i < s.second; i++, t++) {
      Gesture e = g.update(t, s.first);
      if (e != Gesture::NONE) {
        out += std::string(name(e)) + "@" + std::to_string(t - 1000) + " ";
        if (e == Gesture::DOWN && (int)(t - 1000) == swallow_at) g.swallow();
      }
    }
  }
  return out;
}

static std::string at(uint32_t ms) { return std::to_string(ms); }

static int fails = 0;
static void check(const char* what, std::string got, std::string want) {
  bool ok = got == want;
  if (!ok) fails++;
  printf("%s %-30s got: %s%s\n", ok ? "PASS" : "FAIL", what, got.c_str(), ok ? "" : (" want: " + want).c_str());
}

int main() {
  const uint32_t DB = DEBOUNCE_MS;
  const uint32_t S = SELECT_HOLD_MS, B = BACK_HOLD_MS;
  const uint32_t P = 10 + DB;   // press starts at 10 ms, seen after debounce

  check("tap = instant short", run({{0, 10}, {1, 100}, {0, 600}}), "DOWN@" + at(P) + " SHORT@" + at(110 + DB) + " ");
  check("fast taps = two shorts", run({{0, 10}, {1, 80}, {0, 100}, {1, 80}, {0, 600}}),
        "DOWN@" + at(P) + " SHORT@" + at(90 + DB) + " DOWN@" + at(190 + DB) + " SHORT@" + at(270 + DB) + " ");
  check("let go just before 1 s = short", run({{0, 10}, {1, (int)S - 100}, {0, 600}}),
        "DOWN@" + at(P) + " SHORT@" + at(10 + S - 100 + DB) + " ");
  check("hold 1.3 s, let go = select", run({{0, 10}, {1, (int)S + 300}, {0, 600}}),
        "DOWN@" + at(P) + " SELECT@" + at(10 + S + 300 + DB) + " ");
  check("hold to 2 s = back, release ignored", run({{0, 10}, {1, (int)B + 500}, {0, 600}}),
        "DOWN@" + at(P) + " BACK@" + at(P + B) + " ");
  check("no back here: long hold = select", run({{0, 10}, {1, (int)B + 500}, {0, 600}}, false),
        "DOWN@" + at(P) + " SELECT@" + at(10 + B + 500 + DB) + " ");
  {
    std::vector<std::pair<int, int>> b = {{0, 10}};
    for (int i = 0; i < 6; i++) { b.push_back({1, 3}); b.push_back({0, 3}); }
    b.push_back({1, 100});
    b.push_back({0, 600});
    check("bouncy press = one tap", run(b), "DOWN@" + at(46 + DB) + " SHORT@" + at(146 + DB) + " ");
  }
  check("swallowed wake press", run({{0, 10}, {1, 100}, {0, 600}}, true, (int)P), "DOWN@" + at(P) + " ");
  check("swallowed long hold", run({{0, 10}, {1, (int)B + 500}, {0, 600}}, true, (int)P), "DOWN@" + at(P) + " ");

  // Hold bar: nothing for the first FILL_BAR_DELAY_MS, then stage 1 toward select,
  // then stage 2 toward back (or full when this screen has no back).
  for (int back = 1; back >= 0; back--) {
    Gestures g;
    g.setBackEnabled(back);
    uint32_t t = 1000;
    for (int i = 0; i < 10; i++) g.update(t++, 0);
    HoldState h100 = {}, hMid1 = {}, hMid2 = {};
    for (uint32_t i = 0; i < B - 50; i++, t++) {
      g.update(t, 1);
      uint32_t held = t - 1000 - 10 - DB;
      if (held == 100) h100 = g.hold(t);
      if (held == S / 2) hMid1 = g.hold(t);
      if (held == S + (B - S) / 2) hMid2 = g.hold(t);
    }
    bool ok = h100.stage == 0 && hMid1.stage == 1 && hMid1.fraction > 0.45f && hMid1.fraction < 0.55f &&
              hMid2.stage == 2 && (back ? (hMid2.fraction > 0.45f && hMid2.fraction < 0.55f) : hMid2.fraction == 1.0f);
    if (!ok) fails++;
    printf("%s hold bar (back %s)%*s 100ms=%d  mid1=%d/%.2f  mid2=%d/%.2f\n", ok ? "PASS" : "FAIL",
           back ? "on " : "off", 9, "", h100.stage, hMid1.stage, hMid1.fraction, hMid2.stage, hMid2.fraction);
  }

  printf("%d failures\n", fails);
  return fails;
}

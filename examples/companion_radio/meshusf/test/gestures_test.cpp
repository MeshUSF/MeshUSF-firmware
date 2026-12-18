// Host-side test of the MeshUSF gesture detector. Not part of the firmware build
// (the MeshUSF envs only compile meshusf/*.cpp, not this folder).
//
// Run from the repo root:
//   c++ -std=c++17 -I examples/companion_radio/meshusf -o /tmp/gestures_test \
//       examples/companion_radio/meshusf/test/gestures_test.cpp \
//       examples/companion_radio/meshusf/Gestures.cpp && /tmp/gestures_test
//
// Each script is a list of (button level, milliseconds), simulated in 1 ms steps.
// Event times are ms from the start; DOWN includes the 25 ms debounce.

#include "Gestures.h"
#include "Config.h"
#include <cstdio>
#include <string>
#include <vector>
using namespace meshusf;
static const char* name(Gesture g){switch(g){case Gesture::DOWN:return "DOWN";case Gesture::SHORT:return "SHORT";case Gesture::DOUBLE:return "DOUBLE";case Gesture::LONG:return "LONG";default:return "";}}
// script: list of (level, duration_ms); simulate 1 ms ticks, record events with times
static std::string run(std::vector<std::pair<int,int>> script, Gestures* gp=nullptr, int swallow_at=-1, bool dbl=true){
  Gestures g; if(!gp) gp=&g; gp->setDoubleClick(dbl); std::string out; uint32_t t=1000;
  for(auto& s: script) for(int i=0;i<s.second;i++,t++){ Gesture e=gp->update(t, s.first); if(e!=Gesture::NONE){ out += std::string(name(e))+"@"+std::to_string(t-1000)+" "; if(e==Gesture::DOWN && (int)(t-1000)==swallow_at) gp->swallow(); } }
  return out;
}
static int fails=0;
static void check(const char* what, std::string got, std::string want){ bool ok = got==want; if(!ok) fails++; printf("%s %-28s got: %s%s\n", ok?"PASS":"FAIL", what, got.c_str(), ok?"":(" want: "+want).c_str()); }
static std::string at(uint32_t t){ return std::to_string(t); }
int main(){
  const uint32_t D = DOUBLE_CLICK_MS;   // expected times below follow the setting
  check("single tap", run({{0,10},{1,100},{0,600}}), "DOWN@35 SHORT@" + at(135 + D) + " ");
  check("double tap", run({{0,10},{1,80},{0,100},{1,80},{0,600}}), "DOWN@35 DOWN@215 DOUBLE@295 ");
  check("long press", run({{0,10},{1,1200},{0,600}}), "DOWN@35 LONG@735 ");
  check("tap then hold = long", run({{0,10},{1,80},{0,100},{1,1200},{0,600}}), "DOWN@35 DOWN@215 LONG@915 ");
  check("gap > window = two shorts", run({{0,10},{1,80},{0,400},{1,80},{0,600}}), "DOWN@35 SHORT@" + at(115 + D) + " DOWN@515 SHORT@" + at(595 + D) + " ");
  check("triple = double + short", run({{0,10},{1,60},{0,80},{1,60},{0,80},{1,60},{0,600}}), "DOWN@35 DOWN@175 DOUBLE@235 DOWN@315 SHORT@" + at(375 + D) + " ");
  { std::vector<std::pair<int,int>> b={{0,10}}; for(int i=0;i<6;i++){b.push_back({1,3});b.push_back({0,3});} b.push_back({1,100}); b.push_back({0,600});
    check("bouncy press = one tap", run(b), "DOWN@71 SHORT@" + at(171 + D) + " "); }
  check("swallowed wake press", run({{0,10},{1,100},{0,600}}, nullptr, 35), "DOWN@35 ");
  check("swallowed long hold", run({{0,10},{1,1200},{0,600}}, nullptr, 35), "DOWN@35 ");
  // double click turned off (Home, full text): taps are instant SHORTs, never DOUBLE
  check("no-double: tap is instant", run({{0,10},{1,100},{0,600}}, nullptr, -1, false), "DOWN@35 SHORT@135 ");
  check("no-double: fast taps = 2 shorts", run({{0,10},{1,80},{0,100},{1,80},{0,600}}, nullptr, -1, false), "DOWN@35 SHORT@115 DOWN@215 SHORT@295 ");
  check("no-double: long still works", run({{0,10},{1,1200},{0,600}}, nullptr, -1, false), "DOWN@35 LONG@735 ");
  // hold progress
  Gestures g; uint32_t t=1000; for(int i=0;i<10;i++) g.update(t++,0);
  float p100=0,p400=0,p800=0; for(int i=0;i<900;i++){ g.update(t,1); int held=(int)(t-1000)-10-25; if(held==100)p100=g.holdProgress(t); if(held==400)p400=g.holdProgress(t); if(held==650)p800=g.holdProgress(t); t++; }
  printf("%s hold progress 100ms=%.2f 400ms=%.2f 650ms=%.2f\n", (p100<0 && p400>0.5f&&p400<0.65f && p800>0.9f)?"PASS":"FAIL", p100,p400,p800);
  printf("%d failures\n", fails); return fails;
}

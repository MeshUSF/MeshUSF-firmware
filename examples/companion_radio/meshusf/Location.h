#pragma once

// MeshUSF location: every GPS and position decision lives here (PLAN.md Phase 4 and
// Addendum 24, 25 and 32).
//
// Where a position comes from, in priority order:
//   1. GPS      - the radio's own GPS (T114), if it worked one out in the last 2 minutes.
//                 GPS is turned on at boot.
//   2. PHONE    - the location a connected phone app gave this radio over Bluetooth
//                 (CMD_SET_ADVERT_LATLON). The MeshUSF client sends the phone's position by
//                 itself while connected, and repeats it when the phone is not moving.
//   3. Whichever of those two is the most recent, however old, with its age.
//   4. SAVED    - the node's stored location from before this power-on.
//   5. NONE     - no location at all: nothing is sent.
//
// A position is posted as "POS <lat>,<lon> (<source>)" with 5 decimals, for example
// "POS 28.06410,-82.41330 (GPS)" or "(phone, 2h ago)" or "(saved, may be old)", so nobody
// takes an old position for a live one. Posts made by Auto say that too: "(GPS, auto)". They go
// through the same send path as the canned codes (so they also show as yours in Chat and in the
// app). No extra advert is sent.

#include <stdint.h>
#include "Send.h"

class MyMesh;

namespace meshusf {

enum class LocSource : uint8_t { NONE, GPS, PHONE, SAVED };

struct Position {
  LocSource source = LocSource::NONE;
  double lat = 0.0;
  double lon = 0.0;
  bool live = false;        // GPS and PHONE: current, so no age is shown
  uint32_t age_secs = 0;    // GPS and PHONE: how long ago it was measured. Unknown for SAVED
};

void locationBegin(MyMesh* mesh);

// Call once per loop pass. `idle` is false while the button is in use (see clockLoop()).
void locationLoop(bool idle);

// Write a phone location that is not in flash yet (about to power off).
void locationSave();

Position currentPosition();

// For the screen: "GPS location", "Phone, 2h ago", "Saved, may be old", "No location set"
void describePosition(const Position& p, char* buf, int len);

// Send the current position on channel_idx. `used` reports which position was sent. `automatic`:
// by Auto, not by hand. Returns SendResult::NO_LOCATION when there is none.
SendResult sendPosition(int channel_idx, bool automatic, Position& used);

// --- the rules on their own, for test/location_test.cpp ---

constexpr int POSITION_TEXT_LEN = 64;

// A position and when it was measured (uptimeSecs()).
struct Fix {
  bool known = false;
  double lat = 0.0;
  double lon = 0.0;
  uint32_t at = 0;
};

Position choosePosition(const Fix& gps, const Fix& phone, bool phone_connected,
                        double saved_lat, double saved_lon, uint32_t uptime);

// The message that goes on air. buf should hold POSITION_TEXT_LEN bytes.
void positionText(const Position& p, bool automatic, char* buf, int len);

// Was this message posted by Auto? Chat keeps only one row per person for those (Inbox.h).
bool isAutoPosition(const char* text);

// When Auto posts. The 10 minutes count from the last location that really went out, by Auto or
// by hand, so turning Auto off and on does not post again. A post that cannot go out (no location
// yet, no channel) is tried again every few seconds, so it follows as soon as it can.
class AutoTimer {
  uint32_t _last = 0;        // when one last went out (uptimeSecs())
  bool _wait = false;        // false: none went out yet, so nothing to wait for
  uint32_t _tried = 0;       // when one last could not go out
  bool _failing = false;

public:
  // Power-on. The last one may have gone out just before the radio was turned off, so wait the
  // full 10 minutes. That also gives GPS or the phone time to give a position.
  void powerOn(uint32_t uptime) { _last = uptime; _wait = true; }

  bool due(uint32_t uptime) const;
  uint32_t secsLeft(uint32_t uptime) const;   // until the next one; 0 when it is due
  bool failing() const { return _failing; }   // the last try did not work

  void sent(uint32_t uptime);
  void notSent(uint32_t uptime);
  void turnedOff() { _failing = false; }
};

// Decides when a location from the phone goes to flash. MeshCore writes every one it is given,
// and the app sends one each time the phone moves and every few minutes when it does not. That
// many writes would wear out the T114's flash, so write only if it moved, and not too often.
class PhoneSaver {
  double _lat = 0.0, _lon = 0.0;   // what is in flash
  uint32_t _written_at = 0;
  bool _written = false;           // written since power-on
  bool _waiting = false;           // moved, but too soon after the last write

  bool soonAfterLast(uint32_t uptime) const;

public:
  void begin(double lat, double lon) { _lat = lat; _lon = lon; }
  bool writeNow(double lat, double lon, uint32_t uptime);   // a new location: write it now?
  bool due(uint32_t uptime) const { return _waiting && !soonAfterLast(uptime); }
  bool waiting() const { return _waiting; }
  void written(double lat, double lon, uint32_t uptime);
};

}  // namespace meshusf

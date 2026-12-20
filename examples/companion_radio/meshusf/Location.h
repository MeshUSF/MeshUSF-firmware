#pragma once

// MeshUSF location: every GPS and position decision lives here (PLAN.md Phase 4).
//
// Where a position comes from, in priority order:
//   1. GPS      - the radio's own GPS has a current fix (T114). GPS is turned on at boot.
//   2. PHONE    - the location the phone app last gave this radio over Bluetooth
//                 (CMD_SET_ADVERT_LATLON) since power-on. The MeshUSF client sends the
//                 phone's position automatically while connected.
//   3. SAVED    - the node's stored location from before this power-on (also set by an app).
//   4. NONE     - no location at all: nothing is sent.
//
// A position is posted as "POS <lat>,<lon>" with 5 decimals on the default channel, through
// the same send path as the canned codes (so it also shows as yours in Chat and in the app).
// Adverts already carry the node's location (sensors.node_lat/lon, which GPS keeps updated),
// so no extra advert is sent.

#include <stdint.h>
#include "Send.h"

class MyMesh;

namespace meshusf {

enum class LocSource : uint8_t { NONE, GPS, PHONE, SAVED };

struct Position {
  LocSource source;
  double lat;
  double lon;
};

void locationBegin(MyMesh* mesh);

Position currentPosition();

// "GPS location", "Phone location", "Saved location", "No location set"
const char* sourceLabel(LocSource source);

// Send "POS lat,lon" on channel_idx. `used` reports which position was sent.
// Returns SendResult::NO_LOCATION when there is none.
SendResult sendPosition(int channel_idx, Position& used);

}  // namespace meshusf

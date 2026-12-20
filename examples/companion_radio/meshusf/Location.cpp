#include "Location.h"
#include "BoardAdapter.h"
#include "MeshUSF.h"
#include "../MyMesh.h"
#include <stdio.h>
#include <stdlib.h>

namespace meshusf {

static MyMesh* g_mesh = NULL;
static bool g_phone_set = false;   // phone app set the location since power-on

void locationBegin(MyMesh* mesh) {
  g_mesh = mesh;
  // "GPS always on for now" (PLAN.md Phase 4). Same call and save as the stock GPS toggle.
  if (mesh != NULL && hw::hasGps() && hw::gpsEnsureOn(mesh->getNodePrefs())) {
    mesh->savePrefs();
  }
}

// Hook from MyMesh's CMD_SET_ADVERT_LATLON handler (declared in MeshUSF.h).
void onPhoneSetLocation() { g_phone_set = true; }

static bool isSet(double lat, double lon) { return !(lat == 0.0 && lon == 0.0); }   // MeshCore: 0,0 = unset

Position currentPosition() {
  Position p = { LocSource::NONE, 0.0, 0.0 };
  if (hw::gpsFix(p.lat, p.lon)) {
    p.source = LocSource::GPS;
    return p;
  }
  hw::savedLocation(p.lat, p.lon);
  if (isSet(p.lat, p.lon)) {
    p.source = g_phone_set ? LocSource::PHONE : LocSource::SAVED;
  }
  return p;
}

const char* sourceLabel(LocSource source) {
  switch (source) {
    case LocSource::GPS:   return "GPS location";
    case LocSource::PHONE: return "Phone location";
    case LocSource::SAVED: return "Saved location";
    default:               return "No location set";
  }
}

// Fixed-point formatting: printf %f is not reliable on every MeshCore platform.
static void formatCoord(char* buf, int len, double v) {
  long scaled = (long)(v * 100000.0 + (v >= 0 ? 0.5 : -0.5));   // 5 decimals, rounded
  unsigned long a = (unsigned long)labs(scaled);
  snprintf(buf, len, "%s%lu.%05lu", scaled < 0 ? "-" : "", a / 100000UL, a % 100000UL);
}

SendResult sendPosition(int channel_idx, Position& used) {
  used = currentPosition();
  if (used.source == LocSource::NONE) return SendResult::NO_LOCATION;

  char lat[16], lon[16], text[40];
  formatCoord(lat, sizeof(lat), used.lat);
  formatCoord(lon, sizeof(lon), used.lon);
  snprintf(text, sizeof(text), "POS %s,%s", lat, lon);
  return sendChannelText(channel_idx, text);
}

}  // namespace meshusf

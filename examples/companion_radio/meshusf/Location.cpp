#include "Location.h"
#include "BoardAdapter.h"
#include "Clock.h"
#include "MeshUSF.h"
#include "../MyMesh.h"

namespace meshusf {

static MyMesh* g_mesh = NULL;
static Fix g_gps;                  // the last GPS position since power-on
static uint32_t g_gps_when = 0;    // its millis() time, to notice the next one
static Fix g_phone;                // the last phone location since power-on
static PhoneSaver g_saver;
static uint32_t g_last_poll = 0;

void locationBegin(MyMesh* mesh) {
  g_mesh = mesh;
  double lat, lon;
  hw::savedLocation(lat, lon);
  g_saver.begin(lat, lon);
  // "GPS always on for now" (PLAN.md Phase 4). Same call and save as the stock GPS toggle.
  if (mesh != NULL && hw::hasGps() && hw::gpsEnsureOn(mesh->getNodePrefs())) {
    mesh->savePrefs();
  }
}

void locationLoop(bool idle) {
  uint32_t uptime = uptimeSecs();
  if (uptime == g_last_poll) return;   // once a second is enough
  g_last_poll = uptime;

  double lat, lon;
  uint32_t when;
  if (hw::gpsLastFix(lat, lon, when) && (!g_gps.known || when != g_gps_when)) {
    g_gps_when = when;
    g_gps.known = true;
    g_gps.lat = lat;
    g_gps.lon = lon;
    g_gps.at = uptime;
  }

  if (idle && g_saver.due(uptime)) locationSave();
}

void locationSave() {
  if (g_mesh == NULL || !g_saver.waiting()) return;
  g_mesh->savePrefs();   // stores the node's location along with the other settings
  // With GPS that is the GPS position, not the phone's. Count the phone's as done all the same,
  // or two positions that never quite agree would mean a write every few minutes for ever.
  g_saver.written(g_phone.lat, g_phone.lon, uptimeSecs());
}

// Hook from MyMesh's CMD_SET_ADVERT_LATLON handler (declared in MeshUSF.h). MeshUSF keeps its
// own copy: on a radio with GPS, MeshCore puts the last GPS position, however old, back over the
// node's location every second.
bool onPhoneSetLocation(double lat, double lon) {
  uint32_t uptime = uptimeSecs();
  g_phone.known = !(lat == 0.0 && lon == 0.0);   // MeshCore: 0,0 = unset
  g_phone.lat = lat;
  g_phone.lon = lon;
  g_phone.at = uptime;
  if (!g_saver.writeNow(lat, lon, uptime)) return false;
  g_saver.written(lat, lon, uptime);
  return true;
}

Position currentPosition() {
  double lat, lon;
  hw::savedLocation(lat, lon);
  return choosePosition(g_gps, g_phone, hw::phoneConnected(), lat, lon, uptimeSecs());
}

SendResult sendPosition(int channel_idx, bool automatic, Position& used) {
  used = currentPosition();
  if (used.source == LocSource::NONE) return SendResult::NO_LOCATION;

  char text[POSITION_TEXT_LEN];
  positionText(used, automatic, text, sizeof(text));
  return sendChannelText(channel_idx, text);
}

}  // namespace meshusf

#include "BoardAdapter.h"
#include <target.h>                         // board, user_btn (per-variant)
#include <helpers/MultiSerialInterface.h>
#include <helpers/CompanionNodePrefs.h>
#include <helpers/sensors/LocationProvider.h>

namespace meshusf {
namespace hw {

static DisplayDriver* g_display = NULL;
static MultiSerialInterface* g_phone = NULL;

void begin(DisplayDriver* display, MultiSerialInterface* phone_link) {
  g_display = display;
  g_phone = phone_link;
  user_btn.begin();   // stock UITask::begin() did this; MeshUSF replaces UITask
}

DisplayDriver* display() { return g_display; }

bool buttonPressed() { return user_btn.isPressed(); }

bool phoneConnected() { return g_phone != NULL && g_phone->isConnected(); }

uint16_t battMilliVolts() { return board.getBattMilliVolts(); }

bool externalPower() { return board.isExternalPowered(); }

void powerOff() { board.powerOff(); }

bool hasGps() {
  SensorManager& s = sensors;
  return s.getLocationProvider() != NULL;   // NULL unless the board has ENV_INCLUDE_GPS
}

bool gpsEnsureOn(NodePrefs* prefs) {
#if ENV_INCLUDE_GPS
  if (prefs == NULL || prefs->getGpsPrefs()->isGpsEnabled()) return false;
  prefs->getGpsPrefs()->setGpsEnabled(sensors, true);   // same call as the stock UI's GPS toggle
  return true;
#else
  return false;
#endif
}

bool gpsFix(double& lat, double& lon) {
  SensorManager& s = sensors;
  LocationProvider* gps = s.getLocationProvider();
  if (gps == NULL || !gps->isGpsOn() || !gps->isValid()) return false;
  lat = ((double)gps->getLatitude()) / 1000000.0;    // micro-degrees
  lon = ((double)gps->getLongitude()) / 1000000.0;
  return true;
}

void savedLocation(double& lat, double& lon) {
  lat = sensors.node_lat;
  lon = sensors.node_lon;
}

}  // namespace hw
}  // namespace meshusf

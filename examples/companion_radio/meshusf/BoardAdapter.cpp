#include "BoardAdapter.h"
#include "ScreenText.h"
#include <target.h>                         // board, user_btn, radio_driver (per-variant)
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

void drawnText(const char* screen_text, char* out, int size) {
#ifdef ST7789   // T114
  toLatin1Utf8(screen_text, out, size);
#else
  toCp437(screen_text, out, size);
#endif
}

static uint32_t g_sim_start = 0, g_sim_ms = 0;

void simulatePress(uint32_t ms) {
  g_sim_start = millis();
  g_sim_ms = ms;
}

bool buttonPressed() {
  if (g_sim_ms != 0) {
    if ((uint32_t)(millis() - g_sim_start) < g_sim_ms) return true;
    g_sim_ms = 0;
  }
  return user_btn.isPressed();
}

bool phoneConnected() { return g_phone != NULL && g_phone->isConnected(); }

void finishToPhone() {
  uint8_t ignored[MAX_FRAME_SIZE + 1];
  if (g_phone != NULL) g_phone->checkRecvFrame(ignored);   // this also sends what waits
}

uint16_t battMilliVolts() { return board.getBattMilliVolts(); }

bool externalPower() { return board.isExternalPowered(); }

bool radioSending() { return !radio_driver.isInRecvMode(); }   // or, for a moment, changing over

void powerOff() { board.powerOff(); }

void reboot() { board.reboot(); }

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

bool gpsLastFix(double& lat, double& lon, uint32_t& when) {
  SensorManager& s = sensors;
  LocationProvider* gps = s.getLocationProvider();
  if (gps == NULL) return false;
  // isValid() is not used: it stays true if the GPS stops talking. The time of the fix does not lie.
  LocationProvider::LastFix fix = gps->getLastFix();
  if (!fix.valid) return false;
  lat = ((double)fix.latitude) / 1000000.0;    // micro-degrees
  lon = ((double)fix.longitude) / 1000000.0;
  when = (uint32_t)fix.acquiredAt;
  return true;
}

void savedLocation(double& lat, double& lon) {
  lat = sensors.node_lat;
  lon = sensors.node_lon;
}

}  // namespace hw
}  // namespace meshusf

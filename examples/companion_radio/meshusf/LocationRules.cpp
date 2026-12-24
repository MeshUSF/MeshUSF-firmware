// Which position to use, how it is worded, when Auto posts it, and when it goes to flash. No
// MeshCore or Arduino here, so test/location_test.cpp can run it on a computer.

#include "Location.h"
#include "Config.h"
#include "Format.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace meshusf {

static bool isSet(double lat, double lon) { return !(lat == 0.0 && lon == 0.0); }   // MeshCore: 0,0 = unset

static Position fromFix(LocSource source, const Fix& f, bool live, uint32_t age) {
  Position p;
  p.source = source;
  p.lat = f.lat;
  p.lon = f.lon;
  p.live = live;
  p.age_secs = age;
  return p;
}

Position choosePosition(const Fix& gps, const Fix& phone, bool phone_connected,
                        double saved_lat, double saved_lon, uint32_t uptime) {
  uint32_t gps_age = uptime - gps.at;
  uint32_t phone_age = uptime - phone.at;
  // A connected phone repeats its position only every few minutes when it is not moving, so an
  // older one still counts as current. Once it has gone, the radio may have moved without it.
  uint32_t phone_limit = phone_connected ? PHONE_LIVE_SECS : POSITION_LIVE_SECS;

  if (gps.known && gps_age <= POSITION_LIVE_SECS) return fromFix(LocSource::GPS, gps, true, gps_age);
  if (phone.known && phone_age <= phone_limit) return fromFix(LocSource::PHONE, phone, true, phone_age);
  if (gps.known && (!phone.known || gps_age <= phone_age)) return fromFix(LocSource::GPS, gps, false, gps_age);
  if (phone.known) return fromFix(LocSource::PHONE, phone, false, phone_age);

  Position p;
  if (isSet(saved_lat, saved_lon)) {
    p.source = LocSource::SAVED;
    p.lat = saved_lat;
    p.lon = saved_lon;
  }
  return p;
}

void describePosition(const Position& p, char* buf, int len) {
  char age[12];
  formatAge(p.age_secs, age, sizeof(age));
  switch (p.source) {
    case LocSource::GPS:
      if (p.live) snprintf(buf, len, "GPS location");
      else snprintf(buf, len, "GPS, %s ago", age);
      break;
    case LocSource::PHONE:
      if (p.live) snprintf(buf, len, "Phone location");
      else snprintf(buf, len, "Phone, %s ago", age);
      break;
    case LocSource::SAVED:
      snprintf(buf, len, "Saved, may be old");
      break;
    default:
      snprintf(buf, len, "No location set");
      break;
  }
}

// Fixed-point formatting: printf %f is not reliable on every MeshCore platform.
static void formatCoord(char* buf, int len, double v) {
  long scaled = (long)(v * 100000.0 + (v >= 0 ? 0.5 : -0.5));   // 5 decimals, rounded
  unsigned long a = (unsigned long)labs(scaled);
  snprintf(buf, len, "%s%lu.%05lu", scaled < 0 ? "-" : "", a / 100000UL, a % 100000UL);
}

static const char AUTO_ENDING[] = ", auto)";

void positionText(const Position& p, bool automatic, char* buf, int len) {
  char lat[16], lon[16], age[12], from[24];
  formatCoord(lat, sizeof(lat), p.lat);
  formatCoord(lon, sizeof(lon), p.lon);
  formatAge(p.age_secs, age, sizeof(age));
  const char* name = p.source == LocSource::GPS ? "GPS" : "phone";
  if (p.source == LocSource::SAVED) snprintf(from, sizeof(from), "saved, may be old");
  else if (p.live) snprintf(from, sizeof(from), "%s", name);
  else snprintf(from, sizeof(from), "%s, %s ago", name, age);
  snprintf(buf, len, "POS %s,%s (%s%s", lat, lon, from, automatic ? AUTO_ENDING : ")");
}

bool isAutoPosition(const char* text) {
  size_t len = strlen(text), ending = strlen(AUTO_ENDING);
  return strncmp(text, "POS ", 4) == 0 && len > ending && strcmp(text + len - ending, AUTO_ENDING) == 0;
}

bool AutoTimer::due(uint32_t uptime) const {
  if (secsLeft(uptime) > 0) return false;
  return !_failing || uptime - _tried >= AUTO_RETRY_SECS;
}

uint32_t AutoTimer::secsLeft(uint32_t uptime) const {
  uint32_t since = uptime - _last;
  return _wait && since < AUTO_LOCATION_SECS ? AUTO_LOCATION_SECS - since : 0;
}

void AutoTimer::sent(uint32_t uptime) {
  _last = uptime;
  _wait = true;
  _failing = false;
}

void AutoTimer::notSent(uint32_t uptime) {
  _tried = uptime;
  _failing = true;
}

// Compared in degrees: a real distance in metres would pull 5 KB of maths code into flash.
static bool moved(double lat1, double lon1, double lat2, double lon2) {
  return fabs(lat2 - lat1) >= PHONE_SAVE_MOVED_DEG || fabs(lon2 - lon1) >= PHONE_SAVE_MOVED_DEG;
}

bool PhoneSaver::soonAfterLast(uint32_t uptime) const {
  return _written && uptime - _written_at < PHONE_SAVE_EVERY_SECS;
}

bool PhoneSaver::writeNow(double lat, double lon, uint32_t uptime) {
  if (isSet(lat, lon) == isSet(_lat, _lon) && !moved(_lat, _lon, lat, lon)) {
    _waiting = false;   // back where flash says it is
    return false;
  }
  _waiting = true;
  return !soonAfterLast(uptime);
}

void PhoneSaver::written(double lat, double lon, uint32_t uptime) {
  _lat = lat;
  _lon = lon;
  _written_at = uptime;
  _written = true;
  _waiting = false;
}

}  // namespace meshusf

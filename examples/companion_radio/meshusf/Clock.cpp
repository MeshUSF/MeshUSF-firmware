#include "Clock.h"
#include "MeshUSF.h"
#include "../MyMesh.h"
#include "../DataStore.h"

namespace meshusf {

// A file of its own, not the settings file: this is rewritten every hour, and losing power in
// the middle must never cost the radio its settings.
static const char CLOCK_FILE[] = "/musf_clock";

struct ClockRecord {
  uint32_t time;
  uint32_t check;   // tells a damaged or half-written file from a good one
};

static uint32_t checkFor(uint32_t t) { return t ^ 0x4D555346UL; }   // "MUSF"

static MyMesh* g_mesh = NULL;
static DataStore* g_store = NULL;
static uint32_t g_saved = 0;           // the time in flash (0 = none)
static bool g_saved_since_boot = false;
static uint32_t g_wrong = 0;           // a phone showed that the clock is wrong: what it said then

static uint32_t g_up_secs = 0, g_up_ms = 0, g_last_ms = 0;

uint32_t uptimeSecs() { return g_up_secs; }

static uint32_t readFile() {
  FILESYSTEM* fs = g_store->getPrimaryFS();
  if (!fs->exists(CLOCK_FILE)) return 0;
  File file = g_store->openRead(CLOCK_FILE);
  if (!file) return 0;
  ClockRecord r = { 0, 0 };
  bool ok = file.read((uint8_t*)&r, sizeof(r)) == (int)sizeof(r) && r.check == checkFor(r.time);
  file.close();
  return ok ? r.time : 0;
}

static void writeFile(uint32_t t) {
  FILESYSTEM* fs = g_store->getPrimaryFS();
#if defined(NRF52_PLATFORM) || defined(STM32_PLATFORM)
  File file = fs->open(CLOCK_FILE, FILE_O_WRITE);   // opens at the end; write over the old time
  if (file) file.seek(0);
#elif defined(RP2040_PLATFORM)
  File file = fs->open(CLOCK_FILE, "w");
#else
  File file = fs->open(CLOCK_FILE, "w", true);
#endif
  if (!file) return;
  ClockRecord r = { t, checkFor(t) };
  file.write((const uint8_t*)&r, sizeof(r));
  file.close();
}

void clockBegin(MyMesh* mesh, DataStore* store) {
  g_mesh = mesh;
  g_store = store;
  g_last_ms = millis();
  g_saved = readFile();
  if (clockShouldAdopt(g_mesh->getRTCClock()->getCurrentTime(), g_saved)) {
    g_mesh->getRTCClock()->setCurrentTime(g_saved + 1);
  }
}

void clockLoop(bool idle) {
  uint32_t ms = millis();
  g_up_ms += ms - g_last_ms;
  g_last_ms = ms;
  if (g_up_ms < 1000) return;   // the rest is only worth doing once a second
  g_up_secs += g_up_ms / 1000;
  g_up_ms %= 1000;

  if (g_mesh == NULL) return;
  uint32_t now = g_mesh->getRTCClock()->getCurrentTime();
  if (now < g_wrong) g_wrong = 0;   // GPS has set it back since
  if (idle && clockSaveDue(g_up_secs, now, g_saved, g_saved_since_boot)) clockSave();
}

void clockSave() {
  if (g_mesh == NULL || g_wrong != 0) return;
  uint32_t now = g_mesh->getRTCClock()->getCurrentTime();
  if (now == g_saved || !clockIsSet(now)) return;
  writeFile(now);
  g_saved = now;
  g_saved_since_boot = true;   // also if the write failed: try again in an hour, not every second
}

// Hook from MyMesh's CMD_SET_DEVICE_TIME handler (declared in MeshUSF.h).
void onPhoneTime(uint32_t phone_time, uint32_t radio_time) {
  g_wrong = clockFarAhead(phone_time, radio_time) ? radio_time : 0;
  if (g_wrong != 0 && g_saved != 0) {
    g_store->getPrimaryFS()->remove(CLOCK_FILE);
    g_saved = 0;
  }
}

}  // namespace meshusf

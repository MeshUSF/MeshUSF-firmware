#include "PhoneQueue.h"
#include "BoardAdapter.h"
#include "../MyMesh.h"
#include "../DataStore.h"

namespace meshusf {

static_assert(QUEUE_FRAME_MAX == MAX_FRAME_SIZE, "PhoneQueue.h must know how long a message can be");

static const char QUEUE_FILE[] = "/musf_queue";
static const char CONTACTS_FILE[] = "/contacts3";        // MeshCore's, see DataStore::saveContacts()
static constexpr int32_t CONTACT_BYTES = 152;            // what one contact takes in it
static constexpr int32_t SPARE_BYTES = 4096;             // for MeshCore's channels and for rounding

static MyMesh* g_mesh = NULL;
static DataStore* g_store = NULL;
static bool g_file = false;              // there is a file in flash
static uint32_t g_saved_sum = 0;         // checksum of the queue at the last save,
static QueueSaved g_saved;               // and what became of it
static bool g_phone_was_here = false;    // connected since then, so it may have some of them

// The T114 has a second, larger file system, where MeshCore keeps the contacts too.
static FILESYSTEM* queueFS() {
  FILESYSTEM* fs = g_store->getSecondaryFS();
  return fs != NULL ? fs : g_store->getPrimaryFS();
}

static File openWrite(FILESYSTEM* fs) {   // same as DataStore's own openWrite()
#if defined(NRF52_PLATFORM) || defined(STM32_PLATFORM)
  fs->remove(QUEUE_FILE);
  return fs->open(QUEUE_FILE, FILE_O_WRITE);
#elif defined(RP2040_PLATFORM)
  return fs->open(QUEUE_FILE, "w");
#else
  return fs->open(QUEUE_FILE, "w", true);
#endif
}

static uint32_t queueSum() {
  uint32_t h = 2166136261UL;
  for (int i = 0; i < g_mesh->getPhoneQueueLen(); i++) {
    int len;
    const uint8_t* frame = g_mesh->getPhoneQueueFrame(i, len);
    h = (h ^ (uint32_t)len) * 16777619UL;
    for (int k = 0; k < len; k++) h = (h ^ frame[k]) * 16777619UL;
  }
  return h;
}

static void removeFile() {
  if (g_file) queueFS()->remove(QUEUE_FILE);
  g_file = false;
}

// Reads the file, and hands its messages to MeshCore if `restore`. Returns how many of them are
// text messages.
static int readFile(bool restore) {
  static QueueReader reader;
  reader = QueueReader();
  File file = g_store->openRead(queueFS(), QUEUE_FILE);
  if (!file) return 0;
  int texts = 0;
  uint8_t buf[64];
  int n;
  while (!reader.damaged() && (n = (int)file.read(buf, sizeof(buf))) > 0) {
    for (int i = 0; i < n; i++) {
      if (!reader.feed(buf[i])) continue;
      if (isTextFrame(reader.frame()[0])) texts++;
      if (restore) g_mesh->restorePhoneQueueFrame(reader.frame(), reader.length());
    }
  }
  file.close();
  return texts;
}

// Free flash, 0 if it cannot be told.
static int32_t freeBytes() {
  int32_t used_kb = (int32_t)g_store->getStorageUsedKb();
#if defined(NRF52_PLATFORM)
  if (used_kb == 0) return 0;   // MeshCore could not count it. (It is never empty: its own files are there.)
#endif
  return ((int32_t)g_store->getStorageTotalKb() - used_kb - 1) * 1024;
}

void phoneQueueBegin(MyMesh* mesh, DataStore* store) {
  g_mesh = mesh;
  g_store = store;
  g_file = queueFS()->exists(QUEUE_FILE);
  // The file stays for now, in case somebody presses RST before the phone has them.
  if (g_file) g_saved.kept = g_saved.waiting = readFile(true);
  g_saved_sum = queueSum();
}

void phoneQueueLoop(bool idle) {
  bool here = hw::phoneConnected();
  if (here) g_phone_was_here = true;
  if (!g_file || !idle) return;
  if (g_mesh->getPhoneQueueLen() == 0) {
    removeFile();           // the phone has them all
  } else if (g_phone_was_here && !here) {
    g_phone_was_here = false;
    phoneQueueSave();       // it may have some: take those out
  }
}

// How big the file may get.
static int32_t roomForFile() {
  int32_t contacts_now = 0;
  if (queueFS()->exists(CONTACTS_FILE)) {
    File file = g_store->openRead(queueFS(), CONTACTS_FILE);
    if (file) {
      contacts_now = (int32_t)file.size();
      file.close();
    }
  }
  int32_t contacts_to_come = (int32_t)MAX_CONTACTS * CONTACT_BYTES - contacts_now;
  int32_t room = freeBytes() - SPARE_BYTES;
  if (contacts_to_come > 0) room -= contacts_to_come + contacts_to_come / 8;   // blocks have some overhead
  return room - room / 8;
}

QueueSaved phoneQueueSave() {
  if (g_mesh == NULL) return QueueSaved();
  uint32_t sum = queueSum();
  if (g_file && sum == g_saved_sum) return g_saved;
  g_saved = QueueSaved();
  g_saved_sum = sum;
  removeFile();
  int count = g_mesh->getPhoneQueueLen();
  if (count == 0) return g_saved;

  int32_t room = roomForFile() - QUEUE_MAGIC_LEN;
  int first = count;   // as many as fit, counting back from the newest
  for (int len; first > 0; first--) {
    g_mesh->getPhoneQueueFrame(first - 1, len);
    room -= len + 3;
    if (room < 0) break;
  }
  for (int i = 0, len; i < count; i++) {
    if (isTextFrame(g_mesh->getPhoneQueueFrame(i, len)[0])) g_saved.waiting++;
  }
  if (first == count) return g_saved;

  File file = openWrite(queueFS());
  if (!file) return g_saved;
  bool ok = file.write((const uint8_t*)QUEUE_MAGIC, QUEUE_MAGIC_LEN) == QUEUE_MAGIC_LEN;
  static uint8_t record[QUEUE_RECORD_MAX];
  for (int i = first; i < count && ok; i++) {
    int len;
    const uint8_t* frame = g_mesh->getPhoneQueueFrame(i, len);
    int n = queueRecord(frame, len, record);
    ok = n == 0 || (int)file.write(record, n) == n;
  }
  file.close();

  g_file = true;
  g_saved.kept = readFile(false);   // what is really there
  return g_saved;
}

}  // namespace meshusf

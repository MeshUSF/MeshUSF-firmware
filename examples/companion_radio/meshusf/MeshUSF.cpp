#include "MeshUSF.h"
#include "../MyMesh.h"
#include "BoardAdapter.h"
#include "MessageStore.h"
#include "StoreListener.h"
#include "SerialConsole.h"
#include "Send.h"
#include "Clock.h"
#include "Location.h"
#include "Settings.h"
#include "Ui.h"
#include <string.h>

namespace meshusf {

// All MeshUSF state is statically allocated here: no malloc/new.
static MessageStore g_store;
static StoreListener g_listener(g_store);
static SerialConsole g_console(g_store);
static Ui g_ui;
static MyMesh* g_mesh = NULL;

static void onStored() { g_ui.onMessageAdded(true); }   // a received message
static void describeState(char* buf, int len) { g_ui.describeState(buf, len); }

void begin(MyMesh& mesh, DataStore& files, DisplayDriver* display, MultiSerialInterface* phone_link) {
  g_mesh = &mesh;
  hw::begin(display, phone_link);
  clockBegin(&mesh, &files);
  sendBegin(&mesh);
  locationBegin(&mesh);
  g_listener.begin(&mesh, onStored);
  settingsBegin(&mesh);
  g_console.begin(&mesh, describeState, onStored);
  g_ui.begin(&g_store, &mesh, mesh.getBLEPin());
  mesh.setListener(&g_listener);
}

void loop() {
  if (g_mesh == NULL) return;
  g_ui.loop();
  clockLoop(g_ui.idle());
  locationLoop(g_ui.idle());
  // CLI Rescue mode reads Serial itself; stay off the port while it is active.
  if (!g_mesh->isCLIRescue()) {
    g_console.loop();
  }
}

MessageStore& store() { return g_store; }

bool hasPendingWork() { return g_mesh != NULL && g_mesh->hasPendingWork(); }

void saveBeforePowerOff() {
  locationSave();
  clockSave();
}

void recordOutgoing(MsgKind kind, uint8_t channel_idx, uint32_t timestamp, const char* to,
                    const char* text) {
  uint32_t now = g_mesh ? g_mesh->getRTCClock()->getCurrentTime() : 0;
  g_store.add(kind, channel_idx, timestamp, now, to, text, true);
  g_ui.onMessageAdded(false);
}

void onPhoneSentChannel(uint8_t channel_idx, uint32_t timestamp, const char* text, int len) {
  char buf[MSG_TEXT_LEN];
  copyUtf8(buf, sizeof(buf), text, len);
  recordOutgoing(MsgKind::CHANNEL, channel_idx, timestamp, "", buf);
}

void onPhoneSentDirect(const char* to_name, bool to_room, uint32_t timestamp, const char* text) {
  // The app resends an unacknowledged DM with the same timestamp; keep only the first.
  for (int i = 0; i < g_store.count() && i < 10; i++) {
    const StoredMsg* m = g_store.get(i);
    if (m->outgoing && m->sender_ts == timestamp && strcmp(m->text, text) == 0) return;
  }
  recordOutgoing(to_room ? MsgKind::ROOM : MsgKind::DM, NO_CHANNEL, timestamp, to_name, text);
}

}  // namespace meshusf

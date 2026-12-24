#include "MeshUSF.h"
#include "../MyMesh.h"
#include "../DataStore.h"
#include "BoardAdapter.h"
#include "Inbox.h"
#include "MessageStore.h"
#include "StoreListener.h"
#include "SerialConsole.h"
#include "Send.h"
#include "Clock.h"
#include "Location.h"
#include "PhoneQueue.h"
#include "Settings.h"
#include "Ui.h"
#include <string.h>

namespace meshusf {

// All MeshUSF state is statically allocated here: no malloc/new.
static MessageStore g_store;
static StoreListener g_listener;
static SerialConsole g_console(g_store);
static Ui g_ui;
static MyMesh* g_mesh = NULL;
static DataStore* g_files = NULL;

static void describeState(char* buf, int len) { g_ui.describeState(buf, len); }

void begin(MyMesh& mesh, DataStore& files, DisplayDriver* display, MultiSerialInterface* phone_link) {
  g_mesh = &mesh;
  g_files = &files;
  hw::begin(display, phone_link);
  clockBegin(&mesh, &files);
  phoneQueueBegin(&mesh, &files);
  sendBegin(&mesh);
  locationBegin(&mesh);
  g_listener.begin(&mesh);
  settingsBegin(&mesh);
  g_console.begin(&mesh, describeState);
  g_ui.begin(&g_store, &mesh, mesh.getBLEPin());
  mesh.setListener(&g_listener);
}

void loop() {
  if (g_mesh == NULL) return;
  g_ui.loop();
  if (allSaved()) hw::finishToPhone();
  // CLI Rescue mode reads Serial itself, and can erase the flash: stay off both while it is active.
  bool rescue = g_mesh->isCLIRescue();
  bool idle = g_ui.idle() && !rescue;
  clockLoop(idle);
  locationLoop(idle);
  phoneQueueLoop(idle);
  if (!rescue) g_console.loop();
}

bool allSaved() { return g_ui.allSaved(); }

void addToChat(const NewMessage& m) {
  g_ui.onStoreChanged(receive(g_store, m, uptimeSecs()));
}

const char* radioName() { return g_mesh != NULL ? g_mesh->getNodeName() : ""; }

bool radioIsNew() {
  if (g_mesh == NULL) return false;
  char made_with[10];   // as in MyMesh::begin()
  mesh::Utils::toHex(made_with, g_mesh->self_id.pub_key, 4);
  return strcmp(g_mesh->getNodeName(), made_with) == 0;
}

bool stillSending() { return g_mesh != NULL && (g_mesh->hasOutbound() || hw::radioSending()); }

QueueSaved saveBeforePowerOff() {
  // Erased in recovery mode (this radio's own key is gone too): it starts from scratch next time, so
  // nothing old may come back.
  mesh::LocalIdentity id;
  if (g_mesh == NULL || !g_files->loadMainIdentity(id)) return QueueSaved();

  g_mesh->saveContactsNow();
  locationSave();
  clockSave();
  return phoneQueueSave();   // last: it goes by the room that is left
}

void onPhoneSentChannel(uint8_t channel_idx, uint32_t timestamp, const char* text, int len) {
  char buf[MSG_TEXT_LEN];
  copyUtf8(buf, sizeof(buf), text, len);
  NewMessage m;
  m.kind = MsgKind::CHANNEL;
  m.channel_idx = channel_idx;
  m.outgoing = true;
  m.sender_ts = timestamp;
  m.text = buf;
  addToChat(m);
}

void onPhoneSentDirect(const char* to_name, bool to_room, uint32_t timestamp, const char* text) {
  NewMessage m;
  m.kind = to_room ? MsgKind::ROOM : MsgKind::DM;
  m.outgoing = true;
  m.sender_ts = timestamp;
  m.sender = to_name;
  m.text = text;
  addToChat(m);
}

}  // namespace meshusf

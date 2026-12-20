#include "MeshUSF.h"
#include "../MyMesh.h"
#include "BoardAdapter.h"
#include "MessageStore.h"
#include "StoreListener.h"
#include "SerialConsole.h"
#include "Send.h"
#include "Ui.h"

namespace meshusf {

// All MeshUSF state is statically allocated here: no malloc/new.
static MessageStore g_store;
static StoreListener g_listener(g_store);
static SerialConsole g_console(g_store);
static Ui g_ui;
static MyMesh* g_mesh = NULL;

static void onStored() { g_ui.onMessageStored(); }

void begin(MyMesh& mesh, DisplayDriver* display, MultiSerialInterface* phone_link) {
  g_mesh = &mesh;
  hw::begin(display, phone_link);
  sendBegin(&mesh);
  g_listener.begin(&mesh, onStored);
  g_console.begin(&mesh);
  g_ui.begin(&g_store, &mesh, mesh.getBLEPin(), FIRMWARE_VERSION);
  mesh.setListener(&g_listener);
}

void loop() {
  if (g_mesh == NULL) return;
  g_ui.loop();
  // CLI Rescue mode reads Serial itself; stay off the port while it is active.
  if (!g_mesh->isCLIRescue()) {
    g_console.loop();
  }
}

MessageStore& store() { return g_store; }

}  // namespace meshusf

#include "MeshUSF.h"
#include "../MyMesh.h"
#include "MessageStore.h"
#include "StoreListener.h"
#include "SerialConsole.h"

namespace meshusf {

// All MeshUSF state is statically allocated here: no malloc/new.
static MessageStore g_store;
static StoreListener g_listener(g_store);
static SerialConsole g_console(g_store);
static MyMesh* g_mesh = NULL;

void begin(MyMesh& mesh, MeshEventListener* next) {
  g_mesh = &mesh;
  g_listener.begin(&mesh, next);
  g_console.begin(&mesh);
  mesh.setListener(&g_listener);
}

void loop() {
  if (g_mesh == NULL) return;
  // CLI Rescue mode reads Serial itself; stay off the port while it is active.
  if (!g_mesh->isCLIRescue()) {
    g_console.loop();
  }
}

MessageStore& store() { return g_store; }

}  // namespace meshusf

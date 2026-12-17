#pragma once

// MeshUSF entry points. These are the only MeshUSF functions stock files call, each from
// a hook marked // MESHUSF and built only when MESHUSF_UI is defined.

#ifndef MESHUSF_UI
  #error "meshusf/ is only built by the MeshUSF envs, which define MESHUSF_UI"
#endif
#ifndef DISPLAY_CLASS
  #error "MeshUSF needs a board with a display (DISPLAY_CLASS)"
#endif

class MyMesh;
class MeshEventListener;

namespace meshusf {

class MessageStore;

// Call once in setup(), after ui_task.begin() and the stock setListener(&ui_task).
// Puts the MeshUSF listener in MyMesh's listener slot and forwards every event to
// `next` (the stock UITask), so the stock UI keeps working.
void begin(MyMesh& mesh, MeshEventListener* next);

// Call once per main loop pass. Never blocks.
void loop();

MessageStore& store();

}  // namespace meshusf

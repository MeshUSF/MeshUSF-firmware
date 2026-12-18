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
class DisplayDriver;
class MultiSerialInterface;

namespace meshusf {

class MessageStore;

// Call once in setup(), in place of the stock ui_task.begin() and setListener(&ui_task).
// Takes over the display and the user button, and puts the MeshUSF listener in MyMesh's
// listener slot. `display` may be NULL if the display failed to start.
void begin(MyMesh& mesh, DisplayDriver* display, MultiSerialInterface* phone_link);

// Call once per main loop pass, in place of ui_task.loop(). Never blocks.
void loop();

MessageStore& store();

}  // namespace meshusf

#pragma once

// MeshUSF entry points. These are the only MeshUSF functions stock files call, each from
// a hook marked // MESHUSF and built only when MESHUSF_UI is defined.

#ifndef MESHUSF_UI
  #error "meshusf/ is only built by the MeshUSF envs, which define MESHUSF_UI"
#endif
#ifndef DISPLAY_CLASS
  #error "MeshUSF needs a board with a display (DISPLAY_CLASS)"
#endif

#include <stdint.h>

class MyMesh;
class DataStore;
class DisplayDriver;
class MultiSerialInterface;

namespace meshusf {

class MessageStore;
enum class MsgKind : uint8_t;

// Call once in setup(), in place of the stock ui_task.begin() and setListener(&ui_task).
// Takes over the display and the user button, and puts the MeshUSF listener in MyMesh's
// listener slot. `display` may be NULL if the display failed to start.
void begin(MyMesh& mesh, DataStore& files, DisplayDriver* display, MultiSerialInterface* phone_link);

// Call once per main loop pass, in place of ui_task.loop(). Never blocks.
void loop();

MessageStore& store();

// Called from MyMesh's command handler (hooks marked // MESHUSF) after the phone app sends a
// message through this radio, so it also shows in the radio's Chat as one of yours.
// `text` is the message without any "name: " prefix; `len` bytes, not NUL-terminated.
void onPhoneSentChannel(uint8_t channel_idx, uint32_t timestamp, const char* text, int len);
void onPhoneSentDirect(const char* to_name, bool to_room, uint32_t timestamp, const char* text);

// Called from MyMesh when the phone app sets this radio's location (CMD_SET_ADVERT_LATLON).
// Returns true if it should be written to flash now, as stock MeshCore always does; false if it
// has hardly changed or was written a moment ago (Location.cpp then writes it later if needed).
bool onPhoneSetLocation(double lat, double lon);

// Called from MyMesh when the phone app tells the radio the time (CMD_SET_DEVICE_TIME), before
// MeshCore decides whether to take it (Clock.cpp).
void onPhoneTime(uint32_t phone_time, uint32_t radio_time);

// MeshUSF-internal: MeshCore still has a message to send or contacts to write to flash.
bool hasPendingWork();

// MeshUSF-internal: write what would otherwise be lost. Call right before turning the board off.
void saveBeforePowerOff();

// MeshUSF-internal: store one of this node's own messages and refresh the screen
// (no wake, no "New:"). `to` is the DM/room recipient, or "" for a channel.
void recordOutgoing(MsgKind kind, uint8_t channel_idx, uint32_t timestamp, const char* to,
                    const char* text);

}  // namespace meshusf

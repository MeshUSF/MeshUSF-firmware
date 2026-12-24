#pragma once

// MeshUSF entry points. The first part is what stock files call, each from a hook marked
// // MESHUSF and built only when MESHUSF_UI is defined. The second part is for meshusf/ itself.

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

// Call once in setup(), in place of the stock ui_task.begin() and setListener(&ui_task).
// Takes over the display and the user button, and puts the MeshUSF listener in MyMesh's
// listener slot. `display` may be NULL if the display failed to start.
void begin(MyMesh& mesh, DataStore& files, DisplayDriver* display, MultiSerialInterface* phone_link);

// Call once per main loop pass, in place of ui_task.loop(). Never blocks.
void loop();

// Everything is saved, and the radio turns off in a few seconds. From then on the main loop must
// leave the mesh and the phone alone: what came in now would be lost, or would be written to flash
// while the screen says "press RST".
bool allSaved();

// Called from MyMesh's command handler (hooks marked // MESHUSF) after the phone app sends a
// message through this radio, so it also shows in the radio's Chat as one of yours.
// `text` is the message without any "name: " prefix; `len` bytes, not NUL-terminated.
void onPhoneSentChannel(uint8_t channel_idx, uint32_t timestamp, const char* text, int len);
void onPhoneSentDirect(const char* to_name, bool to_room, uint32_t timestamp, const char* text);

// Called from MyMesh right before it hands over a message from a room: the first 4 bytes of the
// key of the person who wrote it (StoreListener.cpp).
void onRoomPoster(const uint8_t* key_prefix);

// Called from MyMesh when the phone app sets this radio's location (CMD_SET_ADVERT_LATLON).
// Returns true if it should be written to flash now, as stock MeshCore always does; false if it
// has hardly changed or was written a moment ago (Location.cpp then writes it later if needed).
bool onPhoneSetLocation(double lat, double lon);

// Called from MyMesh when the phone app tells the radio the time (CMD_SET_DEVICE_TIME), before
// MeshCore decides whether to take it (Clock.cpp).
void onPhoneTime(uint32_t phone_time, uint32_t radio_time);

// ---------------------------------------------------------------- for meshusf/ itself

struct NewMessage;   // Inbox.h
struct QueueSaved;   // PhoneQueue.h

// Every message for Chat goes through here, received or sent: into the store, then to the screen.
void addToChat(const NewMessage& m);

// This radio's name, and whether that is still the one it was made with ("A1B2C3D4", from its
// key). Then nobody has set it up in the phone app yet.
const char* radioName();
bool radioIsNew();

// For turning off: a message is still going out, or waits to.
bool stillSending();

// Write everything that would be lost without power: contacts, location, clock, and the messages
// that wait for the phone. Call before turning the board off or restarting it. It can hold the radio
// up for a few seconds. Returns what became of the messages.
QueueSaved saveBeforePowerOff();

}  // namespace meshusf

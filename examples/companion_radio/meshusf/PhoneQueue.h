#pragma once

// Messages the phone has not picked up yet, kept while the radio is off.
//
// MeshCore holds up to 256 of them for the phone app, but only in RAM. MeshUSF writes them to flash
// when the radio turns itself off (Settings > Power off, or an empty battery on the V3) and puts them
// back in MeshCore's queue at power-on. The T114 does not turn itself off: MeshCore lets it run until
// the battery gives out. There they are written every few minutes once Home says LOW (Ui.cpp).
// Pressing RST, or taking the battery out, still loses what has come in since power-on.
//
// Once the phone has them all, the file is deleted. If it leaves with only some of them, the file is
// written again without those, so that a press of RST does not hand them to it twice.
//
// The contacts live in the same flash, and MeshCore deletes the old list before it writes a new one.
// If there were no room for it then, every contact would be lost. So this always leaves enough room
// for a full contact list. If that means not all messages fit, the newest are kept.
//
// MeshCore also stores the adverts it hears, for "share contact" in the phone app. On a T114 with more
// than about 250 contacts, a long file can leave too little room for that. The messages come first:
// a contact heard in that time may not be shareable until the phone has them and it is heard again.

#include <stdint.h>

class MyMesh;
class DataStore;

namespace meshusf {

// Power-on: put the saved messages back. Call before the phone can connect.
void phoneQueueBegin(MyMesh* mesh, DataStore* store);

// Call once per loop pass. `idle` as for clockLoop(). Keeps the file in step with the phone.
void phoneQueueLoop(bool idle);

struct QueueSaved {
  int waiting = 0;   // messages the phone has not picked up
  int kept = 0;      // how many of them are safely in flash now
};

// Write what is waiting now. This can hold the radio up for about a second. It costs nothing if
// nothing changed since the last time.
QueueSaved phoneQueueSave();

// --- the file on its own, for test/queue_test.cpp ---
//
// "MUQ1", then for each message its length (1 byte), the message, and a checksum (2 bytes). If the
// file is cut short or damaged, everything before that point is still good.

constexpr int QUEUE_FRAME_MAX = 176;                     // MeshCore's MAX_FRAME_SIZE
constexpr int QUEUE_RECORD_MAX = QUEUE_FRAME_MAX + 3;
constexpr int QUEUE_MAGIC_LEN = 4;
extern const char QUEUE_MAGIC[];

// Writes the record for one message to `out` (QUEUE_RECORD_MAX bytes). Returns its size.
int queueRecord(const uint8_t* frame, int len, uint8_t* out);

// Takes the file in, one byte at a time.
class QueueReader {
  uint8_t _rec[QUEUE_RECORD_MAX];
  int _n = 0;              // bytes of the current record so far
  int _magic = 0;          // bytes of QUEUE_MAGIC seen
  bool _damaged = false;

public:
  bool feed(uint8_t b);    // true: this byte completed a message
  const uint8_t* frame() const { return &_rec[1]; }
  int length() const { return _rec[0]; }
  bool damaged() const { return _damaged; }   // ignore the rest of the file
};

// A text message, as opposed to a piece of a picture or other app data.
bool isTextFrame(uint8_t code);

}  // namespace meshusf

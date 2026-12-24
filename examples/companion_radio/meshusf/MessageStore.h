#pragma once

// MeshUSF message store: a fixed RAM ring buffer of the most recent messages.
//
// - Fixed size, statically allocated: no malloc/new.
// - Lives only in RAM, so it is cleared on power loss (by design, see PLAN.md Phase 1).
// - When full, the oldest message is overwritten.
// - Index 0 is always the newest message.
//
// Inbox.h decides what goes in: messages reach the store through receive() there.
// No Arduino or MeshCore here, so test/inbox_test.cpp can run it on a computer.

#include <stdint.h>

namespace meshusf {

constexpr int MESSAGE_STORE_SIZE = 50;
constexpr int MSG_SENDER_LEN = 32;     // matches ContactInfo::name
constexpr int MSG_TEXT_LEN = 161;      // longest mesh text plus terminator (checked in StoreListener.cpp)
constexpr int ROOM_KEY_LEN = 4;        // enough of a room server's key to find it again
constexpr uint8_t NO_CHANNEL = 0xFF;

enum class MsgKind : uint8_t {
  DM = 0,       // direct message from a chat contact
  ROOM = 1,     // message relayed by a room server
  CHANNEL = 2,  // group channel message
};

struct StoredMsg {
  uint32_t sender_ts;           // sender's timestamp (what the phone app shows)
  uint32_t arrived;             // uptimeSecs() when it arrived. Not the clock: a phone or GPS can
                                // correct that later, and a new message would look days old
  MsgKind kind;
  uint8_t channel_idx;          // CHANNEL only: index at receive time, else NO_CHANNEL
  bool read : 1;
  bool outgoing : 1;            // sent by this node (from the phone app or the radio itself)
  bool fresh : 1;               // received, and neither it nor Chat was opened since: Home's "N new"
  uint8_t room_key[ROOM_KEY_LEN];  // received from a ROOM: the start of that room's key, else 0
  char sender[MSG_SENDER_LEN];  // received: who wrote it, "" if unknown.
                                // outgoing: the DM/ROOM recipient, "" for CHANNEL
  char text[MSG_TEXT_LEN];
};

class MessageStore {
  StoredMsg _msgs[MESSAGE_STORE_SIZE];
  uint8_t _next;      // slot the next message goes into
  uint8_t _count;     // number of valid messages (<= MESSAGE_STORE_SIZE)
  uint32_t _added;    // total messages added since boot

  StoredMsg* at(int i);

public:
  MessageStore() : _added(0) { clear(); }

  void clear();

  // Puts a message in as the newest. outgoing ones are stored already read: they never count as
  // unread or new. `quiet` ones are too.
  void add(MsgKind kind, uint8_t channel_idx, uint32_t sender_ts, uint32_t arrived, const char* sender,
           const char* text, bool outgoing = false, bool quiet = false, const uint8_t* room_key = nullptr);

  int count() const { return _count; }
  int unreadCount() const;
  int freshCount() const;       // "N new" on Home
  uint32_t totalAdded() const { return _added; }

  // i = 0 is the newest message. Returns NULL if i is out of range.
  const StoredMsg* get(int i) const;
  void markRead(int i);         // message i was opened
  void markAllSeen();           // Chat was opened: nothing is "new" any more

  // Gives message i a new text and time, in the place it already has.
  void replace(int i, uint32_t sender_ts, uint32_t arrived, const char* text);
  void remove(int i);
};

// Copies src into dst (dst_size bytes including the terminator), cutting on a UTF-8
// character boundary so a truncated multi-byte character is never left behind.
void copyUtf8(char* dst, int dst_size, const char* src, int src_len = -1);

}  // namespace meshusf

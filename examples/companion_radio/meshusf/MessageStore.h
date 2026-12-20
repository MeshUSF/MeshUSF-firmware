#pragma once

// MeshUSF message store: a fixed RAM ring buffer of the most recent received messages.
//
// - Fixed size, statically allocated: no malloc/new.
// - Lives only in RAM, so it is cleared on power loss (by design, see PLAN.md Phase 1).
// - When full, the oldest message is overwritten.
// - Index 0 is always the newest message.

#include <stdint.h>
#include <helpers/BaseChatMesh.h>   // MAX_TEXT_LEN

namespace meshusf {

constexpr int MESSAGE_STORE_SIZE = 50;
constexpr int MSG_SENDER_LEN = 32;               // matches ContactInfo::name
constexpr int MSG_TEXT_LEN = MAX_TEXT_LEN + 1;   // longest mesh text plus terminator
constexpr uint8_t NO_CHANNEL = 0xFF;

enum class MsgKind : uint8_t {
  DM = 0,       // direct message from a chat contact
  ROOM = 1,     // message relayed by a room server
  CHANNEL = 2,  // group channel message
};

struct StoredMsg {
  uint32_t sender_ts;           // sender's timestamp (what the phone app shows)
  uint32_t recv_ts;             // this node's RTC time when it arrived
  MsgKind kind;
  uint8_t channel_idx;          // CHANNEL only: index at receive time, else NO_CHANNEL
  bool read;
  bool outgoing;                // sent by this node (from the phone app or the radio itself)
  char sender[MSG_SENDER_LEN];  // received: contact name (DM/ROOM) or name before "Name: "
                                // (CHANNEL). outgoing: the DM/ROOM recipient, "" for CHANNEL
  char text[MSG_TEXT_LEN];
};

class MessageStore {
  StoredMsg _msgs[MESSAGE_STORE_SIZE];
  uint8_t _next;      // slot the next message goes into
  uint8_t _count;     // number of valid messages (<= MESSAGE_STORE_SIZE)
  uint32_t _added;    // total messages added since boot (lets a UI notice changes)

public:
  MessageStore() : _added(0) { clear(); }

  void clear();
  // outgoing messages are stored already read: they never count as unread.
  void add(MsgKind kind, uint8_t channel_idx, uint32_t sender_ts, uint32_t recv_ts,
           const char* sender, const char* text, bool outgoing = false);

  int count() const { return _count; }
  int unreadCount() const;
  uint32_t totalAdded() const { return _added; }

  // i = 0 is the newest message. Returns NULL if i is out of range.
  const StoredMsg* get(int i) const;
  void markRead(int i);
};

// Copies src into dst (dst_size bytes including the terminator), cutting on a UTF-8
// character boundary so a truncated multi-byte character is never left behind.
void copyUtf8(char* dst, int dst_size, const char* src, int src_len = -1);

}  // namespace meshusf

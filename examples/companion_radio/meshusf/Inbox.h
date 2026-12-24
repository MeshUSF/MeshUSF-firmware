#pragma once

// What happens to a message on its way into the store. Every message for Chat, received or sent,
// goes through receive():
//
//   - One that is already there is skipped. When a delivery receipt gets lost, the app sends the
//     same direct message up to 5 times, and after it reconnects it sends some messages again.
//   - Auto locations get one row per person, which is kept up to date, instead of a new row and a
//     lit-up screen every 10 minutes. A location somebody sends by hand is an ordinary message.
//   - Reactions go in quietly: already read, and not worth waking anybody for.
//
// The phone app is not affected by any of this: MeshCore has queued the message for it already.
//
// No Arduino or MeshCore here, so test/inbox_test.cpp can run it on a computer.

#include <stdint.h>
#include "MessageStore.h"

namespace meshusf {

struct NewMessage {
  MsgKind kind = MsgKind::DM;
  uint8_t channel_idx = NO_CHANNEL;   // CHANNEL only
  bool outgoing = false;              // sent by this node
  uint32_t sender_ts = 0;
  const char* sender = "";            // as in StoredMsg
  const char* text = "";
  const uint8_t* room_key = nullptr;  // received from a room: ROOM_KEY_LEN bytes
};

// What receive() did, so that the screen can keep up.
struct StoreChange {
  enum What : uint8_t {
    NOTHING,   // it was there already
    ADDED,     // it is the newest message now
    UPDATED,   // it took the place of an older one, at `index`
  };
  What what = NOTHING;
  int index = -1;         // UPDATED: that place. ADDED: where the message was that had to go to make
                          // way for it, before the new one went in; -1 if none did
  bool announce = false;  // wake the screen and say who it is from
};

StoreChange receive(MessageStore& store, const NewMessage& m, uint32_t uptime);

// Channel text arrives as "<name>: <message>". Copies the name to `sender` (MSG_SENDER_LEN bytes;
// "" if the text does not start with one) and returns where the message starts.
// A name can have ": " in it too, and then the first one is the wrong place to split. So if there
// are several, `known` is asked whether this radio knows somebody by the longer name.
typedef bool (*KnownName)(void* ctx, const char* name, int len);
const char* splitSender(const char* text, char* sender, KnownName known, void* ctx);

}  // namespace meshusf

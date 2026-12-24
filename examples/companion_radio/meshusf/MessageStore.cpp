#include "MessageStore.h"
#include <string.h>

namespace meshusf {

void copyUtf8(char* dst, int dst_size, const char* src, int src_len) {
  if (dst_size <= 0) return;
  if (src == NULL) { dst[0] = 0; return; }

  int len = src_len < 0 ? (int)strlen(src) : src_len;
  if (len > dst_size - 1) {
    len = dst_size - 1;
    // If we cut inside a multi-byte character, back up to its first byte and drop it.
    // Continuation bytes look like 10xxxxxx.
    while (len > 0 && ((uint8_t)src[len] & 0xC0) == 0x80) len--;
  }
  memcpy(dst, src, len);
  dst[len] = 0;
}

void MessageStore::clear() {
  // _added is left alone so it keeps counting up, even across a clear.
  memset(_msgs, 0, sizeof(_msgs));
  _next = 0;
  _count = 0;
}

void MessageStore::add(MsgKind kind, uint8_t channel_idx, uint32_t sender_ts, uint32_t arrived, const char* sender,
                       const char* text, bool outgoing, bool quiet, const uint8_t* room_key) {
  StoredMsg& m = _msgs[_next];
  m.sender_ts = sender_ts;
  m.arrived = arrived;
  m.kind = kind;
  m.channel_idx = (kind == MsgKind::CHANNEL) ? channel_idx : NO_CHANNEL;
  m.outgoing = outgoing;
  m.read = outgoing || quiet;
  m.fresh = !m.read;
  if (room_key) memcpy(m.room_key, room_key, ROOM_KEY_LEN);
  else memset(m.room_key, 0, ROOM_KEY_LEN);
  copyUtf8(m.sender, sizeof(m.sender), sender);
  copyUtf8(m.text, sizeof(m.text), text);

  _next = (_next + 1) % MESSAGE_STORE_SIZE;
  if (_count < MESSAGE_STORE_SIZE) _count++;
  _added++;
}

int MessageStore::unreadCount() const {
  int n = 0;
  for (int i = 0; i < _count; i++) {
    if (!get(i)->read) n++;
  }
  return n;
}

int MessageStore::freshCount() const {
  int n = 0;
  for (int i = 0; i < _count; i++) {
    if (get(i)->fresh) n++;
  }
  return n;
}

const StoredMsg* MessageStore::get(int i) const {
  if (i < 0 || i >= _count) return NULL;
  // _next is one past the newest; step back i+1 slots, wrapping.
  int slot = (_next - 1 - i + MESSAGE_STORE_SIZE) % MESSAGE_STORE_SIZE;
  return &_msgs[slot];
}

StoredMsg* MessageStore::at(int i) { return const_cast<StoredMsg*>(get(i)); }

void MessageStore::markRead(int i) {
  StoredMsg* m = at(i);
  if (m == NULL) return;
  m->read = true;
  m->fresh = false;
}

void MessageStore::markAllSeen() {
  for (int i = 0; i < _count; i++) at(i)->fresh = false;
}

void MessageStore::replace(int i, uint32_t sender_ts, uint32_t arrived, const char* text) {
  StoredMsg* m = at(i);
  if (m == NULL) return;
  m->sender_ts = sender_ts;
  m->arrived = arrived;
  copyUtf8(m->text, sizeof(m->text), text);
}

void MessageStore::remove(int i) {
  if (i < 0 || i >= _count) return;
  for (; i > 0; i--) *at(i) = *at(i - 1);   // the newer ones each move down one place
  _next = (_next - 1 + MESSAGE_STORE_SIZE) % MESSAGE_STORE_SIZE;
  _count--;
}

}  // namespace meshusf

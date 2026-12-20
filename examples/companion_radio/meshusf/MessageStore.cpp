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

void MessageStore::add(MsgKind kind, uint8_t channel_idx, uint32_t sender_ts, uint32_t recv_ts,
                       const char* sender, const char* text, bool outgoing) {
  StoredMsg& m = _msgs[_next];
  m.sender_ts = sender_ts;
  m.recv_ts = recv_ts;
  m.kind = kind;
  m.channel_idx = (kind == MsgKind::CHANNEL) ? channel_idx : NO_CHANNEL;
  m.read = outgoing;
  m.outgoing = outgoing;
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

const StoredMsg* MessageStore::get(int i) const {
  if (i < 0 || i >= _count) return NULL;
  // _next is one past the newest; step back i+1 slots, wrapping.
  int slot = (_next - 1 - i + MESSAGE_STORE_SIZE) % MESSAGE_STORE_SIZE;
  return &_msgs[slot];
}

void MessageStore::markRead(int i) {
  const StoredMsg* m = get(i);
  if (m) const_cast<StoredMsg*>(m)->read = true;
}

}  // namespace meshusf

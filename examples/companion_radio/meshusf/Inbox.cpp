#include "Inbox.h"
#include "Config.h"
#include "Extras.h"
#include "Location.h"
#include <string.h>

namespace meshusf {

// From the same person (or to them), in the same place?
static bool sameThread(const StoredMsg& s, const NewMessage& m) {
  static const uint8_t no_room[ROOM_KEY_LEN] = { 0 };
  return s.kind == m.kind && s.outgoing == m.outgoing
      && (m.kind != MsgKind::CHANNEL || s.channel_idx == m.channel_idx)
      && memcmp(s.room_key, m.room_key != nullptr ? m.room_key : no_room, ROOM_KEY_LEN) == 0
      && strcmp(s.sender, m.sender) == 0;
}

static bool alreadyThere(const MessageStore& store, const NewMessage& m) {
  // The mesh itself drops repeats of a channel message, and MeshCore does not say when one was
  // sent, so two that look the same here really are two messages.
  if (m.kind == MsgKind::CHANNEL && !m.outgoing) return false;
  for (int i = 0; i < store.count(); i++) {
    const StoredMsg& s = *store.get(i);
    if (s.sender_ts == m.sender_ts && sameThread(s, m) && strcmp(s.text, m.text) == 0) return true;
  }
  return false;
}

// The row that this person's Auto location already has, or -1.
static int autoRow(const MessageStore& store, const NewMessage& m) {
  if (m.kind != MsgKind::CHANNEL || (!m.outgoing && m.sender[0] == 0)) return -1;
  for (int i = 0; i < store.count(); i++) {
    const StoredMsg& s = *store.get(i);
    if (sameThread(s, m) && isAutoPosition(s.text)) return i;
  }
  return -1;
}

StoreChange receive(MessageStore& store, const NewMessage& m, uint32_t uptime) {
  StoreChange change;
  if (alreadyThere(store, m)) return change;

  int old = isAutoPosition(m.text) ? autoRow(store, m) : -1;
  if (old >= 0) {
    if (uptime - store.get(old)->arrived <= AUTO_ROW_QUIET_SECS) {
      store.replace(old, m.sender_ts, uptime, m.text);
      change.what = StoreChange::UPDATED;
      change.index = old;
      return change;
    }
    store.remove(old);   // not heard for a while, so this one is news
  }

  bool quiet = isReaction(m.text);
  store.add(m.kind, m.channel_idx, m.sender_ts, uptime, m.sender, m.text, m.outgoing, quiet, m.room_key);
  change.what = StoreChange::ADDED;
  change.index = old;
  change.announce = !m.outgoing && !quiet;
  return change;
}

const char* splitSender(const char* text, char* sender, KnownName known, void* ctx) {
  int len = 0;   // of the name; 0 if there is none
  for (int n = 1; n < MSG_SENDER_LEN && text[n - 1] && text[n]; n++) {
    if (text[n] == ':' && text[n + 1] == ' ' && (len == 0 || known(ctx, text, n))) len = n;
  }
  copyUtf8(sender, MSG_SENDER_LEN, text, len);
  return len > 0 ? text + len + 2 : text;
}

}  // namespace meshusf

#include "StoreListener.h"
#include <helpers/AdvertDataHelpers.h>   // ADV_TYPE_ROOM
#include <helpers/TxtDataHelpers.h>      // TXT_TYPE_*
#include <string.h>

namespace meshusf {

static uint32_t nowSecs(BaseChatMesh* mesh) {
  return mesh ? mesh->getRTCClock()->getCurrentTime() : 0;
}

void StoreListener::onMessageRecv(mesh::Packet* pkt, const ContactInfo& from, uint8_t txt_type,
                                  uint32_t sender_timestamp, const char* text) {
  // Same filter as the stock UI: only human text, not CLI data or commands.
  if (txt_type != TXT_TYPE_PLAIN && txt_type != TXT_TYPE_SIGNED_PLAIN) return;

  MsgKind kind = (from.type == ADV_TYPE_ROOM) ? MsgKind::ROOM : MsgKind::DM;
  _store.add(kind, NO_CHANNEL, sender_timestamp, nowSecs(_mesh), from.name, text);
  stored();
}

void StoreListener::onChannelMessageRecv(mesh::Packet* pkt, ChannelDetails& channel_details, const char* text) {
  // Channel text arrives as "<sender>: <message>" (BaseChatMesh::sendGroupMessage).
  // Split the sender off when the prefix looks like a name; otherwise keep the whole text.
  char sender[MSG_SENDER_LEN];
  sender[0] = 0;
  const char* body = text;
  const char* sep = strstr(text, ": ");
  if (sep != NULL && sep > text && (sep - text) < MSG_SENDER_LEN) {
    copyUtf8(sender, sizeof(sender), text, (int)(sep - text));
    body = sep + 2;
  }

  int idx = _mesh ? _mesh->findChannelIdx(channel_details.channel) : -1;
  uint8_t channel_idx = (idx >= 0 && idx < NO_CHANNEL) ? (uint8_t)idx : NO_CHANNEL;

  // The listener API carries no sender timestamp for channel messages, so use the
  // arrival time for both.
  uint32_t now = nowSecs(_mesh);
  _store.add(MsgKind::CHANNEL, channel_idx, now, now, sender, body);
  stored();
}

}  // namespace meshusf

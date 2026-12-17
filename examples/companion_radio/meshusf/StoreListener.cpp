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
  if (txt_type == TXT_TYPE_PLAIN || txt_type == TXT_TYPE_SIGNED_PLAIN) {
    MsgKind kind = (from.type == ADV_TYPE_ROOM) ? MsgKind::ROOM : MsgKind::DM;
    _store.add(kind, NO_CHANNEL, sender_timestamp, nowSecs(_mesh), from.name, text);
  }
  if (_next) _next->onMessageRecv(pkt, from, txt_type, sender_timestamp, text);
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

  if (_next) _next->onChannelMessageRecv(pkt, channel_details, text);
}

void StoreListener::onQueueSizeChanged(int msgcount) {
  if (_next) _next->onQueueSizeChanged(msgcount);
}

void StoreListener::onDiscoveredContact(ContactInfo& contact, bool is_new, uint8_t path_len, const uint8_t* path) {
  if (_next) _next->onDiscoveredContact(contact, is_new, path_len, path);
}

void StoreListener::onControlDataRecv(const mesh::Packet* pkt) {
  if (_next) _next->onControlDataRecv(pkt);
}

void StoreListener::onChannelDataRecv(mesh::Packet* pkt, const mesh::GroupChannel& channel, uint16_t data_type,
                                      const uint8_t* data, size_t data_len) {
  if (_next) _next->onChannelDataRecv(pkt, channel, data_type, data, data_len);
}

void StoreListener::onACKRecv(uint32_t ack_crc) {
  if (_next) _next->onACKRecv(ack_crc);
}

uint8_t StoreListener::onUnhandledRequest(const ContactInfo& contact, uint32_t sender_timestamp, const uint8_t* data,
                                          uint8_t len, uint8_t* reply) {
  return _next ? _next->onUnhandledRequest(contact, sender_timestamp, data, len, reply) : 0;
}

bool StoreListener::onUnhandledResponse(const ContactInfo& from, uint32_t tag, const uint8_t* data, uint8_t len) {
  return _next ? _next->onUnhandledResponse(from, tag, data, len) : false;
}

void StoreListener::onTraceRecv(mesh::Packet* pkt, uint32_t tag, uint32_t auth_code, uint8_t flags,
                                const uint8_t* path_snrs, const uint8_t* path_hashes, uint8_t path_len) {
  if (_next) _next->onTraceRecv(pkt, tag, auth_code, flags, path_snrs, path_hashes, path_len);
}

void StoreListener::onRawDataRecv(mesh::Packet* pkt) {
  if (_next) _next->onRawDataRecv(pkt);
}

}  // namespace meshusf

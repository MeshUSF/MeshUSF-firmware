#include "StoreListener.h"
#include "Inbox.h"
#include "MeshUSF.h"
#include <helpers/AdvertDataHelpers.h>   // ADV_TYPE_ROOM
#include <helpers/TxtDataHelpers.h>      // TXT_TYPE_*
#include <stdio.h>
#include <string.h>

namespace meshusf {

static_assert(MSG_TEXT_LEN > MAX_TEXT_LEN, "MessageStore.h must have room for the longest message");

static uint8_t g_poster[4];          // who wrote the room message that is coming in
static bool g_poster_known = false;

// Hook from MyMesh::onSignedMessageRecv (declared in MeshUSF.h). onMessageRecv() follows at once.
void onRoomPoster(const uint8_t* key_prefix) {
  memcpy(g_poster, key_prefix, sizeof(g_poster));
  g_poster_known = true;
}

void StoreListener::onMessageRecv(mesh::Packet* pkt, const ContactInfo& from, uint8_t txt_type,
                                  uint32_t sender_timestamp, const char* text) {
  bool poster_known = g_poster_known;
  g_poster_known = false;
  // Same filter as the stock UI: only human text, not CLI data or commands.
  if (txt_type != TXT_TYPE_PLAIN && txt_type != TXT_TYPE_SIGNED_PLAIN) return;

  NewMessage m;
  m.sender_ts = sender_timestamp;
  m.sender = from.name;
  m.text = text;
  char poster[MSG_SENDER_LEN];
  if (from.type == ADV_TYPE_ROOM) {   // name the person; Chat finds the room by its key
    m.kind = MsgKind::ROOM;
    m.room_key = from.id.pub_key;
    if (poster_known && txt_type == TXT_TYPE_SIGNED_PLAIN) {
      const ContactInfo* c = _mesh->lookupContactByPubKey(g_poster, sizeof(g_poster));
      if (memcmp(g_poster, _mesh->self_id.pub_key, sizeof(g_poster)) == 0) {
        snprintf(poster, sizeof(poster), "%s", radioName());
      } else if (c != NULL && c->name[0]) {
        snprintf(poster, sizeof(poster), "%s", c->name);
      } else {                        // not in the contacts: the start of their key, as in the app
        mesh::Utils::toHex(poster, g_poster, sizeof(g_poster));
      }
      m.sender = poster;
    }
  }
  addToChat(m);
}

// Does this radio know somebody by exactly this name? For splitSender().
static bool isKnownName(void* ctx, const char* name, int len) {
  BaseChatMesh* mesh = (BaseChatMesh*)ctx;
  if ((int)strlen(radioName()) == len && memcmp(radioName(), name, len) == 0) return true;
  ContactsIterator it = mesh->startContactsIterator();
  ContactInfo c;
  while (it.hasNext(mesh, c)) {
    if ((int)strlen(c.name) == len && memcmp(c.name, name, len) == 0) return true;
  }
  return false;
}

void StoreListener::onChannelMessageRecv(mesh::Packet* pkt, ChannelDetails& channel_details, const char* text) {
  char sender[MSG_SENDER_LEN];
  int idx = _mesh->findChannelIdx(channel_details.channel);

  NewMessage m;
  m.kind = MsgKind::CHANNEL;
  m.channel_idx = (idx >= 0 && idx < NO_CHANNEL) ? (uint8_t)idx : NO_CHANNEL;
  m.sender_ts = _mesh->getRTCClock()->getCurrentTime();   // the listener is not told when it was sent
  m.text = splitSender(text, sender, isKnownName, _mesh);
  m.sender = sender;
  addToChat(m);
}

}  // namespace meshusf

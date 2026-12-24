#include "Send.h"
#include "Config.h"
#include "Inbox.h"
#include "MeshUSF.h"
#include "../MyMesh.h"
#include <stdio.h>
#include <string.h>

namespace meshusf {

static MyMesh* g_mesh = NULL;

void sendBegin(MyMesh* mesh) { g_mesh = mesh; }

SendResult sendChannelText(int channel_idx, const char* text) {
  if (g_mesh == NULL || text == NULL) return SendResult::FAILED;

  ChannelDetails ch;
  if (!g_mesh->getChannel(channel_idx, ch) || ch.name[0] == 0) return SendResult::NO_CHANNEL;

  // Same call as MyMesh's CMD_SEND_CHANNEL_TXT_MSG handler. The app supplies its own
  // timestamp there; the radio uses its clock, made unique so two quick sends differ.
  uint32_t timestamp = g_mesh->getRTCClock()->getCurrentTimeUnique();
  bool ok = g_mesh->sendGroupMessage(timestamp, ch.channel, g_mesh->getNodeName(),
                                     text, (int)strlen(text));
  if (!ok) return SendResult::FAILED;

  if (COPY_SENT_TO_PHONE) {
    // The phone app only lists messages typed in the app, so hand it a copy of exactly
    // what went on air: "<name>: <text>", cut to MAX_TEXT_LEN like sendGroupMessage does.
    char full[MAX_TEXT_LEN + 1];
    snprintf(full, sizeof(full), "%s: %s", g_mesh->getNodeName(), text);
    g_mesh->queueSentChannelCopy((uint8_t)channel_idx, timestamp, full);
  }
  NewMessage m;   // for the radio's own Chat
  m.kind = MsgKind::CHANNEL;
  m.channel_idx = (uint8_t)channel_idx;
  m.outgoing = true;
  m.sender_ts = timestamp;
  m.text = text;
  addToChat(m);
  return SendResult::SENT;
}

}  // namespace meshusf

#include "Send.h"
#include "../MyMesh.h"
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
  return ok ? SendResult::SENT : SendResult::FAILED;
}

}  // namespace meshusf

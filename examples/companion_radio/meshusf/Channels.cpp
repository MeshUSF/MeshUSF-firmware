#include "Channels.h"
#include <helpers/BaseChatMesh.h>

namespace meshusf {

uint32_t channelTag(BaseChatMesh& mesh, int idx) {
  ChannelDetails ch;
  if (idx < 0 || !mesh.getChannel(idx, ch) || ch.name[0] == 0) return 0;   // empty slots have no name
  return tagForKey(ch.channel.secret, sizeof(ch.channel.secret));
}

int findChannel(BaseChatMesh& mesh, uint32_t tag, int likely) {
  if (tag == 0) return -1;
  if (channelTag(mesh, likely) == tag) return likely;
#ifdef MAX_GROUP_CHANNELS
  for (int i = 0; i < MAX_GROUP_CHANNELS; i++) {
    if (channelTag(mesh, i) == tag) return i;
  }
#endif
  return -1;
}

}  // namespace meshusf

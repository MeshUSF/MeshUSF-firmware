// The channel tag on its own: no MeshCore or Arduino here, so test/settings_test.cpp can run
// it on a computer.

#include "Channels.h"

namespace meshusf {

uint32_t tagForKey(const uint8_t* key, int len) {
  uint32_t h = 2166136261UL;   // FNV-1a, folded to 24 bits
  for (int i = 0; i < len; i++) h = (h ^ key[i]) * 16777619UL;
  h = (h >> 24) ^ (h & CHANNEL_TAG_MAX);
  return h != 0 ? h : 1;       // 0 means "none"
}

}  // namespace meshusf

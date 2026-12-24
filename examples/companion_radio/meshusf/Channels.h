#pragma once

// MeshUSF: telling channels apart, so codes only ever go to the channel that was picked.
//
// MeshCore keeps channels in numbered slots. If the phone app deletes a channel and later adds
// another, the new one takes the free slot, so a slot number alone can end up pointing at a
// different channel. MeshUSF therefore remembers a tag made from the channel's secret key as
// well: renaming a channel keeps its tag, and a different channel has a different one.

#include <stdint.h>

class BaseChatMesh;

namespace meshusf {

constexpr uint32_t CHANNEL_TAG_MAX = 0xFFFFFF;   // 24 bits, so it stays short in the saved settings

// 1..CHANNEL_TAG_MAX. Not a secret and cannot be turned back into the key.
uint32_t tagForKey(const uint8_t* key, int len);

// Tag of the channel in slot idx, or 0 if that slot is empty.
uint32_t channelTag(BaseChatMesh& mesh, int idx);

// The slot that holds the channel with this tag now (slot `likely` is tried first), or -1 if
// that channel is gone.
int findChannel(BaseChatMesh& mesh, uint32_t tag, int likely);

// The channels as a list, in the order of their slots, without the empty ones.
int channelCount(BaseChatMesh& mesh);
int channelSlot(BaseChatMesh& mesh, int row);   // the slot of the channel in that row, or -1
int channelRow(BaseChatMesh& mesh, int slot);   // the other way around. For an empty slot: the row of
                                                // the next channel, or channelCount() if there is none

}  // namespace meshusf

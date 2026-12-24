#pragma once

// MeshUSF transmit path. Uses exactly the send function the phone app path uses
// (BaseChatMesh::sendGroupMessage, as in MyMesh's CMD_SEND_CHANNEL_TXT_MSG handler), so the
// packets on air are the same as a message typed in the phone app. No protocol changes.
//
// Sending does not need a phone: the radio builds and transmits the packet itself.

#include <stdint.h>

class MyMesh;

namespace meshusf {

enum class SendResult : uint8_t {
  SENT,          // packet built and queued for transmit
  NO_CHANNEL,    // that channel slot is empty (deleted from the phone app?)
  FAILED,        // MeshCore could not build the packet (e.g. packet pool full)
  NO_LOCATION,   // Location: no GPS fix and no saved location (Location.cpp)
};

void sendBegin(MyMesh* mesh);

// Send `text` on channel `channel_idx`, as "<node name>: <text>", like the phone app does.
SendResult sendChannelText(int channel_idx, const char* text);

}  // namespace meshusf

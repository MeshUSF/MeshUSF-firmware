#pragma once

// MeshUSF listener: sits in MyMesh's single listener slot and passes received text messages on
// to Chat (addToChat() in MeshUSF.h).
//
// With MESHUSF_UI on, the MeshUSF UI replaces the stock UITask, so nothing is forwarded to
// UITask. Events MeshUSF does not use fall through to MeshEventListener's empty defaults,
// exactly as if no UI were listening.
//
// MyMesh queues each message for the phone *before* it calls the listener
// (MyMesh::queueMessage, MyMesh::onChannelMessageRecv), so nothing here can take a
// message away from the phone app.

#include <helpers/MeshEventListener.h>
#include <helpers/BaseChatMesh.h>

namespace meshusf {

class StoreListener : public MeshEventListener {
  BaseChatMesh* _mesh = NULL;

public:
  void begin(BaseChatMesh* mesh) { _mesh = mesh; }

  void onMessageRecv(mesh::Packet* pkt, const ContactInfo& from, uint8_t txt_type,
                     uint32_t sender_timestamp, const char* text) override;
  void onChannelMessageRecv(mesh::Packet* pkt, ChannelDetails& channel_details, const char* text) override;
  void onQueueSizeChanged(int msgcount) override { }   // required by the interface; unused
};

}  // namespace meshusf

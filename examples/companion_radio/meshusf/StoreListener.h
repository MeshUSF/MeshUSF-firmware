#pragma once

// MeshUSF listener: sits in MyMesh's single listener slot, records received text messages
// into the MessageStore, then tells the MeshUSF UI.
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
#include "MessageStore.h"

namespace meshusf {

class StoreListener : public MeshEventListener {
public:
  typedef void (*StoredCallback)();

private:
  MessageStore& _store;
  BaseChatMesh* _mesh;
  StoredCallback _on_stored;

  void stored() { if (_on_stored) _on_stored(); }

public:
  StoreListener(MessageStore& store) : _store(store), _mesh(NULL), _on_stored(NULL) { }
  void begin(BaseChatMesh* mesh, StoredCallback on_stored) { _mesh = mesh; _on_stored = on_stored; }

  void onMessageRecv(mesh::Packet* pkt, const ContactInfo& from, uint8_t txt_type,
                     uint32_t sender_timestamp, const char* text) override;
  void onChannelMessageRecv(mesh::Packet* pkt, ChannelDetails& channel_details, const char* text) override;
  void onQueueSizeChanged(int msgcount) override { }   // required by the interface; unused
};

}  // namespace meshusf

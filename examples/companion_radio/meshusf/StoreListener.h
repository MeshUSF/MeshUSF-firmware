#pragma once

// MeshUSF listener: sits in MyMesh's single listener slot, records received text messages
// into the MessageStore, then forwards every event, unchanged, to the next listener
// (the stock UITask).
//
// MyMesh queues each message for the phone *before* it calls the listener
// (MyMesh::queueMessage, MyMesh::onChannelMessageRecv), so nothing here can take a
// message away from the phone app.

#include <helpers/MeshEventListener.h>
#include <helpers/BaseChatMesh.h>
#include "MessageStore.h"

namespace meshusf {

class StoreListener : public MeshEventListener {
  MessageStore& _store;
  BaseChatMesh* _mesh;
  MeshEventListener* _next;

public:
  StoreListener(MessageStore& store) : _store(store), _mesh(NULL), _next(NULL) { }
  void begin(BaseChatMesh* mesh, MeshEventListener* next) { _mesh = mesh; _next = next; }

  // Recorded, then forwarded.
  void onMessageRecv(mesh::Packet* pkt, const ContactInfo& from, uint8_t txt_type,
                     uint32_t sender_timestamp, const char* text) override;
  void onChannelMessageRecv(mesh::Packet* pkt, ChannelDetails& channel_details, const char* text) override;

  // Forwarded only. Keep this list in step with MeshEventListener.
  void onQueueSizeChanged(int msgcount) override;
  void onDiscoveredContact(ContactInfo& contact, bool is_new, uint8_t path_len, const uint8_t* path) override;
  void onControlDataRecv(const mesh::Packet* pkt) override;
  void onChannelDataRecv(mesh::Packet* pkt, const mesh::GroupChannel& channel, uint16_t data_type,
                         const uint8_t* data, size_t data_len) override;
  void onACKRecv(uint32_t ack_crc) override;
  uint8_t onUnhandledRequest(const ContactInfo& contact, uint32_t sender_timestamp, const uint8_t* data,
                             uint8_t len, uint8_t* reply) override;
  bool onUnhandledResponse(const ContactInfo& from, uint32_t tag, const uint8_t* data, uint8_t len) override;
  void onTraceRecv(mesh::Packet* pkt, uint32_t tag, uint32_t auth_code, uint8_t flags,
                   const uint8_t* path_snrs, const uint8_t* path_hashes, uint8_t path_len) override;
  void onRawDataRecv(mesh::Packet* pkt) override;
};

}  // namespace meshusf

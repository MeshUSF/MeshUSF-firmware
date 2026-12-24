// The phone queue file on its own. No MeshCore or Arduino here, so test/queue_test.cpp can run it
// on a computer.

#include "PhoneQueue.h"
#include <string.h>

namespace meshusf {

const char QUEUE_MAGIC[] = "MUQ1";

static uint16_t checkFor(const uint8_t* record, int len) {
  uint32_t h = 2166136261UL;   // FNV-1a, folded to 16 bits
  for (int i = 0; i < len; i++) h = (h ^ record[i]) * 16777619UL;
  return (uint16_t)(h ^ (h >> 16));
}

int queueRecord(const uint8_t* frame, int len, uint8_t* out) {
  if (len <= 0 || len > QUEUE_FRAME_MAX) return 0;
  out[0] = (uint8_t)len;
  memcpy(&out[1], frame, len);
  uint16_t check = checkFor(out, len + 1);
  out[len + 1] = (uint8_t)check;
  out[len + 2] = (uint8_t)(check >> 8);
  return len + 3;
}

bool QueueReader::feed(uint8_t b) {
  if (_damaged) return false;
  if (_magic < QUEUE_MAGIC_LEN) {
    if (b != (uint8_t)QUEUE_MAGIC[_magic++]) _damaged = true;
    return false;
  }
  _rec[_n++] = b;
  int len = _rec[0];
  if (len == 0 || len > QUEUE_FRAME_MAX) {
    _damaged = true;
    return false;
  }
  if (_n < len + 3) return false;

  _n = 0;
  uint16_t check = checkFor(_rec, len + 1);
  if (_rec[len + 1] == (uint8_t)check && _rec[len + 2] == (uint8_t)(check >> 8)) return true;
  _damaged = true;
  return false;
}

bool isTextFrame(uint8_t code) {   // RESP_CODE_CONTACT_MSG_RECV, _CHANNEL_MSG_RECV, and both again as V3
  return code == 7 || code == 8 || code == 16 || code == 17;
}

}  // namespace meshusf

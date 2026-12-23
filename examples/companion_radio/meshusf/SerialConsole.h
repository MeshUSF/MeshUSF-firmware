#pragma once

// MeshUSF serial console on the USB serial port (Serial), for bench testing.
//
// Commands (type a line, end with Enter):
//   musf help        list commands
//   musf dump        print the message store, newest first
//   musf fill <n>    add n fake messages (1-200), as if they had just arrived
//   musf clear       empty the message store
//   musf state       print the current screen and row, settings, battery, location source, clock
//   musf press <ms>  act as if the button is held for <ms> (1-5000), to test without hands
//
// Never blocks: input is read only when it is waiting, and output is written in pieces
// no larger than Serial.availableForWrite(), one piece per loop pass. A long dump spreads
// over many loop passes instead of stalling the mesh.
//
// Lines that do not start with "musf" are ignored, so debug output and other tools that
// share the port are unaffected. The caller must not run this while MeshCore's
// CLI Rescue mode owns Serial.

#include <Arduino.h>
#include <helpers/BaseChatMesh.h>
#include "MessageStore.h"

namespace meshusf {

class SerialConsole {
  static constexpr int IN_LEN = 64;
  static constexpr int OUT_LEN = 320;

  MessageStore& _store;
  BaseChatMesh* _mesh;

  char _in[IN_LEN];
  uint8_t _in_len;
  bool _in_overflow;     // current line too long: drop it at the next newline

  char _out[OUT_LEN];
  uint16_t _out_len;     // bytes in _out
  uint16_t _out_pos;     // bytes of _out already written

  void (*_describe)(char* buf, int len);   // fills in the "musf state" line
  void (*_added)();                        // tells the screen about a fake message

  int16_t _dump_next;    // next store index to print, or -1 when not dumping

  bool outputBusy() const { return _out_pos < _out_len; }
  void readInput();
  void handleLine(char* line);
  void startOutput(const char* fmt, ...);
  void flushSome();
  void formatDumpLine(int i);

public:
  SerialConsole(MessageStore& store)
    : _store(store), _mesh(NULL), _in_len(0), _in_overflow(false),
      _out_len(0), _out_pos(0), _describe(NULL), _added(NULL), _dump_next(-1) { }

  void begin(BaseChatMesh* mesh, void (*describe)(char* buf, int len), void (*added)()) {
    _mesh = mesh;
    _describe = describe;
    _added = added;
  }
  void loop();
};

}  // namespace meshusf

#include "SerialConsole.h"
#include "BoardAdapter.h"
#include "Clock.h"
#include "Inbox.h"
#include "MeshUSF.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace meshusf {

static constexpr int FILL_MAX = 200;
static constexpr int PRESS_MAX_MS = 8000;   // longer than any hold there is (RECOVERY_HOLD_MS)

void SerialConsole::loop() {
  flushSome();
  if (outputBusy()) return;

  if (_dump_next >= 0) {
    if (_dump_next < _store.count()) {
      formatDumpLine(_dump_next++);
    } else {
      _dump_next = -1;
      startOutput("musf: end\r\n");
    }
    return;
  }

  readInput();
}

void SerialConsole::readInput() {
  // Read only what is already waiting; stop after one complete line so its reply can go out.
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r' || c == '\n') {
      bool had_line = (_in_len > 0 && !_in_overflow);
      _in[_in_len] = 0;
      _in_len = 0;
      _in_overflow = false;
      if (had_line) {
        handleLine(_in);
        return;
      }
    } else if (_in_len < IN_LEN - 1) {
      _in[_in_len++] = c;
    } else {
      _in_overflow = true;
    }
  }
}

void SerialConsole::handleLine(char* line) {
  while (*line == ' ') line++;
  if (strncmp(line, "musf", 4) != 0 || (line[4] != 0 && line[4] != ' ')) return;   // not ours
  const char* arg = line + 4;
  while (*arg == ' ') arg++;

  if (strcmp(arg, "dump") == 0) {
    startOutput("musf: store %d/%d, %d unread, %lu added since boot\r\n",
                _store.count(), MESSAGE_STORE_SIZE, _store.unreadCount(),
                (unsigned long)_store.totalAdded());
    _dump_next = 0;
  } else if (strncmp(arg, "fill", 4) == 0 && (arg[4] == 0 || arg[4] == ' ')) {
    int n = atoi(arg + 4);
    if (n < 1 || n > FILL_MAX) {
      startOutput("musf: usage: musf fill <1-%d>\r\n", FILL_MAX);
      return;
    }
    uint32_t first = _store.totalAdded() + 1;
    char text[32];
    for (int k = 0; k < n; k++) {   // short, and each one different, so rows differ on screen
      snprintf(text, sizeof(text), "message %lu", (unsigned long)(first + k));
      NewMessage m;
      m.sender_ts = _mesh->getRTCClock()->getCurrentTime();
      m.sender = "Test";
      m.text = text;
      addToChat(m);
    }
    startOutput("musf: added %d test messages, store %d/%d\r\n", n, _store.count(), MESSAGE_STORE_SIZE);
  } else if (strcmp(arg, "clear") == 0) {
    _store.clear();
    startOutput("musf: store cleared\r\n");
  } else if (strcmp(arg, "state") == 0) {
    char text[280] = "";
    if (_describe) _describe(text, sizeof(text));
    startOutput("musf: %s\r\n", text);
  } else if (strncmp(arg, "press ", 6) == 0) {
    int ms = atoi(arg + 6);
    if (ms < 1 || ms > PRESS_MAX_MS) {
      startOutput("musf: usage: musf press <1-%d>\r\n", PRESS_MAX_MS);
      return;
    }
    hw::simulatePress((uint32_t)ms);
    startOutput("musf: press %d ms\r\n", ms);
  } else {
    startOutput("musf: commands: musf dump | musf fill <1-%d> | musf clear | musf state | musf press <ms> | musf help\r\n", FILL_MAX);
  }
}

void SerialConsole::formatDumpLine(int i) {
  const StoredMsg* m = _store.get(i);
  if (m == NULL) return;

  char where[48];
  if (m->kind == MsgKind::CHANNEL) {
    ChannelDetails ch;
    if (m->channel_idx != NO_CHANNEL && _mesh && _mesh->getChannel(m->channel_idx, ch)) {
      snprintf(where, sizeof(where), "CH %u \"%s\"", (unsigned)m->channel_idx, ch.name);
    } else {
      snprintf(where, sizeof(where), "CH ?");
    }
  } else {
    snprintf(where, sizeof(where), "%s", m->kind == MsgKind::ROOM ? "ROOM" : "DM");
  }

  uint32_t arrived = _mesh->getRTCClock()->getCurrentTime() - (uptimeSecs() - m->arrived);
  int n = snprintf(_out, OUT_LEN, "musf: #%d %s %s %s \"%s\" sent %lu rx %lu | ",
                   i + 1, m->outgoing ? "mine" : (m->read ? "read" : "new "), where,
                   m->outgoing ? "to" : "from", m->outgoing && !m->sender[0] ? "channel" : m->sender,
                   (unsigned long)m->sender_ts, (unsigned long)arrived);
  if (n < 0) n = 0;
  if (n > OUT_LEN - 3) n = OUT_LEN - 3;

  // Append the text with control characters (newlines etc.) shown as spaces.
  for (const char* p = m->text; *p && n < OUT_LEN - 3; p++) {
    _out[n++] = ((uint8_t)*p < 0x20) ? ' ' : *p;
  }
  _out[n++] = '\r';
  _out[n++] = '\n';
  _out_len = n;
  _out_pos = 0;
}

void SerialConsole::startOutput(const char* fmt, ...) {
  va_list args;
  va_start(args, fmt);
  int n = vsnprintf(_out, OUT_LEN, fmt, args);
  va_end(args);
  if (n < 0) n = 0;
  if (n > OUT_LEN - 1) n = OUT_LEN - 1;
  _out_len = n;
  _out_pos = 0;
}

void SerialConsole::flushSome() {
  if (!outputBusy()) return;
  int room = Serial.availableForWrite();
  if (room <= 0) return;
  int n = _out_len - _out_pos;
  if (n > room) n = room;
  _out_pos += Serial.write((const uint8_t*)&_out[_out_pos], n);
}

}  // namespace meshusf

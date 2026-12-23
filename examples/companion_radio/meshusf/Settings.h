#pragma once

// MeshUSF settings that survive power-off (PLAN.md Phase 5): the channel codes go to, the
// screen timeout, the cancel window and Auto location.
//
// They are kept in MeshCore's own settings file (/prefs.json), in the "custom" key/value
// section it has for add-ons, as one short text value: custom:{musf:"c0t30w1a0k1234567"}.
// Stock firmware keeps the value and ignores it. A factory reset from the phone app clears it.

#include <stdint.h>
#include "Config.h"

class MyMesh;

namespace meshusf {

struct UiSettings {
  uint8_t default_channel = 0;                        // slot of the channel codes go to
  uint32_t channel_tag = 0;                           // which channel that is (Channels.h); 0 = none picked
  uint8_t timeout_idx = SCREEN_TIMEOUT_DEFAULT_IDX;   // index into SCREEN_TIMEOUT_SECS
  bool cancel_window = true;
  bool auto_location = false;
};

constexpr int SETTINGS_TEXT_LEN = 32;   // longest is "c255t65535w1a1k16777215" plus NUL

// The timeout is stored in seconds, not as an index, so changing the list of choices in
// Config.h never turns a saved value into a different one.
void encodeSettings(const UiSettings& s, char* buf, int len);

// Reads encodeSettings() text. A field that is missing, damaged or out of range keeps its
// value in `s` (the default); anything after the known fields is ignored.
void decodeSettings(const char* text, UiSettings& s);

void settingsBegin(MyMesh* mesh);
void loadSettings(UiSettings& s);         // saved values over the defaults already in `s`
bool saveSettings(const UiSettings& s);   // false if there was no room for them

}  // namespace meshusf

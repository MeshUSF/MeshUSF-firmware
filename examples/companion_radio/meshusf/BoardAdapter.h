#pragma once

// MeshUSF board adapter: the only MeshUSF file that touches board globals from target.h.
// To move to another board, make these functions work there; nothing else in meshusf/
// should need to change.
//
// The display itself is reached through MeshCore's DisplayDriver, which already gives a
// 128x64 logical canvas on both the V3 (SSD1306) and the T114 (ST7789, scaled).

#include <stdint.h>

class DisplayDriver;
class MultiSerialInterface;
class NodePrefs;

namespace meshusf {
namespace hw {

void begin(DisplayDriver* display, MultiSerialInterface* phone_link);

DisplayDriver* display();      // NULL if the board has no working display
// Screen text (ScreenText.h) in the bytes that this board's font uses. Only for drawing: the
// width of screen text can be measured as it is.
void drawnText(const char* screen_text, char* out, int size);
bool buttonPressed();          // raw (undebounced) user button state
void simulatePress(uint32_t ms); // bench test: act as if the button is held for this long
bool phoneConnected();         // a phone app is connected over BLE
void finishToPhone();          // once the mesh has stopped: what the phone was already given still goes
                               // out to it, and what it asks for is ignored. Call every loop pass
uint16_t battMilliVolts();
bool externalPower();          // plugged in. The V3 cannot tell: always false there
bool radioSending();           // a message is on its way out right now
void powerOff();
void reboot();                 // not while the button is down: at its start, the T114 takes that
                               // to mean its own update mode

// GPS (only boards built with ENV_INCLUDE_GPS have it; elsewhere these are no-ops)
bool hasGps();
bool gpsEnsureOn(NodePrefs* prefs);         // turn GPS on if off; true if prefs changed
// The last position GPS worked out since power-on, however old. `when` is its millis() time, so
// it changes with every new one. False if there has not been one.
bool gpsLastFix(double& lat, double& lon, uint32_t& when);
void savedLocation(double& lat, double& lon);  // the node's location (adverts use it)

}  // namespace hw
}  // namespace meshusf

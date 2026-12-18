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

namespace meshusf {
namespace hw {

void begin(DisplayDriver* display, MultiSerialInterface* phone_link);

DisplayDriver* display();      // NULL if the board has no working display
bool buttonPressed();          // raw (undebounced) user button state
bool phoneConnected();         // a phone app is connected over BLE
uint16_t battMilliVolts();
bool externalPower();
void powerOff();

}  // namespace hw
}  // namespace meshusf

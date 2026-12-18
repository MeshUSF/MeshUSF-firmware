#include "BoardAdapter.h"
#include <target.h>                         // board, user_btn (per-variant)
#include <helpers/MultiSerialInterface.h>

namespace meshusf {
namespace hw {

static DisplayDriver* g_display = NULL;
static MultiSerialInterface* g_phone = NULL;

void begin(DisplayDriver* display, MultiSerialInterface* phone_link) {
  g_display = display;
  g_phone = phone_link;
  user_btn.begin();   // stock UITask::begin() did this; MeshUSF replaces UITask
}

DisplayDriver* display() { return g_display; }

bool buttonPressed() { return user_btn.isPressed(); }

bool phoneConnected() { return g_phone != NULL && g_phone->isConnected(); }

uint16_t battMilliVolts() { return board.getBattMilliVolts(); }

bool externalPower() { return board.isExternalPowered(); }

void powerOff() { board.powerOff(); }

}  // namespace hw
}  // namespace meshusf

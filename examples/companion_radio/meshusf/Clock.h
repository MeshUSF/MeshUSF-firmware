#pragma once

// MeshUSF clock keeping.
//
// Neither board can keep time while it is off. At power-on MeshCore starts its clock from the
// last time it heard a contact, which can be days ago, and until a phone or GPS corrects it
// every code sent carries that old date. So MeshUSF writes the time to flash a minute after
// power-on, then once an hour, and at power-off, and at power-on moves the clock forward to it.
// Only the time spent switched off (and at most an hour before that) is still missing.
//
// This never puts the clock ahead of the real time: it only repeats a time the radio already
// had. That matters, because MeshCore refuses to let a phone set the clock back. If a phone
// shows that the clock is far ahead anyway, the saved time is thrown away.

#include <stdint.h>

class MyMesh;
class DataStore;

namespace meshusf {

void clockBegin(MyMesh* mesh, DataStore* store);

// Call once per loop pass. `idle` is false while the button is in use: a flash write holds the
// loop up for a moment, which could upset a press.
void clockLoop(bool idle);

// Write the time now (about to power off).
void clockSave();

// Seconds since power-on. Unlike millis() it does not start again from 0 after 49 days.
uint32_t uptimeSecs();

// --- the rules on their own, for test/clock_test.cpp ---

// Has this clock been set since it was made, or is it still on its built-in start date?
bool clockIsSet(uint32_t t);

// Is it time to write the clock to flash? `saved` is the time last written (0 = none).
bool clockSaveDue(uint32_t uptime, uint32_t clock_now, uint32_t saved, bool saved_since_boot);

// Should the clock move forward to the saved time at power-on?
bool clockShouldAdopt(uint32_t clock_now, uint32_t saved);

// The phone says it is `phone`, the radio's clock says `radio`. True if the radio is so far
// ahead that its time must not be kept.
bool clockFarAhead(uint32_t phone, uint32_t radio);

}  // namespace meshusf

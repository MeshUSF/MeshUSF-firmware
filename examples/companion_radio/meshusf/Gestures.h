#pragma once

// MeshUSF one-button gesture detector: tap, and a two-stage hold.
//
//   SHORT   released before SELECT_HOLD_MS. Reported the moment the button is released.
//   SELECT  held past SELECT_HOLD_MS, then released before the screen's back time. Reported on
//           release, so a holder can still change their mind and keep holding for BACK.
//   BACK    still held at the back time (setBackAfter()). Reported right then, while held; the
//           release that follows is ignored. A screen without a back action has no back time:
//           there a release at any time after SELECT_HOLD_MS is a SELECT.
//   DOWN    raw press edge (after debounce), reported before the gesture is known. Used to
//           wake the screen and to cancel the cancel window.
//
// There is no double or triple press. (This replaced double click to select, after the
// V3 test, so fast tapping can never select by accident.)

#include <stdint.h>
#include "Config.h"

namespace meshusf {

enum class Gesture : uint8_t { NONE, DOWN, SHORT, SELECT, BACK };

// What the on-screen hold bar should show right now.
struct HoldState {
  uint8_t stage;     // 0: no bar; 1: filling toward SELECT; 2: SELECT ready (let go to select)
  float fraction;    // stage 1: progress to SELECT. stage 2: progress to BACK (1 if no back)
};

class Gestures {
  enum class State : uint8_t { IDLE, DOWN, SWALLOW };

  State _state;
  bool _raw;              // last raw reading
  bool _stable;           // debounced level
  uint32_t _raw_since;    // when _raw last changed
  uint32_t _down_at;      // start of the current press
  uint32_t _back_after;   // 0: no back here
  uint32_t _last_update;
  uint32_t _frozen;       // see frozenMs()
  uint8_t _on_time;       // goes up when update() is called on time, and down when it is late

public:
  Gestures() : _state(State::IDLE), _raw(false), _stable(false), _raw_since(0), _down_at(0),
               _back_after(BACK_HOLD_MS), _last_update(0), _frozen(0), _on_time(0) { }

  // How long to hold for BACK on the current screen, or 0 if it has none. Call before update().
  void setBackAfter(uint32_t ms) { _back_after = ms; }

  // Call every loop pass with the raw button level. Returns at most one event per call.
  Gesture update(uint32_t now, bool raw_pressed);

  // Ignore the rest of the current press, until the button is released. Use after a press
  // that only woke the screen or cancelled a countdown.
  void swallow();

  HoldState hold(uint32_t now) const;

  // True while the button is held (or a swallowed press has not been released yet).
  bool busy() const { return _state != State::IDLE; }

  // How long the radio was held up right before the last update() (a long write to flash), or 0.
  // Nobody was watching the button or the screen in that time, so it does not count: a tap that
  // ended in it is not a hold, and the cancel window should wait as well.
  uint32_t frozenMs() const { return _frozen; }

  // The button has just gone down, but not for long enough yet to count. DOWN is about to follow.
  bool pressComing() const { return _raw && !_stable; }
};

}  // namespace meshusf

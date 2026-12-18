#pragma once

// MeshUSF one-button gesture detector: tap, and a two-stage hold.
//
//   SHORT   released before SELECT_HOLD_MS. Reported the moment the button is released.
//   SELECT  held past SELECT_HOLD_MS, then released before BACK_HOLD_MS. Reported on release,
//           so a holder can still change their mind and keep holding for BACK.
//   BACK    still held at BACK_HOLD_MS. Reported right then, while held; the release that
//           follows is ignored. Only when back is enabled for the current screen; otherwise
//           a release at any time after SELECT_HOLD_MS is a SELECT.
//   DOWN    raw press edge (after debounce), reported before the gesture is known. Used to
//           wake the screen and to cancel the cancel window.
//
// There is no double or triple press. (This replaced double click to select, after the
// V3 test, so fast tapping can never select by accident.)

#include <stdint.h>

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
  bool _back_enabled;

public:
  Gestures() : _state(State::IDLE), _raw(false), _stable(false), _raw_since(0),
               _down_at(0), _back_enabled(true) { }

  // Whether the current screen has a BACK action. Call before update().
  void setBackEnabled(bool enabled) { _back_enabled = enabled; }

  // Call every loop pass with the raw button level. Returns at most one event per call.
  Gesture update(uint32_t now, bool raw_pressed);

  // Ignore the rest of the current press, until the button is released. Use after a press
  // that only woke the screen or cancelled a countdown.
  void swallow();

  HoldState hold(uint32_t now) const;

  // True while the button is held (or a swallowed press has not been released yet).
  bool busy() const { return _state != State::IDLE; }
};

}  // namespace meshusf

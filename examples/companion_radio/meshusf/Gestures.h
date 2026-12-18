#pragma once

// MeshUSF one-button gesture detector (PLAN.md "UI FRAMEWORK").
//
//   SHORT   press and release, with no second press within DOUBLE_CLICK_MS
//   DOUBLE  two presses, the second starting within DOUBLE_CLICK_MS of the first release
//   LONG    held for LONG_PRESS_MS; fires while still held, the moment the fill bar completes
//   DOWN    raw press edge (after debounce), reported before the gesture is known. Used to
//           wake the screen and to cancel the cancel window.
//
// There is no triple press: a third press simply starts a new gesture.
// A long press during the second press of a double click counts as LONG.
//
// Double click can be turned off per screen (setDoubleClick(false)). Then every tap is a
// SHORT, reported the moment the button is released instead of after DOUBLE_CLICK_MS, so
// quick taps on Home each move one item.

#include <stdint.h>

namespace meshusf {

enum class Gesture : uint8_t { NONE, DOWN, SHORT, DOUBLE, LONG };

class Gestures {
  enum class State : uint8_t { IDLE, DOWN1, WAIT2, DOWN2, SWALLOW };

  State _state;
  bool _raw;              // last raw reading
  bool _stable;           // debounced level
  uint32_t _raw_since;    // when _raw last changed
  uint32_t _down_at;      // start of the current press
  uint32_t _up_at;        // end of the first press (for the double-click window)
  bool _double_enabled;

public:
  Gestures() : _state(State::IDLE), _raw(false), _stable(false), _raw_since(0),
               _down_at(0), _up_at(0), _double_enabled(true) { }

  // Whether the current screen uses double click. Call before update().
  void setDoubleClick(bool enabled) { _double_enabled = enabled; }

  // Call every loop pass with the raw button level. Returns at most one event per call.
  Gesture update(uint32_t now, bool raw_pressed);

  // Ignore the rest of the current gesture (until the button is released), and drop a
  // pending single click. Use after a press that only woke the screen or cancelled.
  void swallow();

  // Fraction of the long press done, 0..1, while a press that could still become a long
  // press is held and FILL_BAR_DELAY_MS has passed. Returns -1 when no bar should show.
  float holdProgress(uint32_t now) const;

  // True while a gesture is in progress (pressed, or waiting for a possible second press).
  bool busy() const { return _state != State::IDLE; }
};

}  // namespace meshusf

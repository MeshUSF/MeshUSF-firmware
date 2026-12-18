#include "Gestures.h"
#include "Config.h"

namespace meshusf {

Gesture Gestures::update(uint32_t now, bool raw_pressed) {
  // Debounce: accept a new level once the raw pin has held it for DEBOUNCE_MS.
  if (raw_pressed != _raw) {
    _raw = raw_pressed;
    _raw_since = now;
  }
  bool edge_down = false, edge_up = false;
  if (_raw != _stable && (now - _raw_since) >= DEBOUNCE_MS) {
    _stable = _raw;
    if (_stable) edge_down = true; else edge_up = true;
  }

  switch (_state) {
    case State::IDLE:
      if (edge_down) {
        _state = State::DOWN1;
        _down_at = now;
        return Gesture::DOWN;
      }
      break;

    case State::DOWN1:
      if (edge_up) {
        if (!_double_enabled) {           // no double click here: report the tap now
          _state = State::IDLE;
          return Gesture::SHORT;
        }
        _state = State::WAIT2;
        _up_at = now;
      } else if (now - _down_at >= LONG_PRESS_MS) {
        _state = State::SWALLOW;          // ignore the release that follows
        return Gesture::LONG;
      }
      break;

    case State::WAIT2:
      if (!_double_enabled) {             // turned off while waiting (screen changed)
        _state = State::IDLE;
        return Gesture::SHORT;
      }
      if (edge_down) {
        _state = State::DOWN2;
        _down_at = now;
        return Gesture::DOWN;
      }
      if (now - _up_at >= DOUBLE_CLICK_MS) {
        _state = State::IDLE;
        return Gesture::SHORT;
      }
      break;

    case State::DOWN2:
      if (edge_up) {
        _state = State::IDLE;
        return Gesture::DOUBLE;
      }
      if (now - _down_at >= LONG_PRESS_MS) {
        _state = State::SWALLOW;
        return Gesture::LONG;
      }
      break;

    case State::SWALLOW:
      if (edge_up || !_stable) _state = State::IDLE;
      break;
  }
  return Gesture::NONE;
}

void Gestures::swallow() {
  _state = _stable ? State::SWALLOW : State::IDLE;
}

float Gestures::holdProgress(uint32_t now) const {
  if (_state != State::DOWN1 && _state != State::DOWN2) return -1.0f;
  uint32_t held = now - _down_at;
  if (held < FILL_BAR_DELAY_MS) return -1.0f;
  if (held >= LONG_PRESS_MS) return 1.0f;
  return (float)held / (float)LONG_PRESS_MS;
}

}  // namespace meshusf

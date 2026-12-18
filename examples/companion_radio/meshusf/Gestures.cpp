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
        _state = State::DOWN;
        _down_at = now;
        return Gesture::DOWN;
      }
      break;

    case State::DOWN: {
      uint32_t held = now - _down_at;
      if (edge_up) {
        _state = State::IDLE;
        return held >= SELECT_HOLD_MS ? Gesture::SELECT : Gesture::SHORT;
      }
      if (_back_enabled && held >= BACK_HOLD_MS) {
        _state = State::SWALLOW;   // ignore the release that follows
        return Gesture::BACK;
      }
      break;
    }

    case State::SWALLOW:
      if (edge_up || !_stable) _state = State::IDLE;
      break;
  }
  return Gesture::NONE;
}

void Gestures::swallow() {
  _state = _stable ? State::SWALLOW : State::IDLE;
}

HoldState Gestures::hold(uint32_t now) const {
  HoldState h = { 0, 0.0f };
  if (_state != State::DOWN) return h;
  uint32_t held = now - _down_at;
  if (held < FILL_BAR_DELAY_MS) return h;

  if (held < SELECT_HOLD_MS) {
    h.stage = 1;
    h.fraction = (float)held / (float)SELECT_HOLD_MS;
  } else {
    h.stage = 2;
    if (!_back_enabled) {
      h.fraction = 1.0f;
    } else {
      h.fraction = (float)(held - SELECT_HOLD_MS) / (float)(BACK_HOLD_MS - SELECT_HOLD_MS);
      if (h.fraction > 1.0f) h.fraction = 1.0f;
    }
  }
  return h;
}

}  // namespace meshusf

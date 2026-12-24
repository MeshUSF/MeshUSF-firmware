#include "Gestures.h"

namespace meshusf {

Gesture Gestures::update(uint32_t now, bool raw_pressed) {
  // See frozenMs(). A long gap only counts as one if they are rare: if a board always looked in this
  // seldom, leaving the gaps out would mean that no hold ever got long enough.
  uint32_t gap = now - _last_update;
  _last_update = now;
  bool late = gap > LOOP_FROZEN_MS;
  _frozen = late && _on_time >= 3 ? gap : 0;
  if (!late) _on_time = _on_time < 12 ? _on_time + 1 : 12;
  else _on_time = _on_time >= 3 ? _on_time - 3 : 0;   // so up to 4 right after each other all count
  _down_at += _frozen;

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
      if (_back_after != 0 && held >= _back_after) {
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
    if (_back_after <= SELECT_HOLD_MS) {
      h.fraction = 1.0f;
    } else {
      h.fraction = (float)(held - SELECT_HOLD_MS) / (float)(_back_after - SELECT_HOLD_MS);
      if (h.fraction > 1.0f) h.fraction = 1.0f;
    }
  }
  return h;
}

}  // namespace meshusf

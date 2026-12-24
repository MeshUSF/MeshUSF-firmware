#include "Ui.h"
#include "BoardAdapter.h"
#include "CannedCodes.h"
#include "Channels.h"
#include "Clock.h"
#include "Format.h"
#include "Send.h"
#include "Location.h"
#include "MeshUSF.h"
#include "ScreenText.h"
#include "SplashBitmap.h"
#include <Arduino.h>
#include <helpers/ui/DisplayDriver.h>
#include <stdio.h>
#include <string.h>

namespace meshusf {

// Scratch buffers for building row text. Static, so drawing does not put large arrays on the
// loop task's stack.
static char s_label[READABLE_LEN + 80];
static char s_text[READABLE_LEN];

static bool reached(uint32_t now, uint32_t t) { return (int32_t)(now - t) >= 0; }

static void formatTimeout(uint16_t secs, char* buf, int len) {
  if (secs < 60) snprintf(buf, len, "%us", (unsigned)secs);
  else           snprintf(buf, len, "%um", (unsigned)(secs / 60));
}

// ---------------------------------------------------------------- drawing text

static constexpr int LINE_MAX_CHARS = 72;   // more than fit across either screen, whatever they are

// Width in pixels of the first `len` characters of s. The V3's font code wraps at the edge of the
// screen even while it measures, so on its own it never reports more than one full line, however
// long the text is. Measuring in short pieces as well gets past that. The T114's rounds down, which
// could push the last column of text off the right edge.
static int textWidth(DisplayDriver& d, const char* s, int len) {
  static char part[LINE_MAX_CHARS + 1];
  if (len > LINE_MAX_CHARS) return 9999;
  memcpy(part, s, len);
  part[len] = 0;
  int whole = d.getTextWidth(part);
  int sum = 0;
  for (int at = 0; at < len; at += 8) {
    int n = len - at < 8 ? len - at : 8;
    memcpy(part, s + at, n);
    part[n] = 0;
    sum += d.getTextWidth(part);
  }
#ifdef ST7789   // T114
  if (len > 0) whole++;
#endif
  return sum > whole ? sum : whole;
}

static int textWidth(DisplayDriver& d, const char* s) { return textWidth(d, s, (int)strlen(s)); }

static void drawText(DisplayDriver& d, int x, int y, const char* s) {
  static char bytes[2 * LINE_MAX_CHARS + 1];
  hw::drawnText(s, bytes, sizeof(bytes));
  d.setCursor(x, y);
  d.print(bytes);
}

// Text that never takes more than max_w pixels: cut short with "..." if it has to be. (The
// display's own drawTextEllipsized() has the same blind spot on the V3, so it is not used.)
static void drawFit(DisplayDriver& d, int x, int y, int max_w, const char* s) {
  static char cut[LINE_MAX_CHARS + 4];
  if (textWidth(d, s) > max_w) {
    int n = 0;
    for (; s[n] && n < LINE_MAX_CHARS - 3; n++) {   // one more character while it still fits
      cut[n] = s[n];
      strcpy(&cut[n + 1], "...");
      if (textWidth(d, cut) > max_w) break;
    }
    strcpy(&cut[n], "...");
    s = cut;
  }
  drawText(d, x, y, s);
}

// Centred text that falls back to left-aligned with "..." if it is too wide.
static void drawCenteredFit(DisplayDriver& d, int y, const char* s) {
  int w = textWidth(d, s);
  if (w <= d.width()) drawText(d, (d.width() - w) / 2, y, s);
  else drawFit(d, 0, y, d.width(), s);
}

// ---------------------------------------------------------------- setup and loop

void Ui::begin(MessageStore* store, BaseChatMesh* mesh, uint32_t ble_pin) {
  _store = store;
  _mesh = mesh;
  _ble_pin = ble_pin;
  _toast[0] = 0;
  _action_label[0] = 0;
  _action_to[0] = 0;
  _result_title[0] = 0;
  _result_line1[0] = 0;
  _result_line2[0] = 0;

  uint32_t now = millis();
  loadSettings(_settings);
  // A new radio, or settings saved before the channel's tag was: the channel in that slot now
  // is the one meant. From here on, codes only go to that channel.
  if (_settings.channel_tag == 0) {
    _settings.channel_tag = channelTag(*_mesh, _settings.default_channel);
    if (_settings.channel_tag != 0) saveSettings(_settings);
  }
  if (_settings.auto_location) _auto.powerOn(uptimeSecs());
  _boot_at = now;
  _screen = Screen::SPLASH;
  _phone_connected = hw::phoneConnected();
  _next_batt_check = now;
  _low_save_at = now;

  DisplayDriver* d = hw::display();
  if (d) d->turnOn();
  _off_at = now + screenTimeoutMs();
  _dirty = true;
}

void Ui::loop() {
  DisplayDriver* d = hw::display();
  uint32_t now = millis();
  if (d == NULL) {   // a broken screen. The phone app still works, so look after the battery at least
    checkBattery(now);
    if (turningOff()) runShutdown(now);
    return;
  }

  _gestures.setBackAfter(backAfter());
  Gesture g = _gestures.update(now, hw::buttonPressed());
  _countdown_start += _gestures.frozenMs();   // nobody could see it or cancel it in that time
  if (g != Gesture::NONE) handleGesture(g, now);

  runTimers(now);

  if (!d->isOn()) return;

  // Redraw on any change, quickly while the fill bar or countdown is moving, and once a
  // second otherwise (message ages in the full-text header).
  bool animating = _gestures.hold(now).stage != 0 || _screen == Screen::COUNTDOWN;
  if (animating != _was_animating) {
    _was_animating = animating;
    _dirty = true;   // also removes the fill bar right after release
  }
  uint32_t interval = animating ? 40 : 1000;
  if (_dirty || (uint32_t)(now - _last_render) >= interval) {
    render(now);
    _last_render = now;
    _dirty = false;
  }
}

// Where the message that was at index i is, now that a new one went in at the top. An Auto
// location can have taken the place of an older one from the same person: whoever was on that
// one goes along to the new one.
static int movedTo(int i, const StoreChange& change) {
  if (change.index < 0 || i < change.index) return i + 1;
  return i == change.index ? 0 : i;
}

// Keep the reader on the message they were on, at the same height on the screen, so a hold
// always opens the one they were looking at. One exception: with the top message highlighted
// and nobody pressing, the highlight stays at the top, on the new message.
void Ui::keepChatPlace(int before, const StoreChange& change, uint32_t now) {
  int count = _store->count();
  bool page_moves = _chat_page > 0 && (change.index < 0 || _chat_page <= change.index);

  if (_screen == Screen::CHAT_TEXT) {
    int was = _open_idx;
    _open_idx = movedTo(was, change);
    if (_open_idx >= count) {   // it was the oldest, and the new message took its place
      goHome();
      return;
    }
    if (was == change.index) {
      _store->markRead(0);
      _scroll = 0;
      _wrap_dirty = true;
    }
    if (page_moves) _chat_page++;
    if (_open_idx >= _chat_page + CHAT_PAGE_SIZE) _chat_page = _open_idx - CHAT_PAGE_SIZE + 1;
    return;
  }

  if (_chat_page == 0 && _chat_sel == 0 && !_gestures.busy()) {
    if ((uint32_t)(now - _top_new_at) >= CHAT_TOP_GRACE_MS) _top_new = 0;
    _top_new = movedTo(_top_new, change);   // see handleGesture(): a press right after this meant that one
    _top_new_at = now;
    return;
  }

  bool on_more = before > CHAT_PAGE_SIZE && _chat_sel >= chatRows(before);
  int idx = movedTo(_chat_page + _chat_sel, change);   // where the highlighted message is now
  if (idx >= count) idx = count - 1;                   // it was the oldest, and is gone
  if (page_moves) _chat_page++;                        // the same messages stay in view

  if (on_more) {                                       // "Load more" stays highlighted
    if (_chat_page >= count) _chat_page = 0;
    _chat_sel = chatRows(count);
    return;
  }
  if (_chat_page > idx) _chat_page = idx;
  if (idx >= _chat_page + CHAT_PAGE_SIZE) _chat_page = idx - CHAT_PAGE_SIZE + 1;
  _chat_sel = idx - _chat_page;
}

void Ui::onStoreChanged(const StoreChange& change) {
  if (change.what == StoreChange::NOTHING) return;
  uint32_t now = millis();

  if (change.what == StoreChange::ADDED) {
    int before = _chat_count;
    _chat_count = _store->count();
    if (_screen == Screen::CHAT_LIST || _screen == Screen::CHAT_TEXT) keepChatPlace(before, change, now);
  } else if (change.index == _open_idx) {
    _wrap_dirty = true;   // the text of the open message changed
  }
  _dirty = true;
  if (!change.announce) return;   // our own message, or a small thing: no wake, no "New:"

  const StoredMsg* m = _store->get(0);
  if (m && !newestInView()) {
    char who[40], text[48];
    nameToScreenText(m->sender, who, sizeof(who));
    snprintf(text, sizeof(text), "New: %s", who[0] ? who : "message");
    showToast(text, now);
  }

  if (!turningOff()) wakeScreen(now, MESSAGE_WAKE_MS);
}

// ---------------------------------------------------------------- input

void Ui::handleGesture(Gesture g, uint32_t now) {
  DisplayDriver* d = hw::display();
  _dirty = true;

  if (g == Gesture::DOWN) {
    if (!d->isOn()) {                 // the first press only wakes the screen
      wakeScreen(now, screenTimeoutMs());
      _gestures.swallow();
      return;
    }
    _off_at = now + screenTimeoutMs();
    if (_screen == Screen::COUNTDOWN) {   // any press cancels
      _gestures.swallow();
      cancelAction(now);
      return;
    }
    if (_screen == Screen::RESULT) {      // any press dismisses
      _gestures.swallow();
      _screen = _return_screen;
      return;
    }
    // Pressed just as a new message took the top place in Chat: nobody can react that fast, so
    // they meant the message that was there.
    if (_screen == Screen::CHAT_LIST && _chat_page == 0 && _chat_sel == 0 && _top_new > 0
        && (uint32_t)(now - _top_new_at) < CHAT_TOP_GRACE_MS) {
      int last = chatRows(_store->count()) - 1;
      if (last > 0) _chat_sel = _top_new < last ? _top_new : last;
    }
    _top_new = 0;
    return;
  }

  _off_at = now + screenTimeoutMs();
  switch (g) {
    case Gesture::SHORT:  onShort(now); break;
    case Gesture::SELECT: onSelect(now); break;
    case Gesture::BACK:   onBack(now); break;
    default: break;
  }
}

void Ui::onShort(uint32_t now) {
  switch (_screen) {
    case Screen::SPLASH:   leaveSplash(now); break;
    case Screen::HOME:     _home_sel = (_home_sel + 1) % HOME_ITEMS; break;
    case Screen::CHAT_LIST: {
      int n = chatItemCount();
      if (n > 0) _chat_sel = (_chat_sel + 1) % n;
      break;
    }
    case Screen::CHAT_TEXT:
      if (_line_count > BODY_ROWS) {
        if (_scroll + BODY_ROWS >= _line_count) _scroll = 0;   // at the end: back to the top
        else _scroll += BODY_ROWS - 1;                         // keep one line for context
      }
      break;
    case Screen::SEND:     _send_sel = (_send_sel + 1) % SEND_ITEMS; break;
    case Screen::LOCATION: _loc_sel = (_loc_sel + 1) % LOCATION_ITEMS; break;
    case Screen::CHANNELS: {
      int row = highlightedChannel();
      if (row >= 0) _chan_slot = channelSlot(*_mesh, (row + 1) % channelCount(*_mesh));
      break;
    }
    case Screen::SETTINGS: _set_sel = (_set_sel + 1) % SETTINGS_ITEMS; break;
    default: break;
  }
}

// Hold 1 s and let go. What it does depends on the screen; selectLabel() names it.
void Ui::onSelect(uint32_t now) {
  switch (_screen) {
    case Screen::SPLASH: leaveSplash(now); break;
    case Screen::HOME:   enterMenu(_home_sel); break;

    case Screen::CHAT_LIST: {
      int count = _store->count();
      if (count == 0) break;
      if (_chat_sel < chatRows(count)) {         // open a message (instant, no cancel window)
        _open_idx = _chat_page + _chat_sel;
        _store->markRead(_open_idx);
        _scroll = 0;
        _wrap_dirty = true;
        _screen = Screen::CHAT_TEXT;
      } else {                                   // "Load more": next 5 older, then wrap
        _chat_page += CHAT_PAGE_SIZE;
        if (_chat_page >= count) _chat_page = 0;
        _chat_sel = 0;
      }
      break;
    }

    case Screen::CHAT_TEXT:
      // Nothing to select in a message, so this stage goes back to the Chat list with the
      // message still highlighted (the reader keeps their place). Holding on goes Home.
      if (_open_idx < _chat_page || _open_idx >= _chat_page + CHAT_PAGE_SIZE) {
        _chat_page = (_open_idx / CHAT_PAGE_SIZE) * CHAT_PAGE_SIZE;
      }
      _chat_sel = _open_idx - _chat_page;
      _screen = Screen::CHAT_LIST;
      break;

    case Screen::SEND:
    case Screen::LOCATION: {
      if (onSendingRow() && targetChannel() < 0) {   // say so now, not after a countdown
        _return_screen = _screen;
        showNotSent(SendResult::NO_CHANNEL, now);
      }
      else if (_screen == Screen::SEND) startAction(Action::SEND_CODE, _send_sel, true, now);
      else if (_loc_sel == 0) startAction(Action::LOCATION_SEND, 0, true, now);
      else startAction(Action::TOGGLE_AUTO, _settings.auto_location ? 0 : 1, false, now);
      break;
    }

    case Screen::CHANNELS: {
      int row = highlightedChannel();
      if (row < 0) break;
      int slot = channelSlot(*_mesh, row);
      if (slot == targetChannel()) {
        _return_screen = Screen::CHANNELS;
        showResult("No change", "Already in use", "", now);
      } else {
        startAction(Action::SET_CHANNEL, slot, false, now);
      }
      break;
    }

    case Screen::SETTINGS:
      if (_set_sel == 0) {
        startAction(Action::SET_TIMEOUT, (_settings.timeout_idx + 1) % SCREEN_TIMEOUT_COUNT, false, now);
      } else if (_set_sel == 1) {
        startAction(Action::SET_CANCEL, _settings.cancel_window ? 0 : 1, false, now);
      } else {
        startAction(Action::POWER_OFF, 0, false, now);
      }
      break;

    default: break;
  }
}

// Still holding after backAfter(). backLabel() names it; it is NULL where there is no back.
void Ui::onBack(uint32_t now) {
  switch (_screen) {
    case Screen::SPLASH:
      // Stock MeshCore behaviour, kept on purpose: a long hold right after power-on opens the
      // USB serial setup console (CLI Rescue). Only from the boot screen, so that nobody who is
      // just holding on in a menu ends up there.
      _mesh->enterCLIRescue();
      _screen = Screen::RECOVERY;
      break;
    case Screen::RECOVERY:   // the way out: see runRestart()
      _restart = true;
      break;
    case Screen::CHAT_LIST: case Screen::CHAT_TEXT: case Screen::CHANNELS: case Screen::SETTINGS:
      goHome();
      break;
    case Screen::SEND: case Screen::LOCATION: {
      bool sending = onSendingRow();
      goHome();
      if (sending) showToast("Nothing was sent", now);   // somebody may have held on to send it
      break;
    }
    default:
      break;
  }
}

bool Ui::onSendingRow() const {
  return _screen == Screen::SEND || (_screen == Screen::LOCATION && _loc_sel == 0);
}

const char* Ui::selectLabel() const {
  switch (_screen) {
    case Screen::SPLASH:    return "Home";
    case Screen::HOME:      return "Open";
    case Screen::CHAT_LIST: {
      int count = _store->count();
      if (count == 0) return NULL;
      return _chat_sel < chatRows(count) ? "Open" : "More";
    }
    case Screen::CHAT_TEXT: return "Chat";
    case Screen::SEND:      return "Send";
    case Screen::LOCATION:  return _loc_sel == 0 ? "Send" : "Change";
    case Screen::CHANNELS:  return channelCount(*_mesh) > 0 ? "Switch" : NULL;
    case Screen::SETTINGS:  return _set_sel == SETTINGS_ITEMS - 1 ? "Turn off" : "Change";
    default:                return NULL;
  }
}

const char* Ui::backLabel() const {
  switch (_screen) {
    case Screen::SPLASH:   return "Recovery";
    case Screen::RECOVERY: return "Restart";
    case Screen::CHAT_LIST: case Screen::CHAT_TEXT:
    case Screen::SEND: case Screen::LOCATION: case Screen::CHANNELS: case Screen::SETTINGS:
      return "Home";
    default:
      return NULL;
  }
}

uint32_t Ui::backAfter() const {
  if (backLabel() == NULL) return 0;
  return _screen == Screen::SPLASH ? RECOVERY_HOLD_MS : BACK_HOLD_MS;
}

void Ui::leaveSplash(uint32_t now) {
  goHome();
  if (!radioIsNew()) return;
  // Straight out of the box it is on another frequency than the team, and has no name or channel.
  _return_screen = Screen::HOME;
  showResult("New radio", "Set it up in the", "phone app first", now, NEW_RADIO_SHOW_MS);
}

void Ui::enterMenu(int home_item) {
  _home_sel = home_item;
  switch (home_item) {
    case 0:
      _chat_page = 0;
      _chat_sel = 0;
      _chat_count = _store->count();
      _top_new = 0;
      _store->markAllSeen();   // opening Chat clears the Home "N new" count
      _toast[0] = 0;
      _screen = Screen::CHAT_LIST;
      break;
    case 1: _send_sel = 0; _screen = Screen::SEND; break;
    case 2: _loc_sel = 0; _screen = Screen::LOCATION; break;
    case 3: {   // opens on the one in use
      int slot = targetChannel();
      _chan_slot = slot >= 0 ? slot : 0;
      _screen = Screen::CHANNELS;
      break;
    }
    default: _set_sel = 0; _screen = Screen::SETTINGS; break;
  }
}

void Ui::goHome() {
  _screen = Screen::HOME;   // _home_sel stays on the tile we came from
  _dirty = true;
}

// ---------------------------------------------------------------- actions

void Ui::startAction(Action a, int arg, bool is_send, uint32_t now) {
  _action = a;
  _action_arg = arg;
  _action_tag = a == Action::SET_CHANNEL ? channelTag(*_mesh, arg) : _settings.channel_tag;
  _action_is_send = is_send;
  describeAction(a, arg, _action_label, sizeof(_action_label));
  _action_to[0] = 0;
  if (is_send) {
    char name[36];
    targetName(name, sizeof(name));
    snprintf(_action_to, sizeof(_action_to), "To: %s", name);
  }
  _return_screen = _screen;

  // Settings > Cancel window: Off. Power off always gets the countdown: turning the radio
  // back on takes the RST button, so it must never happen by accident.
  if (!_settings.cancel_window && a != Action::POWER_OFF) {
    runAction(now);
    return;
  }
  _countdown_start = now;
  _screen = Screen::COUNTDOWN;
}

void Ui::runAction(uint32_t now) {
  // The phone app can change the channels during the countdown, so look the channel up again:
  // the code goes to the one the screen named, or nowhere.
  int to = findChannel(*_mesh, _action_tag, _settings.default_channel);
  switch (_action) {
    case Action::SEND_CODE: {   // to the default channel, like the phone app would
      SendResult r = sendChannelText(to, CANNED_CODES[_action_arg]);
      if (r == SendResult::SENT) showResult("Sent", _action_label, _action_to, now);   // channel messages have no ack
      else showNotSent(r, now);
      break;
    }
    case Action::LOCATION_SEND: {   // GPS, else phone, else saved location
      Position used;
      SendResult r = sendPosition(to, false, used);
      if (r == SendResult::SENT) {
        _auto.sent(uptimeSecs());   // the next Auto one counts from here
        char from[24];
        describePosition(used, from, sizeof(from));
        showResult("Sent", from, _action_to, now);
      } else {
        showNotSent(r, now);
      }
      break;
    }
    case Action::TOGGLE_AUTO: {
      _settings.auto_location = _action_arg != 0;
      _auto.turnedOff();
      _auto_radio_busy = false;
      char next[24] = "";
      if (_settings.auto_location && _auto.secsLeft(uptimeSecs()) > 0) autoNextText(next, sizeof(next));
      saveAndShow(now, next);
      const char* problem = autoProblem();
      if (_settings.auto_location && problem != NULL) {
        showResult(_action_label, "Can't send yet:", problem, now, PROBLEM_SHOW_MS);
      }
      break;
    }
    case Action::SET_CHANNEL:
      if (_action_tag == 0 || channelTag(*_mesh, _action_arg) != _action_tag) {
        showResult("Not saved", "The phone changed", "the channels", now, PROBLEM_SHOW_MS);
        break;
      }
      _settings.default_channel = (uint8_t)_action_arg;
      _settings.channel_tag = _action_tag;
      saveAndShow(now);
      break;
    case Action::SET_TIMEOUT:
      _settings.timeout_idx = (uint8_t)_action_arg;
      _off_at = now + screenTimeoutMs();
      saveAndShow(now);
      break;
    case Action::SET_CANCEL:
      _settings.cancel_window = _action_arg != 0;
      saveAndShow(now);
      break;
    case Action::POWER_OFF:
      startShutdown(Screen::POWER_OFF, POWER_OFF_MAX_MS, now);
      break;
    default:
      _screen = _return_screen;
      break;
  }
  _action = Action::NONE;
}

// "Press any to cancel" was pressed.
void Ui::cancelAction(uint32_t now) {
  const char* line = _action == Action::POWER_OFF ? "Still on"
                   : _action_is_send ? "Nothing was sent" : "Nothing changed";
  _action = Action::NONE;
  showResult("Cancelled", line, "", now);
}

// The setting is already in use; keep it for the next power-on too.
void Ui::saveAndShow(uint32_t now, const char* line2) {
  showResult(saveSettings(_settings) ? "Saved" : "Not saved", _action_label, line2, now);
}

void Ui::showResult(const char* title, const char* line1, const char* line2, uint32_t now,
                    uint32_t for_ms) {
  snprintf(_result_title, sizeof(_result_title), "%s", title);
  snprintf(_result_line1, sizeof(_result_line1), "%s", line1);
  snprintf(_result_line2, sizeof(_result_line2), "%s", line2);
  _result_until = now + for_ms;
  if ((int32_t)(_result_until - _off_at) > 0) _off_at = _result_until;   // stays on to be read
  _screen = Screen::RESULT;
  _dirty = true;
}

// A line at the top of the menus for a moment.
void Ui::showToast(const char* text, uint32_t now) {
  snprintf(_toast, sizeof(_toast), "%s", text);
  _toast_until = now + TOAST_MS;
  _dirty = true;
}

void Ui::showNotSent(SendResult r, uint32_t now) {
  if (r == SendResult::NO_CHANNEL) {
    showResult("Not sent", "No channel set. See", "Home > Channels", now, PROBLEM_SHOW_MS);
  } else if (r == SendResult::NO_LOCATION) {
    showResult("Not sent", "No location set", "", now, PROBLEM_SHOW_MS);
  } else {
    showResult("Not sent", "Radio busy, try again", "", now, PROBLEM_SHOW_MS);
  }
}

// ---------------------------------------------------------------- timers

uint32_t Ui::screenTimeoutMs() const {
  return (uint32_t)SCREEN_TIMEOUT_SECS[_settings.timeout_idx] * 1000UL;
}

void Ui::wakeScreen(uint32_t now, uint32_t on_for_ms) {
  DisplayDriver* d = hw::display();
  if (d == NULL) return;   // a message can come in on a radio with a broken screen
  uint32_t until = now + on_for_ms;
  if (!d->isOn()) {
    d->turnOn();
    _off_at = until;
  } else if ((int32_t)(until - _off_at) > 0) {
    _off_at = until;   // only ever extend
  }
  _dirty = true;
}

void Ui::runTimers(uint32_t now) {
  DisplayDriver* d = hw::display();

  // The boot screen stays while the button is held: that may become a recovery hold.
  if (_screen == Screen::SPLASH && (uint32_t)(now - _boot_at) >= SPLASH_MS && !_gestures.busy()
      && !_gestures.pressComing()) {
    leaveSplash(now);
  }
  if (_screen == Screen::COUNTDOWN && (uint32_t)(now - _countdown_start) >= CANCEL_WINDOW_MS
      && !_gestures.pressComing()) {   // pressed just in time: that still cancels
    runAction(now);
  }
  if (_screen == Screen::RESULT && reached(now, _result_until)) {
    _screen = _return_screen;
    _dirty = true;
  }
  runAutoLocation();
  if (_toast[0] && reached(now, _toast_until)) {
    _toast[0] = 0;
    _dirty = true;
  }
  if (reached(now, _next_status_poll)) {
    bool c = hw::phoneConnected();
    if (c != _phone_connected) {
      _phone_connected = c;
      _dirty = true;
    }
    bool plugged = hw::externalPower();
    if (plugged != _plugged) {
      _plugged = plugged;
      _battery.reset();          // charging changes the voltage at once: show the new level soon
      _next_batt_check = now;
      _dirty = true;
    }
    _next_status_poll = now + STATUS_POLL_MS;
  }

  checkBattery(now);
  if (turningOff()) {
    runShutdown(now);
    return;
  }
  if (_restart) {
    runRestart(now);
    return;
  }

  // Screen timeout: turn off and return to Home. Never during a countdown or a press.
  if (d->isOn() && _screen != Screen::COUNTDOWN && !_gestures.busy() && reached(now, _off_at)) {
    d->turnOff();
    if (_screen != Screen::RECOVERY) {
      _screen = Screen::HOME;
      _home_sel = 0;
    }
    _toast[0] = 0;
  }
}

void Ui::checkBattery(uint32_t now) {
  // Not during a countdown, or while the outcome is up: turning off then would drop what is about
  // to be sent, or hide that it was.
  if (turningOff() || _screen == Screen::COUNTDOWN || _screen == Screen::RESULT) return;
  if (!reached(now, _next_batt_check)) return;
  _next_batt_check = now + BATTERY_POLL_MS;
  uint16_t mv = hw::battMilliVolts();
  _battery.add(mv);
#ifdef AUTO_SHUTDOWN_MILLIVOLTS
  // Same rule as the stock UI: shut down below the threshold unless on external power.
  if (mv > 0 && mv < AUTO_SHUTDOWN_MILLIVOLTS && !hw::externalPower()) {
    startShutdown(Screen::LOW_BATTERY, LOW_BATT_MAX_MS, now);
  }
#else
  // MeshCore has no such rule for the T114: it runs until its battery gives out, without warning.
  // So from LOW on, the phone's messages are kept in flash while it is still running.
  if (!reached(now, _low_save_at)) return;
  if (!_battery.low() || hw::externalPower() || _screen == Screen::RECOVERY) {
    _low_save_at = now;   // the first one is due as soon as it is LOW
  } else if (idle()) {
    _low_save_at = now + LOW_BATT_SAVE_MS;
    phoneQueueSave();
  }
#endif
}

// Location > Auto: post the position every 10 minutes (it shows in Chat as yours). One that cannot
// go out is tried again every few seconds; Home and the Location screen say so in the meantime.
void Ui::runAutoLocation() {
  if (!_settings.auto_location || !_auto.due(uptimeSecs())) return;
  if (_screen == Screen::COUNTDOWN || turningOff()) return;
  Position used;
  SendResult r = sendPosition(targetChannel(), true, used);
  if (r == SendResult::SENT) _auto.sent(uptimeSecs());
  else _auto.notSent(uptimeSecs());
  _auto_radio_busy = r == SendResult::FAILED;
  _dirty = true;
}

void Ui::autoNextText(char* buf, int len) {
  uint32_t secs = _auto.secsLeft(uptimeSecs());
  char left[12];
  formatAge(secs < 60 ? secs : secs + 59, left, sizeof(left));   // minutes rounded up
  snprintf(buf, len, "Next one in %s", left);
}

const char* Ui::autoProblem() {
  if (targetChannel() < 0) return "No channel set";
  if (currentPosition().source == LocSource::NONE) return "No location set";
  return _auto_radio_busy ? "Radio busy" : NULL;
}

void Ui::startShutdown(Screen s, uint32_t max_ms, uint32_t now) {
  _screen = s;
  _off_by = now + max_ms;
  nextOffStep(OffStep::SAVE, now);
  wakeScreen(now, max_ms);
}

void Ui::nextOffStep(OffStep step, uint32_t now) {
  _off_step = step;
  _step_at = now;
  _radio_busy_at = now;
  _dirty = true;
}

// Turning off:
//   SAVE  "Saving...". What is being sent goes out first, then everything is written to flash.
//   READ  "To turn back on, press RST", and what was kept for the phone. The mesh has stopped by now
//         (allSaved()), so nothing more is written: RST in the middle of that can cost a T114 its
//         contacts, or its own key.
void Ui::runShutdown(uint32_t now) {
  uint32_t in_step = now - _step_at;
  if (_off_step == OffStep::SAVE) {
    if (stillSending()) _radio_busy_at = now;
    bool sent = (uint32_t)(now - _radio_busy_at) >= RADIO_QUIET_MS || reached(now, _off_by);
    if (in_step < SAVING_SHOW_MS || !sent) return;
    _queue_saved = saveBeforePowerOff();
    nextOffStep(OffStep::READ, millis());   // not `now`: saving can take a while
    return;
  }
  if (in_step < (_screen == Screen::POWER_OFF ? POWER_OFF_SHOW_MS : LOW_BATT_SHOW_MS)) return;
  if (hw::display() != NULL) hw::display()->turnOff();
  hw::powerOff();   // does not return
}

// Leaving recovery mode, once the button is up: at its start, the T114 takes a button that is down to
// mean its own update mode. Saving gives somebody time to press again, so look once more after it.
void Ui::runRestart(uint32_t now) {
  bool up = !_gestures.busy() && !_gestures.pressComing();
  if (up != _restarting) {
    _restarting = up;
    _step_at = now;
    _dirty = true;
  }
  if (!_restarting || (uint32_t)(now - _step_at) < SAVING_SHOW_MS) return;
  saveBeforePowerOff();
  if (!hw::buttonPressed()) hw::reboot();   // does not return
}

// ---------------------------------------------------------------- drawing

void Ui::render(uint32_t now) {
  DisplayDriver& d = *hw::display();
  d.startFrame();
  d.setTextSize(1);
  d.setColor(UIColor::primary_txt);

  char right[16];
  char footer[48];
  footer[0] = 0;

  switch (_screen) {
    case Screen::SPLASH:   // SCOPE shield; the pairing PIN is on Home, which follows
      d.drawXbm(0, 0, SPLASH_BITMAP, SPLASH_W, SPLASH_H);
      break;
    case Screen::HOME:
      drawHome(d);
      break;
    case Screen::CHAT_LIST:
      drawChatList(d);
      break;
    case Screen::CHAT_TEXT:
      drawChatText(d);
      break;
    case Screen::SEND: {
      snprintf(right, sizeof(right), "%d/%d", _send_sel + 1, SEND_ITEMS);
      drawHeader(d, "Send", right);
      drawList(d, SEND_ITEMS, _send_sel);
      char ch[36];
      targetName(ch, sizeof(ch));
      snprintf(footer, sizeof(footer), "To: %s", ch);
      drawFooter(d, footer);
      break;
    }
    case Screen::LOCATION:
      drawLocation(d);
      break;
    case Screen::CHANNELS:
      drawChannels(d);
      break;
    case Screen::SETTINGS: {
      snprintf(right, sizeof(right), "%d/%d", _set_sel + 1, SETTINGS_ITEMS);
      drawHeader(d, "Settings", right);
      drawList(d, SETTINGS_ITEMS, _set_sel);
      char name[36];
      nameToScreenText(radioName(), name, sizeof(name));
      snprintf(footer, sizeof(footer), "Name: %s", name);
      drawFooter(d, footer);
      break;
    }
    case Screen::COUNTDOWN:
      drawCountdown(d, now);
      break;
    case Screen::RESULT:
      drawCentered(d, _result_title, _result_line1, _result_line2);
      break;
    case Screen::RECOVERY:
      drawHeader(d, "Recovery mode", "");
      drawRow(d, 0, "USB serial console", false);
      drawRow(d, 1, "Phone app paused", false);
      drawRow(d, 2, _restarting ? "Restarting..." : _restart ? "Let go to restart" : "Hold 2s to restart", false);
      break;
    case Screen::LOW_BATTERY:
    case Screen::POWER_OFF:
      drawShutdown(d);
      break;
  }

  // Overlays: "New: <sender>" on the top line, and the hold bar on the bottom line. The hold uses
  // the top line as well, and then it wins.
  bool menu = _screen == Screen::HOME || _screen == Screen::CHAT_LIST || _screen == Screen::CHAT_TEXT
           || _screen == Screen::SEND || _screen == Screen::LOCATION || _screen == Screen::CHANNELS
           || _screen == Screen::SETTINGS;
  if (_toast[0] && menu) drawTopLine(d, _toast);
  HoldState h = _gestures.hold(now);
  if (h.stage != 0 && (menu || _screen == Screen::SPLASH || _screen == Screen::RECOVERY)) {
    drawHoldOverlay(d, h);
  }

  d.endFrame();
}

void Ui::drawHeader(DisplayDriver& d, const char* left, const char* right) {
  d.setColor(UIColor::primary_txt);
  int rw = 0;
  if (right && right[0]) {
    rw = textWidth(d, right);
    drawText(d, d.width() - rw, 1, right);
  }
  drawFit(d, 0, 1, d.width() - rw - 4, left);
  d.fillRect(0, HEADER_H, d.width(), 1);
}

// Over the header, inverted.
void Ui::drawTopLine(DisplayDriver& d, const char* text) {
  d.setColor(UIColor::primary_txt);
  d.fillRect(0, 0, d.width(), HEADER_H);
  d.setColor(UIColor::window_bkg);
  drawFit(d, 1, 1, d.width() - 2, text);
  d.setColor(UIColor::primary_txt);
}

void Ui::drawRow(DisplayDriver& d, int row, const char* text, bool selected, int row_h, int indent) {
  int y = BODY_Y + row * row_h;
  d.setColor(UIColor::primary_txt);
  if (selected) {   // inverted bar
    d.fillRect(0, y, d.width(), row_h - ROW_GAP);
    d.setColor(UIColor::window_bkg);
  }
  drawFit(d, 2 + indent, y + 1, d.width() - 4 - indent, text);
  d.setColor(UIColor::primary_txt);
}

static int firstRow(int sel, int rows) { return sel < rows ? 0 : sel - rows + 1; }   // keeps the selection visible

void Ui::drawList(DisplayDriver& d, int count, int sel, int rows, int row_h) {
  int top = firstRow(sel, rows);
  for (int row = 0; row < rows && top + row < count; row++) {
    itemLabel(_screen, top + row, s_label, sizeof(s_label));
    drawRow(d, row, s_label, top + row == sel, row_h);
  }
}

void Ui::drawFooter(DisplayDriver& d, const char* text) {
  d.setColor(UIColor::primary_txt);
  drawFit(d, 0, FOOTER_Y, d.width(), text);
}

void Ui::drawBar(DisplayDriver& d, float fraction) {
  int w = d.width();
  d.setColor(UIColor::primary_txt);
  d.drawRect(0, FILL_BAR_Y, w, FILL_BAR_H);
  if (fraction > 1.0f) fraction = 1.0f;
  int fw = (int)(fraction * (w - 4));
  if (fw > 0) d.fillRect(2, FILL_BAR_Y + 2, fw, FILL_BAR_H - 4);
}

// Bottom line while the button is held (simplified after the V3 test):
//   stage 1: "Open" and a bar filling toward select (1 s).
//   stage 2: the label goes; the bar refills toward back and the top line says
//            "Keep holding: Home". Where there is no back (Home), "Open" stays, inverted,
//            because nothing switches.
void Ui::drawHoldOverlay(DisplayDriver& d, const HoldState& h) {
  const char* sel = selectLabel();
  const char* back = backLabel();
  int w = d.width();

  const char* text = "";
  if (h.stage == 1 || !back) text = sel ? sel : "";

  d.setColor(UIColor::window_bkg);
  d.fillRect(0, FOOTER_Y, w, d.height() - FOOTER_Y);   // clear the bottom line
  d.setColor(UIColor::primary_txt);
  int bx = 0;
  if (text[0]) {
    bx = textWidth(d, text) + 4;
    if (h.stage == 2) {                                // ready, nothing to switch to: inverted
      d.fillRect(0, FOOTER_Y, bx, d.height() - FOOTER_Y);
      d.setColor(UIColor::window_bkg);
    }
    drawText(d, 2, FOOTER_Y, text);
    bx += 3;
  }

  d.setColor(UIColor::primary_txt);
  int bw = w - bx;
  if (bw > 8) {
    d.drawRect(bx, FOOTER_Y, bw, d.height() - FOOTER_Y);
    float f = h.fraction > 1.0f ? 1.0f : h.fraction;
    int fw = (int)(f * (bw - 4));
    if (fw > 0) d.fillRect(bx + 2, FOOTER_Y + 2, fw, d.height() - FOOTER_Y - 4);
  }

  if (h.stage == 2 && back) {                          // say what holding on will do
    char top[28];
    snprintf(top, sizeof(top), "Keep holding: %s", back);
    if (textWidth(d, top) > w - 2) snprintf(top, sizeof(top), "Hold more: %s", back);   // "Recovery" on the V3
    drawTopLine(d, top);
  }
}

void Ui::drawCentered(DisplayDriver& d, const char* big, const char* line1, const char* line2) {
  d.setColor(UIColor::primary_txt);
  d.setTextSize(2);
  drawCenteredFit(d, 12, big);
  d.setTextSize(1);
  if (line1 && line1[0]) drawCenteredFit(d, 36, line1);
  if (line2 && line2[0]) drawCenteredFit(d, 48, line2);
}

// Power off or low battery, and what became of the messages that the phone has not picked up.
void Ui::drawShutdown(DisplayDriver& d) {
  bool off = _screen == Screen::POWER_OFF;
  d.setColor(UIColor::primary_txt);
  d.setTextSize(2);
  drawCenteredFit(d, 4, off ? "Power off" : "Low batt");
  d.setTextSize(1);
  if (_off_step != OffStep::READ) {
    drawCenteredFit(d, 26, "Saving...");
    return;
  }
  drawCenteredFit(d, 26, off ? "To turn back on," : "Shutting down");
  if (off) drawCenteredFit(d, 36, "press RST");
  if (_queue_saved.waiting > 0) {
    char line[24];
    if (_queue_saved.kept >= _queue_saved.waiting) snprintf(line, sizeof(line), "Kept for phone: %d", _queue_saved.kept);
    else if (_queue_saved.kept > 0) snprintf(line, sizeof(line), "Kept %d of %d msgs", _queue_saved.kept, _queue_saved.waiting);
    else snprintf(line, sizeof(line), "Phone msgs not kept");
    drawCenteredFit(d, 50, line);
  }
}

void Ui::drawHome(DisplayDriver& d) {
  char right[8];
  snprintf(right, sizeof(right), "%d/%d", _home_sel + 1, HOME_ITEMS);
  drawHeader(d, "MeshUSF", right);
  drawBattery(d, d.width() - textWidth(d, right) - 7);
  drawList(d, HOME_ITEMS, _home_sel);

  char footer[24] = "";
  if (_phone_connected) snprintf(footer, sizeof(footer), "Phone connected");
  else if (_ble_pin != 0) snprintf(footer, sizeof(footer), "PIN %06lu", (unsigned long)_ble_pin);
  if (footer[0]) drawFooter(d, footer);
}

static const uint8_t BOLT_ICON[] = { 0x10, 0x20, 0x60, 0xF8, 0x30, 0x20, 0x40 };   // 5x7: plugged in

// Battery on Home, ending at x = right: a bolt while plugged in, a battery picture, and "87%",
// or "LOW" in inverse when it is close to giving out.
void Ui::drawBattery(DisplayDriver& d, int right) {
  if (!_battery.known()) return;
  bool low = _battery.low() && !_plugged;
  char text[8];
  if (low) snprintf(text, sizeof(text), "LOW");
  else snprintf(text, sizeof(text), "%d%%", _battery.percent());

  d.setColor(UIColor::primary_txt);
  int x = right - textWidth(d, text);
  if (low) {
    d.fillRect(x - 1, 0, right - x + 2, HEADER_H - 1);
    d.setColor(UIColor::window_bkg);
  }
  drawText(d, x, 1, text);
  d.setColor(UIColor::primary_txt);

  const int W = 13, H = 7;                       // outline, without the 1-pixel tip
  x -= W + 4;
  d.drawRect(x, 1, W, H);
  d.fillRect(x + W, 3, 1, H - 4);
  int fill = low ? 1 : (_battery.percent() * (W - 4) + 50) / 100;
  if (fill > 0) d.fillRect(x + 2, 3, fill, H - 4);
  if (_plugged) d.drawXbm(x - 7, 1, BOLT_ICON, 8, sizeof(BOLT_ICON));
}

void Ui::drawLocation(DisplayDriver& d) {
  char right[8], line[24];
  snprintf(right, sizeof(right), "%d/%d", _loc_sel + 1, LOCATION_ITEMS);
  drawHeader(d, "Location", right);
  drawList(d, LOCATION_ITEMS, _loc_sel);

  const char* problem = autoProblem();
  if (_settings.auto_location) {   // right above the footer, which gives the reason
    if (problem != NULL) snprintf(line, sizeof(line), "Can't send now:");
    else autoNextText(line, sizeof(line));
    drawRow(d, BODY_ROWS - 1, line, false);
  }
  if (problem == NULL) describePosition(currentPosition(), line, sizeof(line));   // what "Send now" would send
  drawFooter(d, problem != NULL ? problem : line);
}

static const uint8_t CHECK_ICON[] = { 0x02, 0x06, 0x8C, 0xD8, 0x70, 0x20 };   // 7x6: the channel in use

void Ui::drawChannels(DisplayDriver& d) {
  int count = channelCount(*_mesh), sel = highlightedChannel(), in_use = targetChannel();
  char line[48];
  snprintf(line, sizeof(line), "%d/%d", sel + 1, count);
  drawHeader(d, "Channels", line);
  if (count == 0) {
    drawCenteredFit(d, 24, "No channels yet");
    drawCenteredFit(d, 36, "Add one in the app");
    return;
  }
  int top = firstRow(sel, BODY_ROWS);
  for (int row = 0; row < BODY_ROWS && top + row < count; row++) {
    bool selected = top + row == sel;
    itemLabel(Screen::CHANNELS, top + row, s_label, sizeof(s_label));
    drawRow(d, row, s_label, selected, ROW_H, 9);
    if (channelSlot(*_mesh, top + row) == in_use) {
      if (selected) d.setColor(UIColor::window_bkg);
      d.drawXbm(2, BODY_Y + row * ROW_H + 2, CHECK_ICON, 8, sizeof(CHECK_ICON));
      d.setColor(UIColor::primary_txt);
    }
  }
  char name[36] = "none";
  if (in_use >= 0) channelName(in_use, name, sizeof(name));
  snprintf(line, sizeof(line), "In use: %s", name);
  drawFooter(d, line);
}

void Ui::drawChatList(DisplayDriver& d) {
  int count = _store->count();
  _chat_count = count;
  if (count == 0) {
    _chat_page = 0;
    _chat_sel = 0;
    drawHeader(d, "Chat", "0/0");
    d.setColor(UIColor::primary_txt);
    drawCenteredFit(d, 30, "No messages yet");
    return;
  }
  if (_chat_page >= count) _chat_page = 0;   // the store may have been cleared
  int n = chatItemCount();
  if (_chat_sel >= n) _chat_sel = 0;

  int last = _chat_page + CHAT_PAGE_SIZE;
  if (last > count) last = count;
  char left[24], right[12];
  snprintf(left, sizeof(left), "Chat %d-%d/%d", _chat_page + 1, last, count);
  snprintf(right, sizeof(right), "%d/%d", _chat_sel + 1, n);
  drawHeader(d, left, right);
  // While the hold bar covers the bottom line, show 4 rows so the highlighted one stays visible.
  int rows = _gestures.hold(millis()).stage != 0 ? CHAT_ROWS - 1 : CHAT_ROWS;
  drawList(d, n, _chat_sel, rows, CHAT_ROW_H);
}

void Ui::drawChatText(DisplayDriver& d) {
  const StoredMsg* m = _store->get(_open_idx);
  if (m == NULL) {
    drawHeader(d, "Chat", "");
    drawCenteredFit(d, 30, "Message gone");
    return;
  }
  if (_wrap_dirty) layoutOpenMessage(d);

  char who[48], place[40], age[12], right[56];
  writerName(*m, who, sizeof(who));
  placeName(*m, false, place, sizeof(place));
  formatAge(uptimeSecs() - m->arrived, age, sizeof(age));
  snprintf(right, sizeof(right), "%s %s", _place_on_top ? place : "", age);
  drawHeader(d, who, right);

  d.setColor(UIColor::primary_txt);
  for (int row = 0; row < BODY_ROWS; row++) {
    int line = _scroll + row;
    if (line >= _line_count) break;
    memcpy(s_label, &_disp_text[_line_start[line]], _line_len[line]);
    s_label[_line_len[line]] = 0;
    drawText(d, 1, BODY_Y + row * ROW_H + 1, s_label);
  }

  if (_line_count > BODY_ROWS) {   // more text than fits: say how to see it
    int last = _scroll + BODY_ROWS;
    if (last > _line_count) last = _line_count;
    bool at_end = last >= _line_count;
    char pos[16];
    snprintf(pos, sizeof(pos), "%d-%d/%d", _scroll + 1, last, _line_count);
    int pw = textWidth(d, pos);
    drawText(d, d.width() - pw, FOOTER_Y, pos);
    drawFit(d, 0, FOOTER_Y, d.width() - pw - 4, at_end ? "Press: top" : "Press: more");
  } else {
    drawFit(d, 0, FOOTER_Y, d.width(), "Hold: back");
  }
}

// Decides what goes on the top line, and splits the text into lines.
void Ui::layoutOpenMessage(DisplayDriver& d) {
  _wrap_dirty = false;
  _line_count = 0;
  const StoredMsg* m = _store->get(_open_idx);
  if (m == NULL) return;

  // Who wrote it, where, and how old it is, if all of that fits. If not, the person's name gets
  // the room, and "where" becomes the first line of the text.
  int n = 0;
  writerName(*m, s_label, sizeof(s_label));
  int who_w = textWidth(d, s_label);
  placeName(*m, false, s_label, sizeof(s_label));
  strcat(s_label, " 00m");                       // the widest an age gets
  _place_on_top = who_w + 4 + textWidth(d, s_label) <= d.width();
  if (!_place_on_top) {
    placeName(*m, true, _disp_text, 48);
    n = (int)strlen(_disp_text);
    _disp_text[n++] = '\n';                      // screen text has none of its own
  }
  readableText(m->text, s_text, sizeof(s_text));
  toScreenText(s_text, _disp_text + n, (int)sizeof(_disp_text) - n);

  const int max_w = d.width() - 2;
  int pos = 0;
  while (_disp_text[pos] && _line_count < MAX_LINES) {
    while (_disp_text[pos] == ' ') pos++;        // no leading spaces on a line
    if (!_disp_text[pos]) break;

    int end = pos;            // grow the line one character at a time while it fits
    int last_space = -1;
    while (_disp_text[end] && _disp_text[end] != '\n' && textWidth(d, &_disp_text[pos], end - pos + 1) <= max_w) {
      if (_disp_text[end] == ' ') last_space = end;
      end++;
    }

    int len = end - pos;
    bool whole_words = _disp_text[end] == 0 || _disp_text[end] == '\n' || _disp_text[end] == ' ';
    if (!whole_words && last_space > pos) len = last_space - pos;   // break at the last space that fit
    if (len < 1 && _disp_text[end] != '\n') len = 1;                // (one long word: hard break)
    _line_start[_line_count] = (uint16_t)pos;
    _line_len[_line_count] = (uint8_t)len;
    _line_count++;
    pos += len;
    if (_disp_text[pos] == '\n') pos++;
  }
  if (_scroll >= _line_count) _scroll = 0;
}

void Ui::drawCountdown(DisplayDriver& d, uint32_t now) {
  uint32_t elapsed = now - _countdown_start;
  uint32_t remaining = elapsed < CANCEL_WINDOW_MS ? CANCEL_WINDOW_MS - elapsed : 0;
  int secs = (int)((remaining + 999) / 1000);

  char title[24], big[4];
  const char* doing = _action == Action::POWER_OFF ? "Turning off" : (_action_is_send ? "Sending" : "Saving");
  snprintf(title, sizeof(title), "%s in %ds", doing, secs);
  snprintf(big, sizeof(big), "%d", secs);

  // Sending also says where to, on a line of its own so that neither gets cut off.
  bool two = _action_to[0] != 0;
  d.setColor(UIColor::primary_txt);
  drawCenteredFit(d, 1, title);
  drawCenteredFit(d, two ? 12 : 14, _action_label);
  if (two) drawCenteredFit(d, 22, _action_to);
  d.setTextSize(2);
  drawCenteredFit(d, two ? 32 : 26, big);
  d.setTextSize(1);
  drawCenteredFit(d, two ? 48 : 45, "Press any to cancel");
  drawBar(d, (float)remaining / (float)CANCEL_WINDOW_MS);   // drains to empty
}

// ---------------------------------------------------------------- labels

int Ui::chatRows(int count) const {
  int n = count - _chat_page;
  return n > CHAT_PAGE_SIZE ? CHAT_PAGE_SIZE : (n < 0 ? 0 : n);
}

int Ui::chatItemCount() const {
  int count = _store->count();
  return chatRows(count) + (count > CHAT_PAGE_SIZE ? 1 : 0);   // "Load more" only when there is more
}

// The newest message is on screen in the Chat list, so there is no need to say that it came in.
bool Ui::newestInView() const {
  return _screen == Screen::CHAT_LIST && _chat_page == 0 && _chat_sel < CHAT_ROWS;
}

void Ui::writerName(const StoredMsg& m, char* buf, int len) {
  char name[40];
  nameToScreenText(m.sender, name, sizeof(name));
  if (!m.outgoing) snprintf(buf, len, "%s", name[0] ? name : "Unknown");
  else if (m.kind == MsgKind::CHANNEL) snprintf(buf, len, "Me");
  else snprintf(buf, len, "Me > %s", name);
}

void Ui::placeName(const StoredMsg& m, bool long_form, char* buf, int len) {
  char name[36] = "";
  if (m.kind == MsgKind::CHANNEL) {
    channelName(m.channel_idx, name, sizeof(name));
    snprintf(buf, len, "%s%s", long_form ? "Channel: " : "", name);
  } else if (m.outgoing) {
    nameToScreenText(m.sender, name, sizeof(name));
    if (long_form) snprintf(buf, len, "To: %s", name);
    else snprintf(buf, len, "%s", m.kind == MsgKind::ROOM ? "Room" : "DM");
  } else if (m.kind == MsgKind::ROOM) {
    const ContactInfo* room = _mesh->lookupContactByPubKey(m.room_key, ROOM_KEY_LEN);
    if (room != NULL) nameToScreenText(room->name, name, sizeof(name));
    if (name[0]) snprintf(buf, len, "%s%s", long_form ? "Room: " : "", name);
    else snprintf(buf, len, "Room");
  } else {
    snprintf(buf, len, "%s", long_form ? "Direct message" : "DM");
  }
}

// One row of the Chat list. ">" is yours, "*" has not been opened.
void Ui::chatRowLabel(const StoredMsg& m, char* buf, int len) {
  char name[40];
  nameToScreenText(m.sender, name, sizeof(name));
  int n;
  if (!m.outgoing) n = snprintf(buf, len, "%c%s%s", m.read ? ' ' : '*', name, name[0] ? ": " : "");
  else if (m.kind == MsgKind::CHANNEL) n = snprintf(buf, len, ">Me: ");
  else n = snprintf(buf, len, ">Me>%s: ", name);
  if (n > len - 1) n = len - 1;
  readableText(m.text, s_text, sizeof(s_text));
  toScreenText(s_text, buf + n, len - n);
}

void Ui::itemLabel(Screen s, int i, char* buf, int len) {
  buf[0] = 0;
  char tmp[24];
  switch (s) {
    case Screen::HOME: {
      static const char* const names[HOME_ITEMS] = { "Chat", "Send", "Location", "Channels", "Settings" };
      // "New" means arrived since Chat was last opened. (Each message's own * marker
      // stays until that message is opened.)
      int fresh = _store->freshCount();
      if (i == 0 && fresh > 0) snprintf(buf, len, "Chat (%d new)", fresh);
      else if (i == 2 && _settings.auto_location) {
        snprintf(buf, len, "Location: %s", autoProblem() != NULL ? "can't send" : "Auto on");
      }
      else snprintf(buf, len, "%s", names[i]);
      break;
    }
    case Screen::CHAT_LIST: {
      if (i < chatRows(_store->count())) {
        const StoredMsg* m = _store->get(_chat_page + i);
        if (m) chatRowLabel(*m, buf, len);
      } else {
        snprintf(buf, len, "Load more: next %d", CHAT_PAGE_SIZE);
      }
      break;
    }
    case Screen::SEND:
      snprintf(buf, len, "%d ", i + 1);
      toScreenText(CANNED_CODES[i], buf + 2, len - 2);   // fixed order, from CannedCodes.h
      break;
    case Screen::LOCATION:
      if (i == 0) snprintf(buf, len, "Send now");
      else snprintf(buf, len, "Auto: %s", _settings.auto_location ? "On" : "Off");
      break;
    case Screen::CHANNELS:
      channelName(channelSlot(*_mesh, i), buf, len);
      break;
    case Screen::SETTINGS:
      if (i == 0) {
        formatTimeout(SCREEN_TIMEOUT_SECS[_settings.timeout_idx], tmp, sizeof(tmp));
        snprintf(buf, len, "Timeout: %s", tmp);
      } else if (i == 1) {
        snprintf(buf, len, "Cancel window: %s", _settings.cancel_window ? "On" : "Off");
      } else {
        snprintf(buf, len, "Power off");
      }
      break;
    default:
      break;
  }
}

int Ui::targetChannel() {
  return findChannel(*_mesh, _settings.channel_tag, _settings.default_channel);
}

void Ui::targetName(char* buf, int len) {
  int idx = targetChannel();
  if (idx >= 0) channelName(idx, buf, len);
  else snprintf(buf, len, "not set");
}

void Ui::channelName(int idx, char* buf, int len) {
  ChannelDetails ch;
  if (idx >= 0 && idx != NO_CHANNEL && _mesh->getChannel(idx, ch) && ch.name[0]) {
    nameToScreenText(ch.name, buf, len);
  } else {
    snprintf(buf, len, "Ch %d", idx);
  }
}

// If the phone deleted the highlighted channel, the highlight is on the one that follows it.
int Ui::highlightedChannel() {
  int row = channelRow(*_mesh, _chan_slot), count = channelCount(*_mesh);
  return row < count ? row : count - 1;
}

void Ui::describeAction(Action a, int arg, char* buf, int len) {
  char tmp[36];
  switch (a) {
    case Action::SEND_CODE:
      toScreenText(CANNED_CODES[arg], buf, len);
      break;
    case Action::LOCATION_SEND:
      snprintf(buf, len, "Location");
      break;
    case Action::TOGGLE_AUTO:
      snprintf(buf, len, "Auto: %s", arg ? "On" : "Off");
      break;
    case Action::SET_CHANNEL:
      channelName(arg, tmp, sizeof(tmp));
      snprintf(buf, len, "Channel: %s", tmp);
      break;
    case Action::SET_TIMEOUT:
      formatTimeout(SCREEN_TIMEOUT_SECS[arg], tmp, sizeof(tmp));
      snprintf(buf, len, "Timeout: %s", tmp);
      break;
    case Action::SET_CANCEL:
      snprintf(buf, len, "Cancel window: %s", arg ? "On" : "Off");
      break;
    case Action::POWER_OFF:
      snprintf(buf, len, "Power off");
      break;
    default:
      buf[0] = 0;
      break;
  }
}

void Ui::describeState(char* buf, int len) {
  static const char* const names[] = { "splash", "home", "chat", "message", "send", "location", "channels", "settings",
                                       "countdown", "result", "recovery", "low-battery", "power-off" };
  char item[40] = "";
  int sel = _screen == Screen::HOME ? _home_sel : _screen == Screen::CHAT_LIST ? _chat_sel
          : _screen == Screen::SEND ? _send_sel : _screen == Screen::LOCATION ? _loc_sel
          : _screen == Screen::CHANNELS ? highlightedChannel() : _screen == Screen::SETTINGS ? _set_sel : -1;
  if (sel >= 0) {
    itemLabel(_screen, sel, s_label, sizeof(s_label));
    toLatin1Utf8(s_label, item, sizeof(item));   // the console is UTF-8
  }
  else if (_screen == Screen::COUNTDOWN) toLatin1Utf8(_action_label, item, sizeof(item));
  else if (_screen == Screen::RESULT) snprintf(item, sizeof(item), "%s", _result_title);
  char saved[SETTINGS_TEXT_LEN], pos[24];
  encodeSettings(_settings, saved, sizeof(saved));
  describePosition(currentPosition(), pos, sizeof(pos));
  snprintf(buf, len, "screen %s \"%s\" display %s phone %s settings %s battery %umV %d%% plugged %s location \"%s\" clock %lu",
           names[(int)_screen], item, hw::display() && hw::display()->isOn() ? "on" : "off",
           _phone_connected ? "yes" : "no", saved, (unsigned)_battery.milliVolts(), _battery.percent(),
           _plugged ? "yes" : "no", pos, (unsigned long)_mesh->getRTCClock()->getCurrentTime());
}

}  // namespace meshusf
